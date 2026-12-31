// route_search <spielverzeichnis> <level> [-prefix datei.route] [-out datei.route] [-seconds N] [-threads N]
// route_search <spielverzeichnis> <level> -play datei [-out datei.route]   (eine Route von Hand schreiben)
//
// Wegsucher zum Schreiben der Routen (routes/, Karte 3544). Er probiert die Befehle eines Spielers
// (engine/flow/route.h) der Reihe nach aus, auf Kopien des Spielstands, wie ein Spieler, der speichert, probiert
// und neu lädt. Heraus kommt eine Befehlsliste ab dem Levelstart; ob sie gilt, entscheidet allein der Durchlauf
// (tests/test_playthrough.cpp), der die Kopien nicht kennt. Der Wegsucher ist nicht Teil des Durchlaufs und nicht Teil
// des normalen Builds.
#include <deque>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <queue>
#include <set>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

#include "../../engine/flow/route.h"
#include "assets/rez_archive.h"
#include "assets/world.h"
#include "symbol.h"

using namespace gruntz;
using gruntz::playthrough::kStepMs;
using gruntz::playthrough::Runner;

namespace {

struct GameHost : playthrough::Host {
    Game g;
    bool finished = false;
    std::string deaths;  // Todesfälle seit dem letzten Leeren (-trace)
    Game* game() override { return g.state() == GameState::Running ? &g : nullptr; }
    void step() override {
        g.tick(kStepMs);
        for (const GameEvent& e : g.take_events())
            if (e.kind == GameEventKind::Death) deaths += " " + std::to_string(e.grunt_id) + ":" + e.detail;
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

// Kontrollpunkt-Schalter mit den Pyramiden, die er senkt. Er verlangt oft ein Werkzeug oder Spielzeug.
struct Check {
    TilePos tile;
    std::string need;
    std::vector<TilePos> pyramids;
};

struct Level {
    int toy_value = 20;                  // mit -toys höher: Spielzeug für starke Gegner aufheben und behalten
    std::vector<int> to_stone, to_fort;  // ungefährer Abstand je Kachel, wenn sich alles Schaltbare öffnen ließe
    std::vector<Check> checks;
    std::vector<TilePos> check_pyramids;
    TilePos fort{-1, -1};
    std::vector<TilePos> pads;
    std::vector<TilePos> switches;
    std::set<int> clockwork;  // Kacheln, die von selbst im Takt schalten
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

// Wurmlöcher: Eingang -> Ziel (Kachelindex), beim Laden des Levels gefüllt.
std::vector<std::pair<TilePos, TilePos>> g_wormholes;

// Abstand zu den Zielkacheln auf der Karte vom Levelstart: Mauern sperren, Pyramiden, Felsen und Wasser kosten mehr.
std::vector<int> relaxed(const Game& game, const std::vector<TilePos>& goals) {
    const int w = game.tiles_x(), h = game.tiles_y();
    std::vector<int> d(size_t(w) * size_t(h), 1 << 20);
    std::priority_queue<std::pair<int, int>, std::vector<std::pair<int, int>>, std::greater<>> todo;
    for (const TilePos& g : goals) {
        d[size_t(g.y * w + g.x)] = 0;
        todo.push({0, g.y * w + g.x});
    }
    while (!todo.empty()) {
        const auto [dist, at] = todo.top();
        todo.pop();
        if (dist > d[size_t(at)]) continue;
        for (const auto& hole : g_wormholes) {
            const size_t in = size_t(hole.first.y * w + hole.first.x);
            if (hole.second.y * w + hole.second.x == at && dist + 2 < d[in]) {
                d[in] = dist + 2;
                todo.push({dist + 2, int(in)});
            }
        }
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const TilePos n{at % w + dx, at / w + dy};
                if (n.x < 0 || n.y < 0 || n.x >= w || n.y >= h) continue;
                const uint64_t t = game.traits(n);
                int cost = 1;
                if (t & (kTraitPyramid | kTraitManyPyramid | kTraitRedPyramid | kTraitTimePyramid |
                         kTraitOrangePyramid | kTraitBreak))
                    cost = 4;
                else if (t & (kTraitWater | kTraitHole | kTraitDeath))
                    cost = 8;
                else if (t & (kTraitSolid | kTraitNogo))
                    continue;
                if (dist + cost < d[size_t(n.y * w + n.x)]) {
                    d[size_t(n.y * w + n.x)] = dist + cost;
                    todo.push({dist + cost, n.y * w + n.x});
                }
            }
    }
    return d;
}

bool arrow_near(const Game& game, TilePos p) {
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const TilePos n{p.x + dx, p.y + dy};
            if (n.x < 0 || n.y < 0 || n.x >= game.tiles_x() || n.y >= game.tiles_y()) continue;
            Facing f;
            if (TileRules::arrow_direction(game.tile(n), f) || TileRules::is_intersection(game.tile(n))) return true;
        }
    return false;
}

// Was ein Grunt zu Fuß erreicht (grob: Pfeile wie Boden).
std::vector<int> flood(const Game& game, const GruntInfo& g) {
    const int w = game.tiles_x(), h = game.tiles_y();
    std::vector<int> dist(size_t(w) * size_t(h), -1);
    std::vector<TilePos> todo{g.tile};
    dist[size_t(g.tile.y * w + g.tile.x)] = 0;
    for (size_t i = 0; i < todo.size(); ++i) {
        const TilePos p = todo[i];
        const int far = g.tool == "SPRING" ? 2 : 1;
        for (const auto& hole : g_wormholes)
            if (hole.first == p && dist[size_t(hole.second.y * w + hole.second.x)] < 0) {
                dist[size_t(hole.second.y * w + hole.second.x)] = dist[size_t(p.y * w + p.x)] + 1;
                todo.push_back(hole.second);
            }
        for (int sy = -1; sy <= 1; ++sy)
            for (int sx = -1; sx <= 1; ++sx)
                for (int step = 1; step <= far; ++step) {
                    const int dx = sx * step, dy = sy * step;
                    const TilePos n{p.x + dx, p.y + dy};
                    if ((!dx && !dy) || n.x < 0 || n.y < 0 || n.x >= w || n.y >= h) continue;
                    if (dist[size_t(n.y * w + n.x)] >= 0) continue;
                    const uint64_t t = game.traits(n);
                    if (t & (kTraitNogo | kTraitSolid)) continue;
                    const bool flies = g.tool == "WINGZ" && (t & kTraitFly);
                    if ((t & (kTraitDeath | kTraitHole)) && !flies) continue;
                    if ((t & kTraitWater) && !swims(g)) continue;
                    if (step == 1 && dx && dy &&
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
    int milestone = 0;  // bleibender Fortschritt: offene Kontrollpunkte, Warpstein gefunden und getragen
};

Judged judge(const Game& game, const Level& lv, size_t depth) {
    Judged j;
    const int w = game.tiles_x(), h = game.tiles_y();
    uint64_t key = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (lv.clockwork.count(y * w + x)) continue;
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
            mix(key, uint64_t((g.tile.y / 3) * w + g.tile.x / 3) + 1000003u * uint64_t(g.id));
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
        // Zwischen Pfeilen zählt jede Kachel, sonst nur die Gegend.
        mix(part, arrow_near(game, g.tile) ? uint64_t(g.tile.y * w + g.tile.x) + 7
                                           : uint64_t((g.tile.y / 5) * w + g.tile.x / 5));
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
            // Solange kein Weg offen ist, zählt der ungefähre Abstand.
            score -= 4.0 * std::min(500, lv.to_fort[size_t(g.tile.y * w + g.tile.x)]);
        } else if (!g.tool.empty()) {
            score += 60;
        }
        score += g.toy.empty() ? 0 : lv.toy_value;
        score += g.health * 12;
    }
    if (best_fort < 100000) score += 2000;
    int nearest = 500;
    bool carried = false;
    for (const GruntInfo& g : game.grunts()) {
        if (!g.alive || enemy(g)) continue;
        carried |= g.tool.compare(0, 9, "WARPSTONE") == 0;
        nearest = std::min(nearest, lv.to_stone[size_t(g.tile.y * w + g.tile.x)]);
    }
    if (!carried) score -= 4.0 * nearest;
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
        own * 1500 - foes * 40 - items * 10 - game.hidden_items() * 5 + game.cooked_grunts() * 200 + game.goo() * 40;
    // Kontrollpunkte sind bleibender Fortschritt: gesenkte Pyramiden zählen viel, passende Werkzeuge in Reichweite der
    // noch offenen Schalter auch.
    for (const TilePos& p : lv.check_pyramids)
        if (!(game.traits(p) & (kTraitSolid | kTraitNogo))) score += 500;
    std::set<int> used;
    for (const Check& c : lv.checks) {
        bool open = false;
        for (const TilePos& p : c.pyramids) open |= (game.traits(p) & (kTraitSolid | kTraitNogo)) != 0;
        if (!open || c.need.empty()) continue;
        int found = 0, value = 0;
        for (const GruntInfo& g : game.grunts()) {
            if (!g.alive || enemy(g) || used.count(g.id)) continue;
            const bool has = c.need.compare(0, 9, "WARPSTONE") == 0 ? g.tool.compare(0, 9, "WARPSTONE") == 0
                                                                    : g.tool == c.need || g.toy == c.need;
            if (!has) continue;
            const int v = flood(game, g)[size_t(c.tile.y * w + c.tile.x)] >= 0 ? 350 : 150;
            if (v > value) {
                value = v;
                found = g.id;
            }
        }
        if (found) used.insert(found);
        score += value;
    }
    score -= double(depth) * 1.5;
    // Läuft eine Zeitfolge, zählt auch die Uhr: gleiche Kacheln heißen dann nicht gleicher Stand.
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint64_t t = game.traits(TilePos{x, y});
            if ((t & kTraitTimePyramid) && !(t & (kTraitSolid | kTraitNogo))) {
                mix(key, game.time_ms() / 700);
                y = h;
                break;
            }
        }
    j.key = key;
    j.score = score;
    for (const TilePos& p : lv.check_pyramids) j.milestone += (game.traits(p) & (kTraitSolid | kTraitNogo)) ? 0 : 1;
    j.milestone += carried ? 200 : 0;
    for (const auto& it : game.items())
        if (it.item.compare(0, 9, "WARPSTONE") == 0) j.milestone += 100;
    j.reach = std::move(reach);
    return j;
}

// Weg eines Grunts, wenn taktgesteuerte Brücken oben wären: von der Startkachel bis to, leer ohne Weg.
std::vector<TilePos> clock_path(const Game& game, const Level& lv, const GruntInfo& g, TilePos to,
                                std::vector<int>* dist_out = nullptr) {
    const int w = game.tiles_x(), h = game.tiles_y();
    std::vector<int> from(size_t(w) * size_t(h), -1);
    std::vector<int> todo{g.tile.y * w + g.tile.x};
    from[size_t(todo[0])] = todo[0];
    for (size_t i = 0; i < todo.size(); ++i) {
        const int x = todo[i] % w, y = todo[i] / w;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int nx = x + dx, ny = y + dy;
                if ((!dx && !dy) || nx < 0 || ny < 0 || nx >= w || ny >= h || from[size_t(ny * w + nx)] >= 0) continue;
                if (!lv.clockwork.count(ny * w + nx)) {
                    const uint64_t t = game.traits(TilePos{nx, ny});
                    if (t & (kTraitNogo | kTraitSolid | kTraitDeath | kTraitHole)) continue;
                    if ((t & kTraitWater) && !swims(g)) continue;
                }
                from[size_t(ny * w + nx)] = todo[i];
                todo.push_back(ny * w + nx);
            }
    }
    if (dist_out) *dist_out = from;
    std::vector<TilePos> path;
    if (to.x < 0 || from[size_t(to.y * w + to.x)] < 0) return path;
    for (int at = to.y * w + to.x; at != g.tile.y * w + g.tile.x; at = from[size_t(at)])
        path.insert(path.begin(), TilePos{at % w, at / w});
    return path;
}

// Erste feste Kacheln hinter taktgesteuerten Kacheln, die zu Fuß sonst gerade nicht erreichbar sind.
std::vector<TilePos> landings(const Game& game, const Level& lv, const GruntInfo& g) {
    const int w = game.tiles_x();
    std::vector<int> from;
    clock_path(game, lv, g, TilePos{-1, -1}, &from);
    std::vector<TilePos> out;
    for (const int c : lv.clockwork) {
        if (from[size_t(c)] < 0) continue;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const TilePos n{c % w + dx, c / w + dy};
                if (n.x < 0 || n.y < 0 || n.x >= w || n.y >= game.tiles_y()) continue;
                const size_t at = size_t(n.y * w + n.x);
                if (lv.clockwork.count(int(at)) || from[at] < 0 || out.size() >= 8) continue;
                if (std::max(std::abs(g.tile.x - n.x), std::abs(g.tile.y - n.y)) < 2) continue;
                bool near = false;
                for (const TilePos& o : out) near |= std::max(std::abs(o.x - n.x), std::abs(o.y - n.y)) < 4;
                if (!near) out.push_back(n);
            }
    }
    return out;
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
        for (const TilePos& s : lv.switches) walk.insert({s.x, s.y});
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
        // Pfeile und Kreuzungen in der Nähe, und von dort jeder Schritt: so tastet man sich durch.
        {
            const bool among = arrow_near(game, g.tile);
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx) {
                    const TilePos p{g.tile.x + dx, g.tile.y + dy};
                    if (p.x < 0 || p.y < 0 || p.x >= w || p.y >= h) continue;
                    Facing f;
                    const bool arrow =
                        TileRules::arrow_direction(game.tile(p), f) || TileRules::is_intersection(game.tile(p));
                    if (arrow || (among && std::max(std::abs(dx), std::abs(dy)) == 1 && reachable(p)))
                        walk.insert({p.x, p.y});
                }
        }
        for (const auto& hole : g_wormholes)
            if (reachable(hole.first)) walk.insert({hole.first.x, hole.first.y});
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
                    if (!thing && g.tool != "GOOBER") continue;
                    if (game.grunt_at(p) != 0) continue;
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
            // Zu mehreren: die anderen in der Nähe gehen mit auf denselben Gegner los.
            std::vector<std::string> gang;
            for (const GruntInfo& o : all)
                if (o.alive && !enemy(o) && o.id != g.id && gang.size() < 4 &&
                    std::max(std::abs(e.tile.x - o.tile.x), std::abs(e.tile.y - o.tile.y)) <= 10)
                    gang.push_back(str("go", o.id, e.tile));
            if (!gang.empty()) {
                gang.push_back("attack " + std::to_string(g.id) + " " + std::to_string(e.id));
                out.push_back(gang);
            }
            if (!g.toy.empty() && game.can_act(g.id, e.tile, Game::Aim::Toy)) out.push_back({str("toy", g.id, e.tile)});
        }
        if (g.tool == "WAND") out.push_back({"cast " + std::to_string(g.id)});
        // Warten, wie ein Spieler vor einer Zeitpyramide: bis sie neben dem Erreichbaren unten ist.
        {
            int waits = 0;
            for (int y = 0; y < h && waits < 3; ++y)
                for (int x = 0; x < w && waits < 3; ++x) {
                    const TilePos p{x, y};
                    const uint64_t t = game.traits(p);
                    if (!(t & kTraitTimePyramid) || !(t & (kTraitSolid | kTraitNogo)) || !next_to_reach(p)) continue;
                    out.push_back({"until walkable " + std::to_string(x) + " " + std::to_string(y)});
                    ++waits;
                    x += 4;
                }
        }
        if (!lv.clockwork.empty())
            for (const TilePos& p : landings(game, lv, g)) out.push_back({str("cross", g.id, p)});
        const std::vector<std::string> slots = game.machine_slots();
        for (size_t s = 0; s < slots.size(); ++s)
            if (!slots[s].empty()) out.push_back({"give " + std::to_string(s) + " " + std::to_string(g.id)});
    }
    out.push_back({"wait 4000"});
    if (game.cooked_grunts() > 0)
        for (const TilePos& p : lv.pads)
            if (game.creation_pad(p)) out.push_back({"drop " + std::to_string(p.x) + " " + std::to_string(p.y)});
    return out;
}

