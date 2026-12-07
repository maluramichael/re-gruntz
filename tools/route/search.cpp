// route_search <spielverzeichnis> <level> [-prefix datei.route] [-out datei.route] [-seconds N] [-threads N]
//
// Wegsucher zum Schreiben der Routen (tests/playthrough, Karte 3544). Er probiert die Befehle eines Spielers
// (tests/playthrough/route.h) der Reihe nach aus, auf Kopien des Spielstands, wie ein Spieler, der speichert, probiert
// und neu lädt. Heraus kommt eine Befehlsliste ab dem Levelstart; ob sie gilt, entscheidet allein der Durchlauf
// (tests/test_playthrough.cpp), der die Kopien nicht kennt. Der Wegsucher ist nicht Teil des Durchlaufs und nicht Teil
// des normalen Builds.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <queue>
#include <set>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

#include "../../tests/playthrough/route.h"
#include "assets/rez_archive.h"
#include "assets/world.h"

using namespace gruntz;
using gruntz::playthrough::kStepMs;
using gruntz::playthrough::Runner;

namespace {

struct GameHost : playthrough::Host {
    Game g;
    bool finished = false;
    Game* game() override { return g.state() == GameState::Running ? &g : nullptr; }
    void step() override {
        g.tick(kStepMs);
        g.take_events();
        g.take_tile_changes();
        g.take_object_changes();
    }
    bool won() override { return g.state() == GameState::Won; }
};

std::string level_path(const std::string& s) {
    if (s.size() == 2 && s[0] == 'T') return "AREA1/WORLDZ/TRAINING" + s.substr(1) + ".WWD";
    const int n = std::atoi(s.c_str());
    return "AREA" + std::to_string((n - 1) / 4 + 1) + "/WORLDZ/LEVEL" + std::to_string(n) + ".WWD";
}

struct Level {
    TilePos fort{-1, -1};
    std::vector<TilePos> pads;
    std::vector<TilePos> switches;
};

struct Node {
    std::shared_ptr<const Game::Impl> state;
    std::vector<std::string> lines;
    std::vector<uint8_t> visited;  // je Kachel: auf diesem Weg schon einmal erreichbar gewesen
    double score = 0;
    int novelty = 0;
    uint64_t order = 0;
    bool taken = false;
};

struct ByScore {
    bool operator()(const std::shared_ptr<Node>& a, const std::shared_ptr<Node>& b) const {
        return a->score != b->score ? a->score < b->score : a->order < b->order;
    }
};
struct ByNovelty {
    bool operator()(const std::shared_ptr<Node>& a, const std::shared_ptr<Node>& b) const {
        if (a->novelty != b->novelty) return a->novelty < b->novelty;
        return a->score != b->score ? a->score < b->score : a->order < b->order;
    }
};

bool enemy(const GruntInfo& g) {
    return g.team != 0 || !g.ai.empty();
}

bool swims(const GruntInfo& g) {
    return is_water_tool(g.tool);
}

// Was ein Grunt zu Fuß erreicht (grob: Pfeile wie Boden).
std::vector<int> flood(const Game& game, const GruntInfo& g) {
    const int w = game.tiles_x(), h = game.tiles_y();
    std::vector<int> dist(size_t(w) * size_t(h), -1);
    std::vector<TilePos> todo{g.tile};
    dist[size_t(g.tile.y * w + g.tile.x)] = 0;
    for (size_t i = 0; i < todo.size(); ++i) {
        const TilePos p = todo[i];
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const TilePos n{p.x + dx, p.y + dy};
                if ((!dx && !dy) || n.x < 0 || n.y < 0 || n.x >= w || n.y >= h) continue;
                if (dist[size_t(n.y * w + n.x)] >= 0) continue;
                const uint64_t t = game.traits(n);
                if (t & (kTraitNogo | kTraitSolid | kTraitDeath | kTraitHole)) continue;
                if ((t & kTraitWater) && !swims(g)) continue;
                if (dx && dy &&
                    ((game.traits(TilePos{p.x + dx, p.y}) | game.traits(TilePos{p.x, p.y + dy})) & kTraitSolid))
                    continue;
                dist[size_t(n.y * w + n.x)] = dist[size_t(p.y * w + p.x)] + 1;
                todo.push_back(n);
            }
    }
    return dist;
}

void mix(uint64_t& h, uint64_t v) {
    h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
}
void mix(uint64_t& h, const std::string& s) {
    for (const char c : s) mix(h, uint64_t(uint8_t(c)));
}