// Zeile ausführen und die Wirkung als Erwartung festhalten.
bool play_line(GameHost& host, Runner& runner, const std::string& line, std::vector<std::string>& lines) {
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

// Eigene Gruntz laufen wie im Original auch in Löcher und Tod, wenn es der kürzeste Weg ist.
bool deadly(const Game& game, TilePos from, const std::vector<TilePos>& path) {
    for (const TilePos& p : path)
        if (p != from && (game.traits(p) & (kTraitDeath | kTraitHole))) return true;
    return false;
}

// Wie ein Spieler: führt der kürzeste Weg zum Ziel durch eine Gefahr, in Etappen klicken.
bool careful_walk(GameHost& host, Runner& runner, int id, TilePos to, std::vector<std::string>& lines) {
    for (int leg = 0; leg < 12; ++leg) {
        GruntInfo g;
        if (!host.game() || !host.g.grunt(id, g)) return true;
        if (g.tile == to) return true;
        if (!deadly(host.g, g.tile, host.g.find_path(id, to))) return true;
        const std::vector<int> d = flood(host.g, g);
        const int w = host.g.tiles_x(), h = host.g.tiles_y();
        if (d[size_t(to.y * w + to.x)] < 0) return false;
        std::vector<TilePos> safe{to};
        while (d[size_t(safe.back().y * w + safe.back().x)] > 1) {
            const TilePos c = safe.back();
            bool found = false;
            for (int dy = -1; dy <= 1 && !found; ++dy)
                for (int dx = -1; dx <= 1 && !found; ++dx) {
                    const TilePos n{c.x + dx, c.y + dy};
                    if (n.x < 0 || n.y < 0 || n.x >= w || n.y >= h) continue;
                    if (d[size_t(n.y * w + n.x)] != d[size_t(c.y * w + c.x)] - 1) continue;
                    safe.push_back(n);
                    found = true;
                }
            if (!found) return false;
        }
        TilePos next{-1, -1};
        for (const TilePos& p : safe) {  // von hinten (Ziel) nach vorn
            const std::vector<TilePos> path = host.g.find_path(id, p);
            if (!path.empty() && !deadly(host.g, g.tile, path)) {
                next = p;
                break;
            }
        }
        if (next.x < 0 || next == to) return true;
        if (!play_line(host, runner,
                       "walk " + std::to_string(id) + " " + std::to_string(next.x) + " " + std::to_string(next.y),
                       lines))
            return false;
        if (host.g.grunt(id, g) && g.tile != next) return false;
    }
    return false;
}

int cross_wait_step = 500;  // Schritt der Wartezeiten von cross in ms ("crossstep MS" im Skript)
int cross_budget = 3000;    // states "cross" expands before it gives up
// The automatic search tries cross from every state, only to the next firm tiles (landings): there a fixed shortest path
// with short waits is enough, and a dead end stays cheap (the full search made it five times slower).
bool cross_quick = false;

// Kachel für Kachel über den Takt: je Schritt die Wartezeit probieren, bei der der Grunt überlebt, sonst zurück.
bool cross_from(GameHost& host, Runner& runner, int id, const std::vector<TilePos>& path, size_t at,
                std::vector<std::string>& lines, int& budget) {
    if (at >= path.size()) return true;
    const std::shared_ptr<const Game::Impl> here = host.g.snapshot();
    const size_t size = lines.size();
    // Nur bis zur nächsten sicheren Kachel zählt der Schritt, danach wird neu gewartet.
    for (int wait = 0; wait <= 8000 && budget > 0; wait += cross_wait_step) {
        --budget;
        host.g.restore(here);
        lines.resize(size);
        if (wait && !play_line(host, runner, "wait " + std::to_string(wait), lines)) continue;
        const std::string step =
            "walk " + std::to_string(id) + " " + std::to_string(path[at].x) + " " + std::to_string(path[at].y);
        GruntInfo g;
        if (!play_line(host, runner, step, lines) || !host.game() || !host.g.grunt(id, g) || g.tile != path[at])
            continue;
        if (cross_from(host, runner, id, path, at + 1, lines, budget)) return true;
    }
    host.g.restore(here);
    lines.resize(size);
    return false;
}

// Search over place and time on copies of the game (A*), shared by "reach" and "cross". Per state: a step to each
// neighbour, a short wait, and for every clocked neighbour that is closed right now "until walkable X Y" plus the step,
// so a long rest on a firm tile is one move and not dozens of waits. The result is plain walk, wait and until lines.
struct TimedSearch {
    int budget = 30000;         // states to expand, each keeps a snapshot
    int wait = 500;             // step of the waits in ms
    std::string then;           // lines separated by ';' that also have to work after the arrival
    const Level* lv = nullptr;  // clocked tiles
    bool clock_only = false;    // cross: guide by the way over firm and clocked tiles, never leave it
};

constexpr int kRestCapMs = 25000;     // longest rest in front of a clocked tile (the slowest wave in the data has 20 s)
constexpr int kArrivalMs = 1000;      // an arrival should survive this long, a step to the next tile takes 600 ms
constexpr int kBetterArrivalMs = 6000;  // how much later an arrival may be if it survives and the first one does not

// Steps from every tile to the goal over firm and clocked tiles, -1 where there is no way.
std::vector<int> clock_distance(const Game& game, const Level& lv, const GruntInfo& g, TilePos to) {
    const int w = game.tiles_x(), h = game.tiles_y();
    std::vector<int> dist(size_t(w) * size_t(h), -1);
    if (to.x < 0 || to.y < 0 || to.x >= w || to.y >= h) return dist;
    std::vector<int> todo{to.y * w + to.x};
    dist[size_t(todo[0])] = 0;
    for (size_t i = 0; i < todo.size(); ++i)
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const TilePos n{todo[i] % w + dx, todo[i] / w + dy};
                if (n.x < 0 || n.y < 0 || n.x >= w || n.y >= h) continue;
                const int at = n.y * w + n.x;
                if (dist[size_t(at)] >= 0) continue;
                if (!lv.clockwork.count(at)) {
                    const uint64_t t = game.traits(n);
                    if (t & (kTraitNogo | kTraitSolid | kTraitDeath | kTraitHole)) continue;
                    if ((t & kTraitWater) && !swims(g)) continue;
                }
                dist[size_t(at)] = dist[size_t(todo[i])] + 1;
                todo.push_back(at);
            }
    return dist;
}