struct Judged {
    uint64_t key = 0;
    double score = 0;
    std::vector<uint32_t> atoms;  // für die Neuheit: Werkzeug x erreichte Kachel, Kachelzustände
    std::vector<uint8_t> reach;
};

Judged judge(const Game& game, const Level& lv, size_t depth) {
    Judged j;
    const int w = game.tiles_x(), h = game.tiles_y();
    uint64_t key = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int32_t t = game.tile(TilePos{x, y});
            mix(key, uint64_t(uint32_t(t)));
            j.atoms.push_back(uint32_t(((y * w + x) << 12) ^ (uint32_t(t) & 0xfff)) | 0x80000000u);
        }
    std::vector<uint8_t> reach(size_t(w) * size_t(h), 0);
    double score = 0;
    int own = 0, foes = 0;
    int best_fort = 100000;
    for (const GruntInfo& g : game.grunts()) {
        if (!g.alive) continue;
        if (enemy(g)) {
            ++foes;
            mix(key, uint64_t(g.tile.y * w + g.tile.x) + 1000003u * uint64_t(g.id));
            continue;
        }
        ++own;
        const std::vector<int> d = flood(game, g);
        uint64_t region = 0;
        uint64_t tool_hash = 0;
        mix(tool_hash, g.tool);
        for (size_t i = 0; i < d.size(); ++i)
            if (d[i] >= 0) {
                reach[i] = 1;
                mix(region, uint64_t(i));
                j.atoms.push_back(uint32_t((i << 8) ^ (tool_hash & 0xff)));
            }
        const bool on_switch = (game.traits(g.tile) & (kTraitSwitch | kTraitLowSwitch)) != 0;
        uint64_t part = 0;
        mix(part, region);
        mix(part, g.tool);
        mix(part, g.toy);
        mix(part, on_switch ? uint64_t(g.tile.y * w + g.tile.x) + 1 : 0);
        mix(part, uint64_t(g.health / 5));
        key += part * 0x100000001b3ull;  // Reihenfolge der Gruntz egal
        if (g.tool.compare(0, 9, "WARPSTONE") == 0) {
            score += 4000;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int x = lv.fort.x + dx, y = lv.fort.y + dy;
                    if (x < 0 || y < 0 || x >= w || y >= h) continue;
                    if (d[size_t(y * w + x)] >= 0) best_fort = std::min(best_fort, d[size_t(y * w + x)]);
                }
            // Luftlinie zählt, solange kein Weg offen ist.
            score -= 2.0 * std::max(std::abs(g.tile.x - lv.fort.x), std::abs(g.tile.y - lv.fort.y));
        } else if (!g.tool.empty()) {
            score += 60;
        }
        score += g.toy.empty() ? 0 : 20;
        score += g.health;
    }
    if (best_fort < 100000) score += 2000;
    size_t cells = 0;
    for (const uint8_t r : reach) cells += r;
    score += double(cells) * 2.0;
    int items = 0;
    for (const auto& it : game.items()) {
        if (it.item == "COIN" || it.item == "HELPBOX") continue;
        ++items;
        mix(key, uint64_t(it.tile.y * w + it.tile.x) * 31 + 7);
        mix(key, it.item);
        if (it.item.compare(0, 9, "WARPSTONE") == 0) {
            score += 1000;
            if (reach[size_t(it.tile.y * w + it.tile.x)]) score += 3000;
        }
    }
    for (const std::string& s : game.machine_slots()) mix(key, s);
    mix(key, uint64_t(game.goo()) * 100 + uint64_t(game.cooked_grunts()));
    mix(key, uint64_t(own) * 1000 + uint64_t(foes));
    score +=
        own * 300 - foes * 40 - items * 10 - game.hidden_items() * 5 + game.cooked_grunts() * 200 + game.goo() * 40;
    score -= double(depth) * 1.5;
    j.key = key;
    j.score = score;
    j.reach = std::move(reach);
    return j;
}

std::vector<std::vector<std::string>> actions(const Game& game, const Level& lv) {
    std::vector<std::vector<std::string>> out;
    const int w = game.tiles_x(), h = game.tiles_y();
    const std::vector<GruntInfo> all = game.grunts();
    const auto str = [](const char* verb, int a, TilePos p) {
        return std::string(verb) + " " + std::to_string(a) + " " + std::to_string(p.x) + " " + std::to_string(p.y);
    };
    for (const GruntInfo& g : all) {
        if (!g.alive || enemy(g) || g.action == GruntAction::Exit) continue;
        const std::vector<int> d = flood(game, g);
        const auto reachable = [&](TilePos p) { return d[size_t(p.y * w + p.x)] >= 0; };
        const auto next_to_reach = [&](TilePos p) {
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const TilePos n{p.x + dx, p.y + dy};
                    if (n.x >= 0 && n.y >= 0 && n.x < w && n.y < h && reachable(n)) return true;
                }
            return false;
        };
        std::set<std::pair<int, int>> walk;
        for (const auto& it : game.items()) {
            if (it.item == "COIN" || it.item == "HELPBOX" || it.item.compare(0, 6, "SECRET") == 0) continue;
            if (it.item.compare(0, 6, "HEALTH") == 0 && g.health >= 20) continue;
            if (g.tool.compare(0, 9, "WARPSTONE") == 0 && item_type(it.item) == ItemType::Tool) continue;
            walk.insert({it.tile.x, it.tile.y});
        }
        for (const TilePos& s : lv.switches)
            if (game.traits(s) & (kTraitSwitch | kTraitLowSwitch)) walk.insert({s.x, s.y});
        if (game.traits(g.tile) & (kTraitSwitch | kTraitLowSwitch)) {
            // Vom Schalter herunter.
            int n = 0;
            for (int dy = -1; dy <= 1 && n < 2; ++dy)
                for (int dx = -1; dx <= 1 && n < 2; ++dx) {
                    const TilePos p{g.tile.x + dx, g.tile.y + dy};
                    if ((!dx && !dy) || !reachable(p) || (game.traits(p) & (kTraitSwitch | kTraitLowSwitch))) continue;
                    walk.insert({p.x, p.y});
                    ++n;
                }
        }
        if (g.tool.compare(0, 9, "WARPSTONE") == 0)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    if (reachable(TilePos{lv.fort.x + dx, lv.fort.y + dy}))
                        walk.insert({lv.fort.x + dx, lv.fort.y + dy});
        // Zwischenziele wie ein Spieler, der sich herantastet: offene Zeitpyramiden und ein paar beliebige Kacheln.
        {
            std::vector<TilePos> open;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    const TilePos p{x, y};
                    if (!reachable(p)) continue;
                    open.push_back(p);
                    if (game.traits(p) & kTraitTimePyramid) walk.insert({x, y});
                }
            uint32_t seed = game.time_ms() * 2654435761u + uint32_t(g.id) * 97u + uint32_t(g.tile.y * w + g.tile.x);
            for (int i = 0; i < 4 && !open.empty(); ++i) {
                seed = seed * 1664525u + 1013904223u;
                const TilePos p = open[(seed >> 8) % open.size()];
                walk.insert({p.x, p.y});
            }
        }
        for (const auto& t : walk) {
            const TilePos p{t.first, t.second};
            if (p == g.tile) continue;
            if (!reachable(p) && game.find_path(g.id, p).empty()) continue;
            out.push_back({str("walk", g.id, p)});
        }
        if (!g.tool.empty()) {
            std::vector<TilePos> targets;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    const TilePos p{x, y};
                    const uint64_t t = game.traits(p);
                    const bool thing = (t & (kTraitBreak | kTraitDig | kTraitHole | kTraitBrickz)) != 0;
                    if (!thing && g.tool != "GOOBER" && g.tool != "SPRING") continue;
                    if (game.grunt_at(p) != 0) continue;
                    if (g.tool == "SPRING") continue;
                    if (!next_to_reach(p) || !game.can_act(g.id, p, Game::Aim::Tool)) continue;
                    if (g.tool == "GOOBER") {
                        const std::vector<TilePos> puddles = game.puddles();
                        if (std::find(puddles.begin(), puddles.end(), p) == puddles.end()) continue;
                    }
                    targets.push_back(p);
                }
            for (const TilePos& p : targets) out.push_back({str("use", g.id, p)});
        }
        for (const GruntInfo& e : all) {
            if (!e.alive || !enemy(e)) continue;
            if (std::max(std::abs(e.tile.x - g.tile.x), std::abs(e.tile.y - g.tile.y)) > 14) continue;
            if (!next_to_reach(e.tile)) continue;
            out.push_back({"attack " + std::to_string(g.id) + " " + std::to_string(e.id)});
            if (!g.toy.empty() && game.can_act(g.id, e.tile, Game::Aim::Toy)) out.push_back({str("toy", g.id, e.tile)});
        }
        const std::vector<std::string> slots = game.machine_slots();
        for (size_t s = 0; s < slots.size(); ++s)
            if (!slots[s].empty()) out.push_back({"give " + std::to_string(s) + " " + std::to_string(g.id)});
    }
    if (game.cooked_grunts() > 0)
        for (const TilePos& p : lv.pads)
            if (game.creation_pad(p)) out.push_back({"drop " + std::to_string(p.x) + " " + std::to_string(p.y)});
    return out;
}