bool timed_search(GameHost& host, Runner& runner, int id, TilePos to, std::vector<std::string>& lines,
                  const TimedSearch& how) {
    struct State {
        std::shared_ptr<const Game::Impl> game;
        std::vector<std::string> lines;
        int waited;  // ms of the last line if it is a wait
    };
    GruntInfo g;
    if (!host.game() || !host.g.grunt(id, g)) return false;
    if (g.tile == to && how.then.empty()) return true;
    const int w = host.g.tiles_x(), h = host.g.tiles_y();
    const auto walk = [&](TilePos p) {
        return "walk " + std::to_string(id) + " " + std::to_string(p.x) + " " + std::to_string(p.y);
    };
    std::vector<int> dist;
    if (how.clock_only) {
        dist = clock_distance(host.g, *how.lv, g, to);
        if (dist[size_t(g.tile.y * w + g.tile.x)] < 0) return false;
    }
    const auto cost = [&](uint32_t time, TilePos p) {
        const int steps = how.clock_only ? dist[size_t(p.y * w + p.x)]
                                         : std::max(std::abs(p.x - to.x), std::abs(p.y - to.y));
        return int64_t(time) + 600 * int64_t(steps);
    };
    const uint64_t closed = kTraitNogo | kTraitSolid | kTraitWater | kTraitDeath | kTraitHole;  // as in route.h
    const uint32_t start = host.g.time_ms();
    const int health = g.health;  // a way that costs health does not count
    const auto fine = [&] { return host.game() && host.g.grunt(id, g) && g.alive && g.health >= health; };
    const std::shared_ptr<const Game::Impl> origin = host.g.snapshot();
    std::multimap<int64_t, State> todo;
    todo.emplace(cost(start, g.tile), State{origin, {}, 0});
    std::set<std::pair<int, uint32_t>> seen;
    // First arrival that does not survive standing there: only used if no better one follows soon.
    State doomed{nullptr, {}, 0};
    uint32_t doomed_time = 0;
    const auto take = [&](const State& s) {
        host.g.restore(s.game);
        lines.insert(lines.end(), s.lines.begin(), s.lines.end());
        return true;
    };
    for (int n = 0; n < how.budget && !todo.empty(); ++n) {
        if (doomed.game && todo.begin()->first > int64_t(doomed_time) + kBetterArrivalMs) break;
        const State s = std::move(todo.begin()->second);
        todo.erase(todo.begin());
        host.g.restore(s.game);
        if (!host.g.grunt(id, g)) continue;
        const TilePos here = g.tile;

        // Moves: lines to run from here, a wait has none in "walk".
        struct Move {
            std::string first, walk;
        };
        std::vector<Move> moves;
        std::vector<TilePos> shut;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const TilePos p{here.x + dx, here.y + dy};
                if ((!dx && !dy) || p.x < 0 || p.y < 0 || p.x >= w || p.y >= h) continue;
                if (how.clock_only && dist[size_t(p.y * w + p.x)] < 0) continue;
                if (how.lv->clockwork.count(p.y * w + p.x) && (host.g.traits(p) & closed)) {
                    shut.push_back(p);
                } else if (host.g.find_path(id, p).size() == 1) {
                    moves.push_back({"", walk(p)});
                }
            }
        moves.push_back({"wait " + std::to_string(how.wait), ""});
        // One look ahead for all closed neighbours: when does each open while the grunt still stands here unharmed?
        // Only on arriving at a tile: the waits that follow would look at the same openings again.
        for (int t = 0; t < kRestCapMs && !shut.empty() && !s.waited; t += kStepMs) {
            host.step();
            if (!fine() || g.tile != here) break;
            for (size_t i = 0; i < shut.size();) {
                if (host.g.traits(shut[i]) & closed) {
                    ++i;
                    continue;
                }
                moves.push_back({"until walkable " + std::to_string(shut[i].x) + " " + std::to_string(shut[i].y),
                                 walk(shut[i])});
                shut.erase(shut.begin() + std::ptrdiff_t(i));
            }
        }

        for (const Move& m : moves) {
            host.g.restore(s.game);
            if (!m.first.empty() && !runner.run(m.first)) continue;
            if (!m.walk.empty() && !runner.run(m.walk)) continue;
            if (!fine()) continue;
            const TilePos at = g.tile;
            if (how.clock_only && dist[size_t(at.y * w + at.x)] < 0) continue;
            const uint32_t time = host.g.time_ms();
            if (time > start + 120000 || !seen.insert({at.y * w + at.x, time / uint32_t(how.wait)}).second) continue;
            State next{host.g.snapshot(), s.lines, 0};
            if (m.walk.empty()) {
                next.waited = s.waited + how.wait;
                if (s.waited) next.lines.pop_back();
                next.lines.push_back("wait " + std::to_string(next.waited));
            } else {
                if (!m.first.empty()) next.lines.push_back(m.first);
                next.lines.push_back(m.walk);
            }
            if (at == to) {
                std::istringstream then(how.then);
                State done = next;
                bool good = true;
                for (std::string t; good && std::getline(then, t, ';'); done.lines.push_back(t))
                    good = runner.run(t) && fine();
                if (good) {
                    done.game = host.g.snapshot();
                    // With following lines they decide; without, the grunt must not die right after arriving (a trap
                    // about to fire, a bridge about to sink), or the next line of the route has no chance.
                    if (how.then.empty())
                        for (int t = 0; t < kArrivalMs && good; t += kStepMs) {
                            host.step();
                            good = host.won() || fine();
                        }
                    if (good) return take(done);
                    if (!doomed.game) {
                        doomed = std::move(done);
                        doomed_time = time;
                    }
                }
            }
            todo.emplace(cost(time, at), std::move(next));  // also arrived at the wrong time: keep looking
        }
    }
    if (doomed.game) return take(doomed);
    host.g.restore(origin);
    return false;
}

// "reach G X Y": any way, also over arrows and through traps.
int reach_budget = 30000;
int reach_wait = 500;    // -serve uses 200
std::string reach_then;  // "reach G X Y ; line ; line"
bool reach(GameHost& host, Runner& runner, const Level& lv, int id, TilePos to, std::vector<std::string>& lines) {
    TimedSearch how;
    how.budget = reach_budget;
    how.wait = reach_wait;
    how.then = reach_then;
    how.lv = &lv;
    return timed_search(host, runner, id, to, lines, how);
}

bool play(GameHost& host, Runner& runner, const Level& lv, const std::string& line, std::vector<std::string>& lines) {
    std::istringstream in(line);
    std::string verb;
    int id = 0, a = 0, b = 0;
    in >> verb >> id >> a >> b;
    GruntInfo g, e;
    if (verb == "cross") {
        if (!host.game() || !host.g.grunt(id, g)) return false;
        if (cross_quick) {
            const std::vector<TilePos> path = clock_path(host.g, lv, g, TilePos{a, b});
            int budget = 300;
            return !path.empty() && path.size() < 40 && cross_from(host, runner, id, path, 0, lines, budget);
        }
        TimedSearch how;
        how.budget = cross_budget;
        how.wait = cross_wait_step;
        how.then = reach_then;
        how.lv = &lv;
        how.clock_only = true;
        return timed_search(host, runner, id, TilePos{a, b}, lines, how);
    }
    if (host.game() && host.g.grunt(id, g)) {
        TilePos goal{-1, -1};
        if (verb == "walk") goal = TilePos{a, b};
        if (verb == "use" || verb == "toy" || verb == "attack") {
            TilePos t{a, b};
            if (verb == "attack") t = host.g.grunt(a, e) ? e.tile : TilePos{-1, -1};
            const bool near = std::max(std::abs(t.x - g.tile.x), std::abs(t.y - g.tile.y)) <= 1;
            if (t.x >= 0 && !near && deadly(host.g, g.tile, host.g.find_path(id, t, true))) {
                const std::vector<int> d = flood(host.g, g);
                int best = 1 << 30;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        const TilePos n{t.x + dx, t.y + dy};
                        if (n.x < 0 || n.y < 0 || n.x >= host.g.tiles_x() || n.y >= host.g.tiles_y()) continue;
                        const int v = d[size_t(n.y * host.g.tiles_x() + n.x)];
                        if (v >= 0 && v < best) {
                            best = v;
                            goal = n;
                        }
                    }
            }
        }
        if (goal.x >= 0) {
            if (!careful_walk(host, runner, id, goal, lines)) return false;
            if (verb != "walk" &&
                !play_line(host, runner,
                           "walk " + std::to_string(id) + " " + std::to_string(goal.x) + " " + std::to_string(goal.y),
                           lines))
                return false;
        }
    }
    return play_line(host, runner, line, lines);
}

// Was eine Route tut, in Worten für docs/loesungsweg.md: jeder Befehl wird gefahren und an der Wirkung benannt.
// Etappen ohne Wirkung (nur hinlaufen) fallen weg.
std::string thing_at(const Game& game, const Level& lv, TilePos p) {
    for (const auto& it : game.items())
        if (it.tile == p && it.item != "HELPBOX" && it.item != "COIN") return it.item;
    for (const TilePos& q : game.puddles())
        if (q == p) return "Grunt-Pfütze";
    const uint64_t t = game.traits(p);
    if (t & (kTraitSwitch | kTraitLowSwitch)) return "Schalter " + game.rules().type_name(game.tile(p));
    if (std::max(std::abs(p.x - lv.fort.x), std::abs(p.y - lv.fort.y)) <= 1) return "Fort";
    if (t & kTraitGiantRock) return "Riesenfels";
    if (t & kTraitBreak) return "Fels oder Ziegel";
    if (t & kTraitHole) return "Loch";
    if (t & kTraitMound) return "Erdhügel";
    return std::string();
}

void explain(GameHost& host, Runner& runner, const Level& lv, std::istream& in) {
    for (std::string line; std::getline(in, line);) {
        std::istringstream s(line);
        std::string verb;
        int a = 0, x = 0, y = 0;
        s >> verb >> a >> x >> y;
        std::string say;
        if (host.game()) {
            GruntInfo g, e;
            const std::string who = "Grunt " + std::to_string(a);
            const std::string where = " (" + std::to_string(x) + "," + std::to_string(y) + ")";
            if (verb == "walk") {
                const std::string t = thing_at(host.g, lv, TilePos{x, y});
                if (!t.empty()) say = who + " zu " + t + where;
            } else if (verb == "use") {
                host.g.grunt(a, g);
                say = who + " (" + g.tool + ") auf " + thing_at(host.g, lv, TilePos{x, y}) + where;
            } else if (verb == "fire" && y > 0) {
                host.g.grunt(a, g);
                say = who + " (" + g.tool + ") auf " + thing_at(host.g, lv, TilePos{x, y}) + where + ", ohne zu warten";
            } else if ((verb == "useon" || verb == "fire") && host.g.grunt(x, e)) {
                host.g.grunt(a, g);
                say = who + " (" + g.tool + ") auf Gegner " + std::to_string(x) + " (" + e.ai + ")";
            } else if (verb == "toy") {
                host.g.grunt(a, g);
                say = who + " gibt Spielzeug " + g.toy + where;
            } else if (verb == "toyon" && host.g.grunt(x, e)) {
                host.g.grunt(a, g);
                say = who + " gibt Spielzeug " + g.toy + " an Gegner " + std::to_string(x) + " (" + e.ai + ") bei (" +
                      std::to_string(e.tile.x) + "," + std::to_string(e.tile.y) + ")";
            } else if (verb == "attack" && host.g.grunt(x, e)) {
                say = who + " greift Gegner " + std::to_string(x) + " an (" + (e.ai.empty() ? "ohne KI" : e.ai) +
                      (e.tool.empty() ? "" : ", " + e.tool) + ") bei (" + std::to_string(e.tile.x) + "," +
                      std::to_string(e.tile.y) + ")";
            } else if (verb == "give") {
                const std::vector<std::string> slots = host.g.machine_slots();
                if (a >= 0 && a < int(slots.size()))
                    say = "Grunt " + std::to_string(x) + " bekommt aus der Maschine " + slots[size_t(a)];
            } else if (verb == "drop") {
                say = "neuen Grunt auf den Erschaffungspunkt (" + std::to_string(a) + "," + std::to_string(x) + ")";
            }
        }
        if (!runner.run(line)) {
            std::printf("FEHLER bei '%s': %s\n", line.c_str(), runner.error().c_str());
            return;
        }
        if (!say.empty()) std::printf("%s\n", say.c_str());
    }
    std::printf("%s\n", host.won() ? "gewonnen" : "nicht gewonnen");
}