// Zeile ausführen und die Wirkung als Erwartung festhalten.
bool play(GameHost& host, Runner& runner, const std::string& line, std::vector<std::string>& lines) {
    if (!runner.run(line)) return false;
    lines.push_back(line);
    std::istringstream in(line);
    std::string verb;
    int id = 0;
    in >> verb >> id;
    GruntInfo g;
    if (verb == "walk" && host.game() && host.g.grunt(id, g) && g.action != GruntAction::Exit)
        lines.push_back("expect at " + std::to_string(id) + " " + std::to_string(g.tile.x) + " " +
                        std::to_string(g.tile.y));
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("route_search <spielverzeichnis> <level> [-prefix f] [-out f] [-seconds n] [-threads n]\n");
        return 2;
    }
    std::string prefix_file, out_file;
    int seconds = 120, threads = 8;
    bool probe = false;
    for (int i = 3; i < argc; i += 2) {
        const std::string k = argv[i];
        if (k == "-probe") probe = true;
        if (i + 1 >= argc) break;
        if (k == "-prefix") prefix_file = argv[i + 1];
        if (k == "-out") out_file = argv[i + 1];
        if (k == "-seconds") seconds = std::atoi(argv[i + 1]);
        if (k == "-threads") threads = std::atoi(argv[i + 1]);
    }
    const GameData data(argv[1]);
    const std::string path = level_path(argv[2]);
    const WwdLevel wwd = WwdLevel::decode(data.load(path));
    const size_t at = path.rfind("LEVEL");
    const int quest = at != std::string::npos ? std::atoi(path.c_str() + at + 5) : 0;

    Level lv;
    GameHost first;
    first.g.load(data, wwd, quest, Game::kLoadingLeadMs);
    for (const WwdObject& o : wwd.main_plane().objects) {
        if (o.logic == "ExitTrigger") lv.fort = tile_at(o.x, o.y);
        if (o.logic == "TileTriggerSwitch") lv.switches.push_back(tile_at(o.x, o.y));
    }
    for (int y = 0; y < first.g.tiles_y(); ++y)
        for (int x = 0; x < first.g.tiles_x(); ++x)
            if (first.g.creation_pad(TilePos{x, y})) lv.pads.push_back(TilePos{x, y});

    std::vector<std::string> start_lines;
    Runner runner(first);
    if (!prefix_file.empty()) {
        std::ifstream in(prefix_file);
        for (std::string line; std::getline(in, line);) {
            if (!runner.run(line)) {
                std::printf("Vorlauf scheitert an '%s': %s\n", line.c_str(), runner.error().c_str());
                return 1;
            }
            start_lines.push_back(line);
        }
    } else {
        const char* line = "wait 8000";  // die Gruntz kommen an
        runner.run(line);
        start_lines.push_back(line);
    }

    if (probe) {
        // Alle Befehle aus dem Stand des Vorlaufs einzeln ausprobieren und das Ergebnis nennen.
        const std::shared_ptr<const Game::Impl> at_start = first.g.snapshot();
        for (const GruntInfo& g : first.g.grunts())
            std::printf("  %d team %d (%d,%d) '%s' '%s' %d %s\n", g.id, g.team, g.tile.x, g.tile.y, g.tool.c_str(),
                        g.toy.c_str(), g.health, g.ai.c_str());
        for (const std::vector<std::string>& action : actions(first.g, lv)) {
            first.g.restore(at_start);
            std::string text;
            for (const std::string& line : action) {
                text += line;
                if (!runner.run(line)) text += " -> " + runner.error();
            }
            std::printf("%s%s\n", text.c_str(), first.won() ? " GEWONNEN" : "");
        }
        return 0;
    }
    std::mutex lock;
    std::priority_queue<std::shared_ptr<Node>, std::vector<std::shared_ptr<Node>>, ByScore> by_score;
    std::priority_queue<std::shared_ptr<Node>, std::vector<std::shared_ptr<Node>>, ByNovelty> by_novelty;
    std::unordered_set<uint64_t> seen;
    std::unordered_set<uint32_t> atoms;
    std::vector<std::string> solution, best_lines;
    std::shared_ptr<const Game::Impl> best_state;
    double best = -1e18;
    std::atomic<bool> done{false};
    std::atomic<int> working{0};
    uint64_t counter = 0, nodes = 0, turn = 0;
    size_t live = 0;
    {
        auto n = std::make_shared<Node>();
        n->state = first.g.snapshot();
        n->lines = start_lines;
        by_score.push(n);
        by_novelty.push(n);
    }
    const auto begin = std::chrono::steady_clock::now();
    const auto work = [&] {
        GameHost host;
        host.g.load(data, wwd, quest, Game::kLoadingLeadMs);
        Runner run(host);
        while (!done) {
            std::shared_ptr<Node> n;
            {
                std::lock_guard<std::mutex> l(lock);
                for (int tries = 0; tries < 2 && !n; ++tries) {
                    const bool novel = (turn++ & 1) != 0;
                    while (!n && !(novel ? by_novelty.empty() : by_score.empty())) {
                        std::shared_ptr<Node> c = novel ? by_novelty.top() : by_score.top();
                        if (novel)
                            by_novelty.pop();
                        else
                            by_score.pop();
                        if (!c->taken) {
                            c->taken = true;
                            n = c;
                        }
                    }
                }
                if (n) ++working;
            }
            if (!n) {
                if (working == 0) return;
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                continue;
            }
            host.g.restore(n->state);
            const std::vector<std::vector<std::string>> todo = actions(host.g, lv);
            for (const std::vector<std::string>& action : todo) {
                if (done) break;
                if (std::chrono::steady_clock::now() - begin > std::chrono::seconds(seconds)) done = true;
                host.g.restore(n->state);
                std::vector<std::string> lines = n->lines;
                bool ok = true;
                for (const std::string& line : action)
                    if (ok) ok = play(host, run, line, lines);
                if (!ok) continue;
                if (host.won()) {
                    std::lock_guard<std::mutex> l(lock);
                    if (solution.empty()) solution = lines;
                    done = true;
                    break;
                }
                if (!host.game()) continue;
                const Judged j = judge(host.g, lv, lines.size());
                std::lock_guard<std::mutex> l(lock);
                ++nodes;
                if (!seen.insert(j.key).second) continue;
                auto c = std::make_shared<Node>();
                for (const uint32_t a : j.atoms) c->novelty += atoms.insert(a).second ? 1 : 0;
                c->score = j.score;
                c->visited = n->visited;
                c->visited.resize(j.reach.size(), 0);
                for (size_t i = 0; i < j.reach.size(); ++i) c->visited[i] |= j.reach[i];
                for (const uint8_t v : c->visited) c->score += v * 4.0;
                c->order = ++counter;
                c->lines = std::move(lines);
                if (c->score > best) {
                    best = c->score;
                    best_lines = c->lines;
                    best_state = host.g.snapshot();
                }
                if (live < 30000) {
                    c->state = host.g.snapshot();
                    ++live;
                    by_score.push(c);
                    by_novelty.push(c);
                }
            }
            {
                std::lock_guard<std::mutex> l(lock);
                n->state.reset();
                --live;
            }
            --working;
        }
    };
    std::vector<std::thread> pool;
    for (int i = 0; i < threads; ++i) pool.emplace_back(work);
    for (std::thread& t : pool) t.join();

    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
    std::printf("%s: %llu Versuche, %zu Zustände, %.1f s\n", path.c_str(), static_cast<unsigned long long>(nodes),
                seen.size(), took);
    const bool won = !solution.empty();
    const std::vector<std::string>& result = won ? solution : best_lines;
    if (!won && best_state) {
        GameHost h;
        h.g.load(data, wwd, quest, Game::kLoadingLeadMs);
        h.g.restore(best_state);
        std::printf("nicht gelöst, bester Stand (%.0f) nach %zu Zeilen:\n", best, result.size());
        for (const GruntInfo& g : h.g.grunts())
            std::printf("  %d team %d (%d,%d) '%s' '%s' %d\n", g.id, g.team, g.tile.x, g.tile.y, g.tool.c_str(),
                        g.toy.c_str(), g.health);
    }
    if (!out_file.empty()) {
        std::ofstream out(out_file + (won ? "" : ".offen"));
        for (const std::string& s : result) out << s << "\n";
        if (won) out << "until won\n";
    } else {
        for (const std::string& s : result) std::printf("%s\n", s.c_str());
    }
    return won ? 0 : 1;
}