// -play: eine Datei Zeile für Zeile fahren und zeigen, was passiert (Hilfe beim Schreiben der Routen). Zusätzlich zu
// den Befehlen aus route.h: "cross G X Y" (über taktgesteuerte Brücken), "reach G X Y","show", "map X0 Y0 X1 Y1", "path G X Y", "tile X Y",
// "trace 0|1", "clock X0 Y0 X1 Y1", "try LO HI STEP" ... "endtry" (Block mit der ersten Wartezeit von LO bis HI, bei der
// alle Befehle gelingen und keiner der eigenen Gruntz stirbt, etwa für Kugeln im Takt). Diese Hilfszeilen kommen nicht in
// die Ausgabedatei, nur die Befehle des gewählten Durchlaufs.
void show_state(const Game& g) {
    std::printf("  Megaphon liefert als Nächstes '%s'\n", g.next_megaphone_item().c_str());
    std::printf("  t=%u ms, Brunnen %d, gebacken %d, Pfützen", g.time_ms(), g.goo(), g.cooked_grunts());
    for (const TilePos& q : g.puddles()) std::printf(" (%d,%d)", q.x, q.y);
    std::printf("\n");
    for (const GruntInfo& i : g.grunts())
        std::printf("  %2d %s (%d,%d) '%s' '%s' hp %d st %d %s %s%s\n", i.id, enemy(i) ? "Gegner" : "EIGEN ", i.tile.x,
                    i.tile.y, i.tool.c_str(), i.toy.c_str(), i.health, i.stamina, i.ai.c_str(), i.powerup.c_str(),
                    i.busy ? " beschäftigt" : "");
    for (const auto& it : g.items())
        if (it.item != "COIN" && it.item != "HELPBOX") std::printf("  liegt %s (%d,%d)\n", it.item.c_str(), it.tile.x, it.tile.y);
    const std::vector<std::string> slots = g.machine_slots();
    for (size_t i = 0; i < slots.size(); ++i)
        if (!slots[i].empty()) std::printf("  Maschine %zu %s\n", i, slots[i].c_str());
    for (const auto& b : g.rolling_balls())
        std::printf("  Kugel (%d,%d) Richtung %d,%d, %d ms je Kachel\n", b.tile.x, b.tile.y, b.dx, b.dy, b.rate);
}

void show_map(const Game& g, int x0, int y0, int x1, int y1) {
    x1 = std::min(x1, g.tiles_x() - 1);
    y1 = std::min(y1, g.tiles_y() - 1);
    std::printf("      ");
    for (int x = x0; x <= x1; ++x) std::printf("%3d", x);
    std::printf("\n");
    for (int y = y0; y <= y1; ++y) {
        std::printf("  %3d ", y);
        for (int x = x0; x <= x1; ++x) {
            const TilePos p{x, y};
            const int32_t id = g.grunt_at(p);
            GruntInfo i;
            bool item = false;
            for (const auto& it : g.items()) item |= it.tile == p && it.item != "HELPBOX";
            bool puddle = false;
            for (const TilePos& q : g.puddles()) puddle |= q == p;
            const char* ball = nullptr;
            for (const auto& o : g.rolling_balls())
                if (o.tile == p) ball = o.dx > 0 ? " o>" : o.dx < 0 ? " o<" : o.dy > 0 ? " ov" : " o^";
            if (ball)
                std::printf("%s", ball);
            else if (id && g.grunt(id, i))
                std::printf("%c%02d", enemy(i) ? 'e' : '@', id);
            else
                std::printf("  %c", item ? '?' : puddle ? 'q' : gruntz::route::symbol(g, p));
        }
        std::printf("\n");
    }
}

int play_script(GameHost& host, Runner& runner, Level lv, std::istream& in, const std::string& out_file) {
    std::vector<std::string> lines;
    bool trace = false;
    int number = 0, result = 0;
    for (std::string line; std::getline(in, line);) {
        ++number;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream s(line);
        std::string verb;
        int a = 0, b = 0, c = 0, d = 0;
        s >> verb >> a >> b >> c >> d;
        if (verb == "stopp") break;
        if (verb == "show") {
            show_state(host.g);
            continue;
        }
        if (verb == "tile") {
            const TilePos p{a, b};
            std::printf("  (%d,%d) %d %s\n", a, b, host.g.tile(p), host.g.rules().type_name(host.g.tile(p)).c_str());
            continue;
        }
        if (verb == "items") {
            for (const auto& it : host.g.items())
                if (it.item != "HELPBOX") std::printf("  (%d,%d) %s;", it.tile.x, it.tile.y, it.item.c_str());
            std::printf("  verdeckt: %d\n", host.g.hidden_items());
            continue;
        }
        if (verb == "map") {
            show_map(host.g, a, b, c, d);
            continue;
        }
        if (verb == "trace") {
            trace = a != 0;
            continue;
        }
        if (verb == "crossstep") {  // feinere Wartezeiten für cross, etwa 100 statt 500 ms
            cross_wait_step = std::max(a, 50);
            continue;
        }
        if (verb == "clock") {  // Pyramiden im Rechteck schaltet etwas anderes im Takt (Rollkugel): cross wartet
            for (int y = b; y <= d; ++y)
                for (int x = a; x <= c; ++x)
                    if (host.g.rules().type_name(host.g.tile(TilePos{x, y})).compare(0, 7, "PYRAMID") == 0)
                        lv.clockwork.insert(y * host.g.tiles_x() + x);
            continue;
        }
        if (verb == "path") {
            std::printf("  Weg %d:", a);
            for (const TilePos& p : host.g.find_path(a, TilePos{b, c})) std::printf(" (%d,%d)", p.x, p.y);
            std::printf("\n");
            continue;
        }
        if (verb == "try") {  // "try LO HI STEP" ... "endtry": Block mit Wartezeit w = LO, LO+STEP, ... HI davor, der erste
                              // Wert, bei dem alle Befehle gelingen und keiner der eigenen Gruntz stirbt, bleibt
            std::vector<std::string> block;
            for (std::string l; std::getline(in, l);) {
                ++number;
                if (!l.empty() && l.back() == '\r') l.pop_back();
                if (l.compare(0, 6, "endtry") == 0) break;
                block.push_back(l);
            }
            const std::shared_ptr<const Game::Impl> here = host.g.snapshot();
            std::vector<int> alive;
            for (const GruntInfo& i : host.g.grunts())
                if (!enemy(i)) alive.push_back(i.id);
            bool found = false;
            for (int w = a; w <= b && !found; w += std::max(c, 1)) {
                host.g.restore(here);
                std::vector<std::string> tmp;
                bool good = true;
                std::vector<std::string> all;
                if (w > 0) all.push_back("wait " + std::to_string(w));
                for (const std::string& l : block) all.push_back(l);
                for (const std::string& l : all) {
                    std::istringstream s2(l);
                    std::string v2;
                    int a2 = 0, b2 = 0, c2 = 0;
                    s2 >> v2 >> a2 >> b2 >> c2;
                    if (v2.empty() || v2[0] == '#') continue;
                    const bool ok2 = v2 == "cross"   ? play(host, runner, lv, l, tmp)
                                     : v2 == "reach" ? reach(host, runner, lv, a2, TilePos{b2, c2}, tmp)
                                                     : runner.run(l);
                    if (ok2 && v2 != "cross" && v2 != "reach") tmp.push_back(l);
                    if (!ok2) {
                        good = false;
                        break;
                    }
                }
                if (good)
                    for (const int id : alive) {
                        GruntInfo gi;
                        if (!host.game() || !host.g.grunt(id, gi) || !gi.alive) good = false;
                    }
                if (good) {
                    found = true;
                    for (const std::string& l : tmp) lines.push_back(l);
                    std::printf("try: Wartezeit %d ms gilt (Zeile %d, t=%u)\n", w, number, host.g.time_ms());
                }
            }
            if (!found) {
                std::printf("FEHLER Zeile %d: try ohne Erfolg\n", number);
                host.g.restore(here);
                show_state(host.g);
                result = 1;
                break;
            }
            continue;
        }
        const bool ok = verb == "cross"   ? play(host, runner, lv, line, lines)
                        : verb == "reach" ? reach(host, runner, lv, a, TilePos{b, c}, lines)
                                          : runner.run(line);
        if (ok && verb != "cross" && verb != "reach") lines.push_back(line);
        if (!ok) {
            const bool searched = verb == "cross" || verb == "reach";  // the runner's last error is only a failed attempt
            std::printf("FEHLER Zeile %d '%s': %s\n", number, line.c_str(),
                        searched ? "kein Weg" : runner.error().c_str());
            show_state(host.g);
            result = 1;
            break;
        }
        if (trace && !verb.empty() && verb[0] != '#' && verb != "expect") {
            std::printf("%3d %-22s t=%u", number, line.c_str(), host.g.time_ms());
            for (const GruntInfo& i : host.g.grunts())
                if (!enemy(i))
                    std::printf(" | %d (%d,%d) %d %s", i.id, i.tile.x, i.tile.y, i.health, i.tool.c_str());
            std::printf("\n");
        }
    }
    std::printf("%s, Levelzeit %u ms\n", host.won() ? "GEWONNEN" : "nicht gewonnen", host.g.time_ms());
    if (!out_file.empty()) {
        std::ofstream out(out_file);
        for (const std::string& line : lines) out << line << "\n";
    }
    return result;
}

}  // namespace

// -repair: eine Route, die an einer geänderten Regel bricht, kurz vor der Bruchstelle umschreiben. Probiert je Zeile der
// letzten repair_window Zeilen Wartezeiten und Zusatzangriffe und verfolgt weiter, was am weitesten kommt. Die Engine
// ist deterministisch, ein gewinnender Lauf ist also die neue Route.
size_t repair_window = 30;  // -window

struct Fix {
    std::vector<std::string> lines;
    std::deque<std::pair<size_t, std::shared_ptr<const Game::Impl>>> before;  // Stand vor den letzten Zeilen
    size_t fail = 0;                                                        // erste Zeile, die nicht geht
    int added = 0;
    int deleted = 0;
    long long score = 0;
    bool won = false;
    std::string why;
    uint64_t state = 0;          // Stand an der Bruchstelle (eigene Gruntz und Zeit), gegen doppelte Wege
    std::vector<uint64_t> own;   // je gefahrener Zeile: welche eigenen Gruntz (Bit = Nummer % 64) vorher lebten
    std::vector<int> orig;       // je Zeile: Nummer in der Ausgangsroute, -1 = eingefügt
    size_t same = SIZE_MAX;      // erste Zeile der Ausgangsroute, an der der Stand vom alten abweicht
};

// -ref: die Spur (-trace) derselben Route auf dem alten Stand, je Zeile die eigenen Gruntz. Sie führt die Suche:
// wichtiger als weit zu kommen ist, lange so dazustehen wie dort.
struct Unit {
    int id, x, y, health;
    std::string tool, toy;
};
std::vector<std::vector<Unit>> repair_ref;

void read_ref(const std::string& file) {
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);) {
        std::istringstream fields(line);
        std::string no, time, units;
        std::getline(fields, no, '\t');
        std::getline(fields, time, '\t');
        std::getline(fields, units, '\t');
        std::istringstream list(units);
        repair_ref.emplace_back();
        for (std::string u; list >> u;) {
            std::istringstream part(u);
            std::string id, pos, tool, toy, health;
            std::getline(part, id, ':');
            std::getline(part, pos, ':');
            std::getline(part, tool, ':');
            std::getline(part, toy, ':');
            std::getline(part, health, ':');
            repair_ref.back().push_back({std::atoi(id.c_str()), std::atoi(pos.c_str()),
                                         std::atoi(pos.c_str() + pos.find(',') + 1), std::atoi(health.c_str()), tool, toy});
        }
    }
}

bool like_ref(const Game& game, size_t o, const std::string& line) {
    if (o >= repair_ref.size()) return true;
    std::istringstream in(line);
    std::string verb;
    int self = -1;
    in >> verb >> self;
    const std::vector<GruntInfo> all = game.grunts();
    for (const Unit& u : repair_ref[o]) {
        const GruntInfo* g = nullptr;
        for (const GruntInfo& i : all)
            if (i.id == u.id && i.alive) g = &i;
        if (!g || g->tool != u.tool || g->toy != u.toy || g->health + 6 < u.health) return false;
        // Nach "walk" muss der Grunt auch dort stehen.
        if (verb == "walk" && self == u.id && (g->tile.x != u.x || g->tile.y != u.y)) return false;
    }
    return true;
}

std::shared_ptr<const Game::Impl> repair_root;  // Stand vor der ersten Zeile

uint64_t own_mask(const Game& g) {
    uint64_t m = 0;
    for (const GruntInfo& i : g.grunts())
        if (!enemy(i) && i.alive) m |= 1ull << (i.id % 64);
    return m;
}

int repair_health = 0;  // -health: was ein Lebenspunkt gegenüber einer Zeile (10000) zählt

void repair_run(GameHost& h, Runner& r, Fix& f, size_t from) {
    h.g.restore(f.before.back().second);
    f.before.pop_back();
    size_t i = from;
    f.own.resize(from);
    for (size_t j = from; j < f.lines.size(); ++j)
        if (f.orig[j] >= 0) {
            if (f.same >= size_t(f.orig[j])) f.same = SIZE_MAX;  // die Abweichung lag hinter der Änderung
            break;
        }
    for (; i < f.lines.size(); ++i) {
        f.own.push_back(own_mask(h.g));
        f.before.emplace_back(i, h.g.snapshot());
        if (f.before.size() > repair_window + 1) f.before.pop_front();
        if (!r.run(f.lines[i])) break;
        if (h.g.state() == GameState::Running && h.g.time_ms() > 120u * 60000u) break;  // wie kLevelCapMs (campaign_player.cpp)
        if (f.same == SIZE_MAX && f.orig[i] >= 0 && h.g.state() == GameState::Running &&
            !like_ref(h.g, size_t(f.orig[i]), f.lines[i]))
            f.same = size_t(f.orig[i]);
    }
    f.fail = i;
    f.won = i == f.lines.size() && h.won();
    f.why = i < f.lines.size() ? "Zeile " + std::to_string(i + 1) + " '" + f.lines[i] + "': " + r.error() : "nicht gewonnen";
    // Stand an der Bruchstelle: weiter gekommen zählt, dann eigene Gruntz und ihre Gesundheit.
    if (!f.before.empty()) h.g.restore(f.before.back().second);
    long long health = 0;
    f.state = 1469598103934665603ull;
    mix(f.state, h.g.time_ms() / 500);
    for (const GruntInfo& g : h.g.grunts())
        if (!enemy(g) && g.alive) {
            health += 100 + g.health + static_cast<long long>(repair_health) * g.health;
            mix(f.state, uint64_t(g.id) << 32 | uint64_t(g.tile.x) << 16 | uint64_t(g.tile.y));
            mix(f.state, uint64_t(g.health));
            mix(f.state, g.tool);
        }
    const long long same = repair_ref.empty() ? 0 : static_cast<long long>(std::min(f.same, i - std::min<size_t>(i, f.added)));
    f.score = same * 1000000000ll + (static_cast<long long>(i) - f.added) * 10000 + health;
}

std::vector<std::pair<std::string, bool>> repair_edits(const Game& game, const std::string& line, int who,
                                                      const std::string& failed) {
    std::vector<std::pair<std::string, bool>> out;  // Zeile, true = ersetzt die alte
    // Streichen (schon erledigt) nur bei Aktionen, nie Wege oder Bedingungen.
    for (const char* v : {"use ", "toy ", "toyon ", "useon ", "fire "})
        if (line.rfind(v, 0) == 0) out.emplace_back("", true);
    if (line.rfind("use ", 0) == 0 || line.rfind("toy ", 0) == 0) {  // das Ziel liegt jetzt woanders
        std::istringstream words(line);
        std::string v, g;
        int x = -1, y = -1;
        words >> v >> g >> x >> y;
        std::vector<TilePos> near;
        for (const TilePos& p : game.puddles()) near.push_back(p);
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx)
                if (dx || dy) near.push_back({x + dx, y + dy});
        for (const TilePos& p : near)
            out.emplace_back(v + " " + g + " " + std::to_string(p.x) + " " + std::to_string(p.y), true);
    }
    // Was die gescheiterte Bedingung verlangt, selbst herbeiführen.
    std::istringstream want(failed);
    std::string kind, what, a1, a2, a3;
    want >> kind >> what >> a1 >> a2 >> a3;
    if ((kind == "expect" || kind == "until") && what == "at") out.emplace_back("walk " + a1 + " " + a2 + " " + a3, false);
    if ((kind == "expect" || kind == "until") && what == "gone")
        for (const GruntInfo& g : game.grunts())
            if (!enemy(g) && g.alive) out.emplace_back("attack " + std::to_string(g.id) + " " + a1, false);
    for (int ms : {200, 500, 1000, 1500, 2500, 4000, 7000, 12000}) out.emplace_back("wait " + std::to_string(ms), false);
    if (line.compare(0, 5, "wait ") == 0) {
        for (int ms : {0, 500, 2000, 5000}) out.emplace_back("wait " + std::to_string(ms), true);
    }
    const std::vector<GruntInfo> all = game.grunts();
    if (failed.rfind("drop ", 0) == 0)  // der Ofen hat zu wenig Glibber: noch Pfützen aufsaugen
        for (const GruntInfo& g : all)
            if (!enemy(g) && g.alive && g.tool == "GOOBER")
                for (const TilePos& p : game.puddles())
                    out.emplace_back("use " + std::to_string(g.id) + " " + std::to_string(p.x) + " " + std::to_string(p.y),
                                     false);
    std::istringstream in(line);
    std::string verb, rest;
    int self = -1;
    in >> verb >> self;
    std::getline(in, rest);
    // Der genannte Grunt fehlt: ein anderer eigener übernimmt.
    if (self >= 0 && verb != "wait" && verb != "drop" && verb != "give") {
        bool there = false;
        for (const GruntInfo& g : all) there |= g.id == self && g.alive;
        if (!there)
            for (const GruntInfo& g : all)
                if (!enemy(g) && g.alive) out.emplace_back(verb + " " + std::to_string(g.id) + rest, true);
    }
    for (const GruntInfo& me : all) {
        if (enemy(me) || !me.alive || (me.id != who && me.id != self)) continue;
        std::vector<std::pair<int, const GruntInfo*>> near;
        for (const GruntInfo& e : all) {
            const int d = std::max(std::abs(e.tile.x - me.tile.x), std::abs(e.tile.y - me.tile.y));
            if (enemy(e) && e.alive && d <= 6) near.emplace_back(d, &e);
        }
        std::sort(near.begin(), near.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (size_t i = 0; i < near.size() && i < 3; ++i) {
            const std::string ids = std::to_string(me.id) + " " + std::to_string(near[i].second->id);
            out.emplace_back("attack " + ids, false);
            if (!me.toy.empty()) out.emplace_back("toyon " + ids, false);
            if (!me.tool.empty()) out.emplace_back("useon " + ids, false);
        }
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx)
                if (dx || dy)
                    out.emplace_back("walk " + std::to_string(me.id) + " " + std::to_string(me.tile.x + dx) + " " +
                                         std::to_string(me.tile.y + dy),
                                     false);
    }
    if (verb == "walk" || verb == "go") {
        for (const GruntInfo& me : all) {  // weite Umwege vor einem gefährlichen Weg
            if (me.id != self || !me.alive) continue;
            for (int dy = -6; dy <= 6; dy += 3)
                for (int dx = -6; dx <= 6; dx += 3)
                    if (std::abs(dx) > 2 || std::abs(dy) > 2)
                        out.emplace_back("walk " + std::to_string(me.id) + " " + std::to_string(me.tile.x + dx) + " " +
                                             std::to_string(me.tile.y + dy),
                                         false);
        }
        out.emplace_back((verb == "walk" ? "go" : "walk") + line.substr(verb.size()), true);
    }
    return out;
}

// -trace: je Zeile der Route der Stand der eigenen Gruntz, um zwei Engine-Stände zu vergleichen.
int trace(GameHost& h, const std::string& route_file) {
    Runner r(h);
    std::ifstream in(route_file);
    int n = 0;
    for (std::string line; std::getline(in, line);) {
        ++n;
        h.deaths.clear();
        const bool ok = r.run(line);
        std::printf("%d\t%u\t", n, h.g.state() == GameState::Running ? h.g.time_ms() : 0u);
        for (const GruntInfo& g : h.g.grunts())
            if (!enemy(g) && g.alive)
                std::printf("%d:%d,%d:%s:%s:%d ", g.id, g.tile.x, g.tile.y, g.tool.c_str(), g.toy.c_str(), g.health);
        int ovens = 0;
        for (int i = 0; i < Game::kOvens; ++i) ovens += h.g.oven(i);
        std::string pud;
        for (const TilePos& p : h.g.puddles()) pud += " " + std::to_string(p.x) + "," + std::to_string(p.y);
        std::string balls;  // Kachel und Richtung jeder Rollkugel
        for (const Game::BallInfo& k : h.g.rolling_balls())
            balls += " " + std::to_string(k.tile.x) + "," + std::to_string(k.tile.y) + ":" + std::to_string(k.dx) +
                     std::to_string(k.dy);
        std::string foes;  // Nummer und Kachel jedes lebenden Gegners
        for (const GruntInfo& g : h.g.grunts())
            if (enemy(g) && g.alive)
                foes += " " + std::to_string(g.id) + ":" + std::to_string(g.tile.x) + "," + std::to_string(g.tile.y);
        std::printf("\t%s [tot:%s]\t%d/%d\t%s\t%s\t%s\n", (ok ? line : "FEHLER " + line + ": " + r.error()).c_str(),
                    h.deaths.c_str(), ovens, h.g.goo(), pud.c_str(), balls.c_str(), foes.c_str());
        if (!ok) break;
    }
    return 0;
}

// -serve: viele Varianten einer Route schnell fahren, für ein Skript davor. Schnappschüsse der Zeilenstände bleiben,
// also läuft je Variante nur der Rest. Eingabe: "L n" und n Zeilen setzt die Route; "J von bis n" und n Zeilen fährt
// sie mit den Zeilen [von, bis) ersetzt ("reach" und "cross" werden wie bei -play ausgeschrieben). Antwort: "Z zeile
// fehler gesamt", die Ersatzzeilen ("+"), verlorene Gruntz ("D nr index"), die letzten Stände ("U index ..."),
// die Gegner ("F ..."), die Meldung ("M ...") und "."
int serve(GameHost& h, const Level& lv) {
    reach_budget = 30000;
    reach_wait = 200;
    Runner r(h);
    std::vector<std::string> base;
    std::map<size_t, std::shared_ptr<const Game::Impl>> snaps{{0, h.g.snapshot()}};
    const auto read = [](size_t n) {
        std::vector<std::string> lines(n);
        for (std::string& l : lines) {
            std::getline(std::cin, l);
            if (!l.empty() && l.back() == '\r') l.pop_back();
        }
        return lines;
    };
    for (std::string head; std::getline(std::cin, head);) {
        std::istringstream in(head);
        std::string kind;
        size_t a = 0, b = 0, n = 0;
        in >> kind >> a;
        if (kind == "L") {
            const std::vector<std::string> next = read(a);
            size_t same = 0;
            while (same < next.size() && same < base.size() && next[same] == base[same]) ++same;
            snaps.erase(snaps.upper_bound(same), snaps.end());
            base = next;
            continue;
        }
        in >> b >> n;
        const std::vector<std::string> swap = read(n);
        const auto from = std::prev(snaps.upper_bound(a));
        h.g.restore(from->second);
        size_t i = from->first;
        std::map<int, size_t> lost;
        std::deque<std::pair<size_t, std::string>> units;
        std::set<int> alive;
        const auto note = [&](size_t index) {
            std::string text;
            std::set<int> now;
            for (const GruntInfo& g : h.g.grunts())
                if (!enemy(g) && g.alive) {
                    now.insert(g.id);
                    text += " " + std::to_string(g.id) + ":" + std::to_string(g.tile.x) + "," +
                            std::to_string(g.tile.y) + ":" + std::to_string(g.health);
                }
            for (const int id : alive)
                if (!now.count(id)) lost[id] = index;
            alive = std::move(now);
            units.emplace_back(index, std::move(text));
            if (units.size() > 60) units.pop_front();
        };
        note(i);
        std::string why;
        std::vector<std::string> done;
        const auto run = [&](const std::string& line) {
            if (h.g.state() == GameState::Running && h.g.time_ms() > 120u * 60000u) {
                why = "Zeit um";
                return false;
            }
            if (r.run(line)) return true;
            why = line + ": " + r.error();
            return false;
        };
        bool bad = false;
        size_t count = i;  // Zeilen der neuen Route, die gelaufen sind
        for (; i < a && !bad; ++i) {
            if (!(bad = !run(base[i]))) {
                ++count;
                note(count);
                if ((i + 1) % 50 == 0 || i + 60 >= a) snaps.emplace(i + 1, h.g.snapshot());
            }
        }
        for (size_t j = 0; j < swap.size() && !bad; ++j) {
            std::istringstream words(swap[j]);
            std::string verb;
            int id = -1, x = -1, y = -1;
            words >> verb >> id >> x >> y;
            const size_t before = done.size();
            if (verb == "reach" || verb == "cross") {
                const size_t semi = swap[j].find(';');
                reach_then = semi == std::string::npos ? "" : swap[j].substr(swap[j].find_first_not_of(' ', semi + 1));
                const bool ok = verb == "reach" ? reach(h, r, lv, id, TilePos{x, y}, done)
                                                : play(h, r, lv, swap[j], done);
                reach_then.clear();
                if ((bad = !ok)) why = swap[j] + ": kein Weg";
            } else if (!(bad = !run(swap[j]))) {
                done.push_back(swap[j]);
            }
            if (!bad) {
                count += done.size() - before;
                note(count);
            }
        }
        for (size_t j = b; j < base.size() && !bad; ++j) {
            if (!(bad = !run(base[j]))) {
                ++count;
                note(count);
            }
        }
        const size_t total = a + done.size() + base.size() - b;
        if (!bad && !h.won()) bad = true, why = "nicht gewonnen";
        std::printf("Z %zu %d %zu\n", count + 1, bad ? 1 : 0, total);
        for (const std::string& line : done) std::printf("+%s\n", line.c_str());
        for (const auto& [id, index] : lost) std::printf("D %d %zu\n", id, index);
        for (const auto& [index, text] : units) std::printf("U %zu%s\n", index, text.c_str());
        std::printf("F");
        for (const GruntInfo& g : h.g.grunts())
            if (enemy(g) && g.alive) std::printf(" %d:%d,%d", g.id, g.tile.x, g.tile.y);
        std::printf("\nM %s\n.\n", why.c_str());
        std::fflush(stdout);
        if (snaps.size() > 260)  // ponytail: älteste Zwischenstände weg, die 50er-Stände bleiben
            for (auto it = snaps.begin(); it != snaps.end() && snaps.size() > 200;)
                it = it->first % 50 ? snaps.erase(it) : std::next(it);
    }
    return 0;
}

int repair(GameHost& h, const std::string& route_file, const std::string& out_file, int seconds) {
    Runner r(h);
    auto start = std::make_shared<Fix>();
    std::ifstream in(route_file);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        start->orig.push_back(int(start->lines.size()));
        start->lines.push_back(line);
    }
    repair_root = h.g.snapshot();
    start->before.emplace_back(0, repair_root);
    repair_run(h, r, *start, 0);
    std::printf("Start: %s\n", start->why.c_str());
    std::multimap<long long, std::shared_ptr<Fix>> open{{start->score, start}};
    std::set<uint64_t> seen{start->state};
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    long long best = start->score;
    size_t runs = 0, turn = 0;
    std::shared_ptr<Fix> done = start->won ? start : nullptr;
    while (!done && !open.empty() && std::chrono::steady_clock::now() < until) {
        // Abwechselnd der Weg nah am alten Lauf und der, der am weitesten kommt.
        auto pick = std::prev(open.end());
        if (++turn % 2 == 0)
            for (auto it = open.begin(); it != open.end(); ++it)
                if (it->second->fail - it->second->added > pick->second->fail - pick->second->added) pick = it;
        const std::shared_ptr<Fix> node = pick->second;
        open.erase(pick);
        // Die Nummer des Grunts, an dem es hing.
        int who = -1;
        if (node->fail < node->lines.size()) {
            std::istringstream words(node->lines[node->fail]);
            std::string verb, arg;
            words >> verb >> arg;
            if (verb == "until" || verb == "expect") words >> arg;
            who = std::atoi(arg.c_str());
        }
        // Ist der Grunt schon früher gefallen, liegt die Ursache dort: Fenster an die Todeszeile setzen.
        if (who >= 0 && (node->lines[std::min(node->fail, node->lines.size() - 1)].rfind("drop ", 0) == 0 ||
                         node->why.find("Level ist zu Ende") != std::string::npos ||
                         node->why.find("Level ist schon zu Ende") != std::string::npos)) {
            who = -1;
            for (size_t i = node->own.size(); i-- > 1 && who < 0;)
                for (int bit = 0; bit < 64; ++bit)
                    if ((node->own[i - 1] >> bit & 1) && !(node->own[i] >> bit & 1)) who = bit;
        }
        size_t died = node->own.size();
        if (who >= 0)
            while (died > 0 && !(node->own[died - 1] >> (who % 64) & 1)) --died;
        // Ebenso, wenn der Stand schon früher vom alten abweicht.
        for (size_t j = 0; j < node->orig.size() && !repair_ref.empty(); ++j)
            if (node->orig[j] >= 0 && size_t(node->orig[j]) == node->same) died = std::min(died, j + 1);
        if (died > 0 && died + 2 < node->fail) {
            const size_t end = died, begin = end > repair_window ? end - repair_window : 0;
            h.g.restore(repair_root);
            std::deque<std::pair<size_t, std::shared_ptr<const Game::Impl>>> before;
            for (size_t i = 0; i < end; ++i) {
                if (i >= begin) before.emplace_back(i, h.g.snapshot());
                r.run(node->lines[i]);
            }
            node->before = std::move(before);
        }
        // Stirbt er unterwegs (Rollkugel, Wolke, Falle): den Weg Kachel für Kachel mit passenden Wartezeiten gehen.
        const size_t at = node->before.empty() ? SIZE_MAX : node->before.back().first;
        const bool here = at == node->fail && node->why.find("gestorben") != std::string::npos;
        if (at < node->lines.size() && (here || (at + 1 == died && at < node->fail))) {
            std::istringstream words(node->lines[at]);
            std::string verb;
            int id = -1, x = -1, y = -1;
            words >> verb >> id >> x >> y;
            const bool act = verb == "use" || verb == "toy";
            if ((verb == "walk" || verb == "go" || act) && (here || id == who)) {
                h.g.restore(node->before.back().second);
                std::vector<TilePos> path = h.g.find_path(id, TilePos{x, y}, act);
                if (act && !path.empty()) path.pop_back();  // bis neben das Ziel, dann die Zeile selbst
                std::vector<std::string> steps;
                int budget = 1500;
                if (!path.empty() && path.size() < 40 && cross_from(h, r, id, path, 0, steps, budget) && !steps.empty()) {
                    if (act) steps.push_back(node->lines[at]);
                    auto child = std::make_shared<Fix>();
                    child->lines = node->lines;
                    child->orig = node->orig;
                    child->same = node->same;
                    child->deleted = node->deleted;
                    const size_t k = at, extra = steps.size() - 1;
                    child->lines.erase(child->lines.begin() + k);
                    child->lines.insert(child->lines.begin() + k, steps.begin(), steps.end());
                    child->orig.insert(child->orig.begin() + k, extra, -1);
                    child->added = node->added + int(extra);
                    child->before = node->before;
                    repair_run(h, r, *child, k);
                    std::printf("Etappenweg in Zeile %zu (%zu Schritte): %s\n", k + 1, steps.size(), child->why.c_str());
                    if (child->won)
                        done = child;
                    else if (seen.insert(child->state).second)
                        open.emplace(child->score, std::move(child));
                }
            }
        }
        // Kein Grunt im Ofen: vor dem "drop" so viele Pfützen aufsaugen, bis einer fertig ist, als ein Manöver.
        if (node->fail < node->lines.size() && node->lines[node->fail].rfind("drop ", 0) == 0 && !node->before.empty() &&
            node->before.back().first == node->fail) {
            h.g.restore(node->before.back().second);
            std::vector<std::string> steps;
            const auto ready = [&] {
                for (int i = 0; i < Game::kOvens; ++i)
                    if (h.g.oven(i)) return true;
                return false;
            };
            for (int tries = 0; tries < 12 && !ready() && h.game(); ++tries) {
                bool sucked = false;
                for (const GruntInfo& g : h.g.grunts()) {
                    if (enemy(g) || !g.alive || g.tool != "GOOBER") continue;
                    std::vector<TilePos> pud = h.g.puddles();
                    std::sort(pud.begin(), pud.end(), [&](TilePos a, TilePos b) {
                        return std::max(std::abs(a.x - g.tile.x), std::abs(a.y - g.tile.y)) <
                               std::max(std::abs(b.x - g.tile.x), std::abs(b.y - g.tile.y));
                    });
                    for (const TilePos& p : pud) {
                        const auto here = h.g.snapshot();
                        const std::string use =
                            "use " + std::to_string(g.id) + " " + std::to_string(p.x) + " " + std::to_string(p.y);
                        if (r.run(use)) {
                            steps.push_back(use);
                            sucked = true;
                            break;
                        }
                        h.g.restore(here);
                    }
                    if (sucked) break;
                }
                if (!sucked) break;
            }
            if (!steps.empty()) {
                steps.push_back("wait 8000");
                steps.push_back(node->lines[node->fail]);
                auto child = std::make_shared<Fix>();
                child->lines = node->lines;
                child->orig = node->orig;
                child->same = node->same;
                child->deleted = node->deleted;
                const size_t k = node->fail, extra = steps.size() - 1;
                child->lines.erase(child->lines.begin() + k);
                child->lines.insert(child->lines.begin() + k, steps.begin(), steps.end());
                child->orig.insert(child->orig.begin() + k, extra, -1);
                child->added = node->added + int(extra);
                child->before = node->before;
                repair_run(h, r, *child, k);
                std::printf("Ofen in Zeile %zu (%zu Zeilen): %s\n", k + 1, steps.size(), child->why.c_str());
                if (child->won)
                    done = child;
                else if (seen.insert(child->state).second)
                    open.emplace(child->score, std::move(child));
            }
        }
        for (size_t n = node->before.size(); n-- > 0 && !done;) {
            const size_t k = node->before[n].first;
            h.g.restore(node->before[n].second);
            for (const auto& [text, replace] : repair_edits(h.g, k < node->lines.size() ? node->lines[k] : "", who,
                                                  node->fail < node->lines.size() ? node->lines[node->fail] : "")) {
                if (std::chrono::steady_clock::now() >= until) break;
                // Streichen nur an der Bruchzeile und höchstens dreimal, sonst wäre Weglassen schon Fortschritt.
                if (text.empty() && (k != node->fail || node->deleted >= 3)) continue;
                auto child = std::make_shared<Fix>();
                child->deleted = node->deleted + (text.empty() ? 1 : 0);
                child->lines = node->lines;
                child->orig = node->orig;
                child->same = node->same;
                if (replace)
                    child->lines[k] = text;
                else
                    child->lines.insert(child->lines.begin() + k, text), child->orig.insert(child->orig.begin() + k, -1);
                child->added = node->added + (replace ? 0 : 1);
                child->before.assign(node->before.begin(), node->before.begin() + n + 1);
                repair_run(h, r, *child, k);
                ++runs;
                if (child->won) {
                    done = child;
                    break;
                }
                // Gleiche Stände nur einmal, Rückschritte gar nicht.
                if ((child->fail - child->added < node->fail - node->added && child->same <= node->same) || !seen.insert(child->state).second) continue;
                if (child->score > best) {
                    best = child->score;
                    std::printf("%zu Läufe: %s\n", runs, child->why.c_str());
                    std::fflush(stdout);
                    // Zwischenstand: ein neuer Aufruf setzt hier an.
                    std::ofstream part(out_file + ".part", std::ios::binary);
                    for (const std::string& line : child->lines) part << line << "\n";
                }
                open.emplace(child->score, std::move(child));
                if (open.size() > 400) open.erase(open.begin());
            }
        }
    }
    if (!done) {
        std::printf("offen nach %zu Läufen\n", runs);
        return 1;
    }
    std::ofstream out(out_file, std::ios::binary);
    for (const std::string& line : done->lines) out << line << "\n";
    std::printf("gewonnen nach %zu Läufen, %d Zeilen dazu\n", runs, done->added);
    return 0;
}

namespace {

// The command line after <game folder> <level>.
struct Args {
    std::string prefix_file, out_file, explain_file, play_file, repair_file, trace_file;
    int seconds = 120, threads = 8, toy_value = 20;
    uint64_t patience = 4000;  // nodes without a new milestone before an earlier one gets its turn again
    bool probe = false, serving = false;
};

Args parse_args(int argc, char** argv) {
    Args a;
    for (int i = 3; i < argc; i += 2) {
        const std::string k = argv[i];
        if (k == "-probe") a.probe = true;
        if (k == "-serve") a.serving = true;
        if (i + 1 >= argc) break;
        if (k == "-prefix") a.prefix_file = argv[i + 1];
        if (k == "-out") a.out_file = argv[i + 1];
        if (k == "-explain") a.explain_file = argv[i + 1];
        if (k == "-play") a.play_file = argv[i + 1];
        if (k == "-seconds") a.seconds = std::atoi(argv[i + 1]);
        if (k == "-threads") a.threads = std::atoi(argv[i + 1]);
        if (k == "-toys") a.toy_value = std::atoi(argv[i + 1]);
        if (k == "-repair") a.repair_file = argv[i + 1];
        if (k == "-trace") a.trace_file = argv[i + 1];
        if (k == "-ref") read_ref(argv[i + 1]);
        if (k == "-window") repair_window = size_t(std::atoi(argv[i + 1]));
        if (k == "-health") repair_health = std::atoi(argv[i + 1]);
        if (k == "-patience") a.patience = uint64_t(std::atoi(argv[i + 1]));
    }
    return a;
}

// Checkpoint switches whose tile asks for SWITCH_CHECK, with the pyramids they lower.
void read_checks(const Game& game, const WwdLevel& wwd, Level& lv) {
    for (const WwdObject& o : wwd.main_plane().objects) {
        if (o.logic != "TileTriggerSwitch") continue;
        Check c;
        c.tile = tile_at(o.x, o.y);
        if (game.rules().type_name(game.tile(c.tile)).compare(0, 12, "SWITCH_CHECK") != 0) continue;
        c.need = o.smarts ? pickup_item(o.smarts) : std::string();
        for (const WwdObject& t : wwd.main_plane().objects) {
            if (t.logic != "TileTrigger") continue;
            for (const WwdRect* rc : {&t.move_rect, &t.hit_rect, &t.attack_rect})
                for (const int32_t v : {rc->left, rc->top, rc->right, rc->bottom})
                    if (v && TilePos{v / 256, v % 256} == c.tile) c.pyramids.push_back(tile_at(t.x, t.y));
        }
        for (const TilePos& p : c.pyramids)
            if (game.traits(p) & (kTraitSolid | kTraitNogo))
                if (std::find(lv.check_pyramids.begin(), lv.check_pyramids.end(), p) == lv.check_pyramids.end())
                    lv.check_pyramids.push_back(p);
        lv.checks.push_back(c);
    }
}

// What the search knows of the level from the start: fort, switches, wormholes (g_wormholes), distances, pads.
Level read_level(const Game& game, const WwdLevel& wwd, int toy_value) {
    Level lv;
    lv.toy_value = toy_value;
    for (const WwdObject& o : wwd.main_plane().objects) {
        if (o.logic == "ExitTrigger") {
            lv.fort = tile_at(o.x, o.y);
            std::printf("Fort (%d,%d)\n", lv.fort.x, lv.fort.y);
        }
        if (o.logic == "TileTriggerSwitch") lv.switches.push_back(tile_at(o.x, o.y));
        const TilePos at_object = tile_at(o.x, o.y);
        if (o.logic == "TileTrigger" && (game.traits(at_object) & kTraitAuto))
            lv.clockwork.insert(at_object.y * game.tiles_x() + at_object.x);
    }
    for (const WwdObject& o : wwd.main_plane().objects) {
        if (o.logic == "Teleporter") g_wormholes.push_back({tile_at(o.x, o.y), TilePos{o.speed_x, o.speed_y}});
        if (o.logic == "SecretTeleporterTrigger") {
            lv.switches.push_back(tile_at(o.x, o.y));
            g_wormholes.push_back({TilePos{o.score, o.points}, TilePos{o.speed_x, o.speed_y}});
        }
    }
    std::vector<TilePos> stones;
    for (const auto& it : game.items())
        if (it.item.compare(0, 9, "WARPSTONE") == 0) stones.push_back(it.tile);
    for (const WwdObject& o : wwd.main_plane().objects)
        if ((o.logic == "CoveredPowerup" || o.logic == "GiantRock") &&
            pickup_item(o.powerup).compare(0, 9, "WARPSTONE") == 0)
            stones.push_back(tile_at(o.x, o.y));
    lv.to_stone = relaxed(game, stones);
    lv.to_fort = relaxed(game, {lv.fort});
    read_checks(game, wwd, lv);
    for (int y = 0; y < game.tiles_y(); ++y)
        for (int x = 0; x < game.tiles_x(); ++x)
            if (game.creation_pad(TilePos{x, y})) lv.pads.push_back(TilePos{x, y});
    return lv;
}

void print_gruntz(const Game& game) {
    for (const GruntInfo& g : game.grunts())
        std::printf("  %d team %d (%d,%d) '%s' '%s' %d\n", g.id, g.team, g.tile.x, g.tile.y, g.tool.c_str(),
                    g.toy.c_str(), g.health);
}

// Plays the lines of -prefix like the tries: long ways in stages around dangers, "cross G X Y" over clocked bridges.
// false: a line fails, what is said.
bool play_prefix(GameHost& first, Runner& runner, const Level& lv, const std::string& prefix_file,
                 std::vector<std::string>& start_lines) {
    std::ifstream in(prefix_file);
    for (std::string line; std::getline(in, line);) {
        if (line.empty() || line[0] == '#') continue;
        // Finished lines unchanged, only "cross" is resolved into steps and waits.
        bool ok = true;
        if (line.compare(0, 6, "cross ") == 0)
            ok = play(first, runner, lv, line, start_lines);
        else if ((ok = runner.run(line)))
            start_lines.push_back(line);
        if (!ok) {
            std::printf("Vorlauf scheitert an '%s': %s\n", line.c_str(), runner.error().c_str());
            print_gruntz(first.g);
            return false;
        }
    }
    return true;
}

// Tries every command from the state after the prefix on its own and names the result.
void probe(GameHost& first, Runner& runner, const Level& lv) {
    const std::shared_ptr<const Game::Impl> at_start = first.g.snapshot();
    for (const GruntInfo& g : first.g.grunts())
        std::printf("  %d team %d (%d,%d) '%s' '%s' %d %s\n", g.id, g.team, g.tile.x, g.tile.y, g.tool.c_str(),
                    g.toy.c_str(), g.health, g.ai.c_str());
    for (const auto& it : first.g.items())
        if (it.item != "COIN" && it.item != "HELPBOX")
            std::printf("  liegt %s (%d,%d)\n", it.item.c_str(), it.tile.x, it.tile.y);
    for (const std::string& slot : first.g.machine_slots())
        if (!slot.empty()) std::printf("  Maschine %s\n", slot.c_str());
    std::printf("  Brunnen %d, gebacken %d\n", first.g.goo(), first.g.cooked_grunts());
    for (const std::vector<std::string>& action : actions(first.g, lv)) {
        first.g.restore(at_start);
        std::string text;
        std::vector<std::string> done_lines;
        for (const std::string& line : action) {
            text += line;
            if (!play(first, runner, lv, line, done_lines))
                text += " -> " + runner.error() + " nach " + std::to_string(done_lines.size()) + " Zeilen";
        }
        std::string ends;
        for (const GruntInfo& g : first.g.grunts())
            if (!enemy(g))
                ends += "  [" + std::to_string(g.id) + " " + std::to_string(g.tile.x) + "," + std::to_string(g.tile.y) +
                        " " + g.tool + "]";
        std::printf("%s%s%s\n", text.c_str(), first.won() ? " GEWONNEN" : "", ends.c_str());
    }
}

using ScoreQueue = std::priority_queue<std::shared_ptr<Node>, std::vector<std::shared_ptr<Node>>, ByScore>;
using NoveltyQueue = std::priority_queue<std::shared_ptr<Node>, std::vector<std::shared_ptr<Node>>, ByNovelty>;

// Best first search over the commands of a player, by score and by novelty in turn, on threads of its own. Every new
// milestone starts a fresh frontier; when it has been worked on long without a new one, an earlier one gets its turn.
class Search {
public:
    Search(const GameData& data, const WwdLevel& wwd, int quest, const Level& lv, const Args& args)
        : data_(data), wwd_(wwd), quest_(quest), lv_(lv), seconds_(args.seconds), patience_(args.patience) {}

    void run(const GameHost& first, const std::vector<std::string>& start_lines, int threads);
    // Writes the solution or the best state and ends the program.
    [[noreturn]] void report(const std::string& path, const std::string& out_file);

private:
    struct Frontier {
        ScoreQueue by_score;
        NoveltyQueue by_novelty;
        int milestone = 0;
        uint64_t spent = 0;
    };

    void work();
    void back_to_earlier();  // under lock_
    std::shared_ptr<Node> take();
    void expand(GameHost& host, Runner& run, const std::shared_ptr<Node>& n);
    bool try_action(GameHost& host, Runner& run, const Node& n, const std::vector<std::string>& action,
                    std::vector<std::string>& lines);
    void add(GameHost& host, const Node& n, const Judged& j, std::vector<std::string> lines);  // under lock_

    const GameData& data_;
    const WwdLevel& wwd_;
    const int quest_;
    const Level& lv_;
    const int seconds_;
    const uint64_t patience_;
    std::chrono::steady_clock::time_point begin_;

    std::mutex lock_;
    ScoreQueue by_score_;
    NoveltyQueue by_novelty_;
    std::unordered_set<uint64_t> seen_;
    std::unordered_set<uint32_t> atoms_;
    std::vector<std::string> solution_, best_lines_;
    std::shared_ptr<const Game::Impl> best_state_;
    double best_ = -1e18;
    std::atomic<bool> done_{false};
    std::atomic<int> working_{0};
    uint64_t counter_ = 0, nodes_ = 0, turn_ = 0;
    std::vector<Frontier> earlier_;
    int milestone_ = 0;
    uint64_t spent_ = 0;
    size_t live_ = 0;
};

void Search::run(const GameHost& first, const std::vector<std::string>& start_lines, int threads) {
    {
        auto n = std::make_shared<Node>();
        n->state = first.g.snapshot();
        n->lines = start_lines;
        by_score_.push(n);
        by_novelty_.push(n);
    }
    begin_ = std::chrono::steady_clock::now();
    cross_quick = true;
    std::vector<std::thread> pool;
    for (int i = 0; i < threads; ++i) pool.emplace_back([this] { work(); });
    for (std::thread& t : pool) t.join();
}

// For a long time no new milestone, or nothing left open: back to the one before, both in turn.
void Search::back_to_earlier() {
    Frontier f = std::move(earlier_.back());
    earlier_.pop_back();
    if (!by_score_.empty() || !by_novelty_.empty()) {
        Frontier now{std::move(by_score_), std::move(by_novelty_), milestone_, 0};
        earlier_.insert(earlier_.begin(), std::move(now));
    }
    by_score_ = std::move(f.by_score);
    by_novelty_ = std::move(f.by_novelty);
    spent_ = 0;
}

// The next node not taken yet, by score and by novelty in turn; nullptr: none open.
std::shared_ptr<Node> Search::take() {
    std::lock_guard<std::mutex> l(lock_);
    if (!earlier_.empty() && (spent_ > patience_ || (by_score_.empty() && by_novelty_.empty()))) back_to_earlier();
    ++spent_;
    std::shared_ptr<Node> n;
    for (int tries = 0; tries < 2 && !n; ++tries) {
        const bool novel = (turn_++ & 1) != 0;
        while (!n && !(novel ? by_novelty_.empty() : by_score_.empty())) {
            std::shared_ptr<Node> c = novel ? by_novelty_.top() : by_score_.top();
            if (novel)
                by_novelty_.pop();
            else
                by_score_.pop();
            if (!c->taken) {
                c->taken = true;
                n = c;
            }
        }
    }
    if (n) ++working_;
    return n;
}

void Search::work() {
    GameHost host;
    host.g.load(data_, wwd_, quest_, Game::kLoadingLeadMs);
    Runner run(host);
    while (!done_) {
        const std::shared_ptr<Node> n = take();
        if (!n) {
            if (working_ == 0) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }
        expand(host, run, n);
        {
            std::lock_guard<std::mutex> l(lock_);
            n->state.reset();
            --live_;
        }
        --working_;
    }
}

// Plays one action from the state of n. Died at a trap or a ball in its clock? Set off again later.
bool Search::try_action(GameHost& host, Runner& run, const Node& n, const std::vector<std::string>& action,
                        std::vector<std::string>& lines) {
    bool ok = true;
    for (const std::string& line : action)
        if (ok) ok = play(host, run, lv_, line, lines);
    for (int wait = 900;
         !ok && wait <= 2700 && action.size() == 1 && run.error().find("gestorben") != std::string::npos; wait += 900) {
        host.g.restore(n.state);
        lines = n.lines;
        ok = play_line(host, run, "wait " + std::to_string(wait), lines) && play(host, run, lv_, action[0], lines);
    }
    return ok;
}

void Search::expand(GameHost& host, Runner& run, const std::shared_ptr<Node>& n) {
    host.g.restore(n->state);
    const std::vector<std::vector<std::string>> todo = actions(host.g, lv_);
    for (const std::vector<std::string>& action : todo) {
        if (done_) break;
        if (std::chrono::steady_clock::now() - begin_ > std::chrono::seconds(seconds_)) done_ = true;
        host.g.restore(n->state);
        std::vector<std::string> lines = n->lines;
        if (!try_action(host, run, *n, action, lines)) continue;
        if (host.won()) {
            std::lock_guard<std::mutex> l(lock_);
            if (solution_.empty()) solution_ = lines;
            done_ = true;
            break;
        }
        if (!host.game()) continue;
        const Judged j = judge(host.g, lv_, lines.size());
        std::lock_guard<std::mutex> l(lock_);
        add(host, *n, j, std::move(lines));
    }
}

void Search::add(GameHost& host, const Node& n, const Judged& j, std::vector<std::string> lines) {
    ++nodes_;
    if (!seen_.insert(j.key).second) return;
    auto c = std::make_shared<Node>();
    for (const uint32_t a : j.atoms) c->novelty += atoms_.insert(a).second ? 1 : 0;
    c->score = j.score;
    c->visited = n.visited;
    c->visited.resize(j.reach.size(), 0);
    for (size_t i = 0; i < j.reach.size(); ++i) c->visited[i] |= j.reach[i];
    for (const uint8_t v : c->visited) c->score += v * 4.0;
    c->order = ++counter_;
    c->lines = std::move(lines);
    if (c->score > best_) {
        best_ = c->score;
        best_lines_ = c->lines;
        best_state_ = host.g.snapshot();
    }
    if (j.milestone > milestone_) {
        earlier_.push_back(Frontier{std::move(by_score_), std::move(by_novelty_), milestone_, spent_});
        by_score_ = {};
        by_novelty_ = {};
        milestone_ = j.milestone;
        spent_ = 0;
    }
    if (live_ < 150000) {
        c->state = host.g.snapshot();
        ++live_;
        by_score_.push(c);
        by_novelty_.push(c);
    }
}

void Search::report(const std::string& path, const std::string& out_file) {
    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin_).count();
    std::printf("%s: %llu Versuche, %zu Zustände, %.1f s\n", path.c_str(), static_cast<unsigned long long>(nodes_),
                seen_.size(), took);
    const bool won = !solution_.empty();
    const std::vector<std::string>& result = won ? solution_ : best_lines_;
    if (!won && best_state_) {
        GameHost h;
        h.g.load(data_, wwd_, quest_, Game::kLoadingLeadMs);
        h.g.restore(best_state_);
        std::printf("nicht gelöst, bester Stand (%.0f) nach %zu Zeilen:\n", best_, result.size());
        print_gruntz(h.g);
    }
    if (!out_file.empty()) {
        std::ofstream out(out_file + (won ? "" : ".offen"));
        for (const std::string& s : result) out << s << "\n";
        if (won) out << "until won\n";
    } else {
        for (const std::string& s : result) std::printf("%s\n", s.c_str());
    }
    // Taking down tens of thousands of game states one by one takes minutes, the operating system is faster at it.
    std::fflush(stdout);
    std::_Exit(won ? 0 : 1);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("route_search <spielverzeichnis> <level> [-prefix f] [-out f] [-seconds n] [-threads n]\n");
        return 2;
    }
    const Args args = parse_args(argc, argv);
    const GameData data(argv[1]);
    const std::string path = level_path(argv[2]);
    const WwdLevel wwd = WwdLevel::decode(data.load(path));
    const size_t at = path.rfind("LEVEL");
    const int quest = at != std::string::npos ? std::atoi(path.c_str() + at + 5) : 0;

    GameHost first;
    first.g.load(data, wwd, quest, Game::kLoadingLeadMs);
    const Level lv = read_level(first.g, wwd, args.toy_value);

    std::vector<std::string> start_lines;
    Runner runner(first);
    if (args.serving) return serve(first, lv);
    if (!args.explain_file.empty()) {
        std::ifstream in(args.explain_file);
        explain(first, runner, lv, in);
        return 0;
    }
    if (!args.play_file.empty()) {
        std::ifstream in(args.play_file);
        return play_script(first, runner, lv, in, args.out_file);
    }
    if (!args.trace_file.empty()) return trace(first, args.trace_file);
    if (!args.repair_file.empty()) return repair(first, args.repair_file, args.out_file, args.seconds);
    if (!args.prefix_file.empty()) {
        if (!play_prefix(first, runner, lv, args.prefix_file, start_lines)) return 1;
    } else {
        const char* line = "wait 8000";  // the Gruntz come in
        runner.run(line);
        start_lines.push_back(line);
    }

    // If the prefix wins already, there is nothing to search: its lines written out are the route.
    if (first.won() && !args.out_file.empty()) {
        std::ofstream out(args.out_file);
        for (const std::string& line : start_lines) out << line << "\n";
        std::printf("Der Vorlauf gewinnt, %zu Zeilen\n", start_lines.size());
        return 0;
    }
    if (args.probe) {
        probe(first, runner, lv);
        return 0;
    }
    Search search(data, wwd, quest, lv, args);
    search.run(first, start_lines, args.threads);
    search.report(path, args.out_file);
}
