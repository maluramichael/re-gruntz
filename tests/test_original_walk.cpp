// Kurze Anfänge gegen das laufende Original (docs/original-vergleich.md, Stufe 3, Karte 3521): je Level dieselben
// zwei Klicks (eigenen Grunt wählen, Rechtsklick auf eine Kachel), verglichen werden die erreichte Kachel und die Zeit
// von der ersten Bewegung bis zur Ankunft.
// Die Aufnahmen sind Spielmaterial und liegen nur lokal: .local/orig-ref/walk/<kennung>/ mit plan.txt (die Klicks),
// track.log (Lage des Grunts aus dem Speicher des Originals, je Flip) und gueltig.txt.
// GRUNTZ_WALK_PLAN=1 lässt die Engine vor einer Aufnahme die Klicks wählen und nach .local/orig-ref/walk-plan/ legen.
#include <windows.h>

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "flow/session.h"
#include "original_levels.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

// ---- Maßstäbe (docs/original-vergleich.md, nicht lockern) ----
constexpr int kMargin = 24;           // Abstand der Klicks von den Fensterrändern
constexpr int kPlayW = 480;           // Spielfeld neben der Seitenleiste bei 640x480
constexpr int kMaxWalkMs = 8000;      // längste Laufzeit eines Ziels
constexpr int kSettleMs = 1500;       // so lange nach der Ankunft muss der Grunt dort bleiben
constexpr int kToleranceMs = 100;     // Erkennung je Bild an Anfang und Ende
constexpr int kTolerancePercent = 2;  // Rundung je Kachelschritt

bool time_matches(int engine_ms, int orig_ms) {
    return std::abs(engine_ms - orig_ms) * 100 <= kToleranceMs * 100 + kTolerancePercent * orig_ms;
}

// ---- Ablauf in der Engine ----
constexpr int kStepMs = 16;
constexpr int kParkX = 560, kParkY = 60;  // leeres Kartenloch der Seitenleiste, wie beim Startbild
constexpr int kPlanCommandMs = 9600;      // Levelzeit des Rechtsklicks, in den Aufnahmen gemessen (9,57 bis 9,62 s)

struct Plan {
    int gx = 0, gy = 0, tx = 0, ty = 0;      // Klicks in Bildpunkten: Grunt, Ziel
    int gwx = 0, gwy = 0, twx = 0, twy = 0;  // dieselben Stellen in Weltpixeln
    int engine_ms = 0;                       // Laufzeit bei der Wahl (Auskunft)
};

struct Walk {
    bool arrived = false;  // Mitte der Zielkachel erreicht
    bool stayed = false;   // und kSettleMs später noch dort
    bool hurt = false;
    bool paused = false;         // das Spiel hielt an (Hilfetext)
    int ms = 0;                  // erste Bewegung bis Ankunft
    int end_x = 0, end_y = 0;    // Lage am Ende
    bool gone = false;           // der Grunt ist weg (nur aus der Spur des Originals)
    std::vector<TilePos> tiles;  // Kacheln, deren Mitte er erreicht hat
    std::string text() const {
        std::string s;
        for (const TilePos& t : tiles) s += " " + std::to_string(t.x) + "," + std::to_string(t.y);
        return s;
    }
};

// Nur nahe der Mitte: zwischen zwei Kacheln eines schrägen Schritts liegt der Punkt kurz in einer dritten.
void add_tile(Walk& w, int x, int y) {
    if (std::abs(x % 32 - 16) > 2 || std::abs(y % 32 - 16) > 2) return;
    const TilePos t{x / 32, y / 32};
    if (w.tiles.empty() || !(w.tiles.back() == t)) w.tiles.push_back(t);
}

void step(Session& s, int px, int py, bool left, bool right) {
    SessionInput in;
    in.pointer.x = px;
    in.pointer.y = py;
    in.pointer.left = left;
    in.pointer.right = right;
    s.update(kStepMs, in);
}

// Bis kurz vor dem Rechtsklick warten; false, wenn die Levelzeit vorher stehen bleibt.
bool wait_for(Session& s, int command_ms) {
    const int until = command_ms - 6 * kStepMs;
    for (int i = 0; i < until / kStepMs + 600 && int(s.level()->game().time_ms()) < until; ++i) {
        // Die Hilfetafel der Trainingslevel hält das Spiel an, bis ein Klick sie schließt.
        const bool close = !s.level()->help_text().empty() && i % 20 == 10;
        step(s, kParkX, kParkY, close, false);
    }
    return int(s.level()->game().time_ms()) >= until;
}

bool pose_of(const LevelPlay& lp, int32_t id, GruntPose& out) {
    for (const GruntPose& p : lp.poses())
        if (p.id == id) {
            out = p;
            return true;
        }
    return false;
}

// Die zwei Klicks und der Lauf, ab einem wartenden Level.
Walk walk_from(Session& s, const Plan& plan) {
    Walk w;
    LevelPlay& lp = *s.level();
    int32_t id = 0;
    for (const GruntPose& p : lp.poses())
        if (p.x == plan.gwx && p.y == plan.gwy) id = p.id;
    GruntInfo before;
    if (!id || !lp.game().grunt(id, before)) return w;
    step(s, plan.gx, plan.gy, false, false);
    step(s, plan.gx, plan.gy, true, false);
    step(s, plan.gx, plan.gy, false, false);
    step(s, plan.tx, plan.ty, false, false);
    step(s, plan.tx, plan.ty, false, false);
    step(s, plan.tx, plan.ty, false, true);
    const int clicked = int(lp.game().time_ms());
    int started = -1, arrived = -1;
    GruntPose p;
    add_tile(w, plan.gwx, plan.gwy);
    while (pose_of(lp, id, p)) {
        const int now = int(lp.game().time_ms());
        add_tile(w, p.x, p.y);
        w.end_x = p.x;
        w.end_y = p.y;
        if (started < 0 && (p.x != plan.gwx || p.y != plan.gwy)) started = now;
        if (arrived < 0 && p.x == plan.twx && p.y == plan.twy) arrived = now;
        if (arrived >= 0 && now - arrived >= kSettleMs) break;
        if (now - clicked > kMaxWalkMs + 4000) break;
        step(s, kParkX, kParkY, false, false);
        if (int(lp.game().time_ms()) == now) {  // Spiel hält an (Hilfetext, Ende)
            w.paused = true;
            break;
        }
    }
    GruntInfo after;
    w.hurt = !lp.game().grunt(id, after) || !after.alive || after.health < before.health;
    w.arrived = arrived >= 0 && started >= 0;
    w.stayed = w.arrived && w.end_x == plan.twx && w.end_y == plan.twy;
    w.ms = w.arrived ? arrived - started : 0;
    return w;
}

Walk walk_engine(const GameData& data, const std::string& level, const Plan& plan, int command_ms) {
    Session s(data, 640, 480, nullptr);
    s.start_level(level);
    return wait_for(s, command_ms) ? walk_from(s, plan) : Walk{};
}

// Die feste Regel der Zielwahl; false, wenn das Level keine Kachel hat.
bool choose(const GameData& data, const std::string& level, Plan& plan) {
    // Jeder Versuch beginnt in demselben Zustand: Kontrollpunkt, nach einem Hilfetext ein frisches Level.
    std::unique_ptr<Session> session;
    const auto fresh = [&]() {
        session = std::make_unique<Session>(data, 640, 480, nullptr);
        session->start_level(level);
        if (!wait_for(*session, kPlanCommandMs)) return false;
        session->level()->save_checkpoint();
        return true;
    };
    if (!fresh()) return false;
    LevelPlay& lp = *session->level();
    int zx = 0, zy = 0;
    lp.tile_screen(0, 0, zx, zy);
    const int origin_x = zx - 16, origin_y = zy - 16;  // Bildpunkt der Weltstelle (0, 0)
    const auto on_screen = [](int x, int y) {
        return x >= kMargin && x <= kPlayW - 16 && y >= kMargin && y <= 480 - kMargin;
    };
    std::vector<int32_t> own;
    for (const GruntInfo& g : lp.game().grunts())
        if (g.team == lp.game().local_team() && g.alive && !g.busy) own.push_back(g.id);
    std::sort(own.begin(), own.end());
    for (const int32_t id : own) {
        GruntPose p;
        if (!pose_of(lp, id, p) || !on_screen(p.x + origin_x, p.y + origin_y)) continue;
        struct Target {
            size_t steps;
            int ty, tx;
        };
        std::vector<Target> targets;
        for (int ty = 0; ty < lp.game().tiles_y(); ++ty)
            for (int tx = 0; tx < lp.game().tiles_x(); ++tx) {
                int x = 0, y = 0;
                lp.tile_screen(tx, ty, x, y);
                if (!on_screen(x, y) || lp.game().grunt_at(TilePos{tx, ty})) continue;
                const size_t n = lp.game().find_path(id, TilePos{tx, ty}).size();
                if (n) targets.push_back(Target{n, ty, tx});
            }
        std::sort(targets.begin(), targets.end(), [](const Target& a, const Target& b) {
            if (a.steps != b.steps) return a.steps > b.steps;
            return a.ty != b.ty ? a.ty < b.ty : a.tx < b.tx;
        });
        for (const Target& t : targets) {
            LevelPlay& now = *session->level();
            plan.gx = p.x + origin_x;
            plan.gy = p.y + origin_y;
            plan.gwx = p.x;
            plan.gwy = p.y;
            now.tile_screen(t.tx, t.ty, plan.tx, plan.ty);
            plan.twx = plan.tx - origin_x;
            plan.twy = plan.ty - origin_y;
            if (!now.restore_checkpoint()) return false;
            const Walk w = walk_from(*session, plan);
            const bool dirty = w.paused;
            if (w.stayed && !w.hurt && w.ms <= kMaxWalkMs) {
                plan.engine_ms = w.ms;
                return true;
            }
            if (dirty && !fresh()) return false;
        }
        return false;  // der erste Grunt im Bild entscheidet
    }
    return false;
}

std::string plan_text(const Plan& p) {
    char buf[200];
    std::snprintf(buf, sizeof(buf), "%d %d %d %d %d %d %d %d %d\n", p.gx, p.gy, p.tx, p.ty, p.gwx, p.gwy, p.twx, p.twy,
                  p.engine_ms);
    return buf;
}

bool read_plan(std::istream& in, Plan& p) {
    in >> p.gx >> p.gy >> p.tx >> p.ty >> p.gwx >> p.gwy >> p.twx >> p.twy >> p.engine_ms;
    return bool(in);
}

// ---- Spur des Originals ----
struct Track {
    bool usable = false;  // beide Marken, Suche, keine Lücke über 100 ms während des Laufs
    int command_ms = 0;   // Levelzeit des Rechtsklicks (Marke 1 minus Marke 0, Klick auf den Ladebildschirm)
    Walk walk;
};

// Zeilen: "mark t flip nr", "probe t flip x y n", "p t flip fundstelle x y", "gap t flip ms". Der Grunt ist die
// Fundstelle, die sich nach dem Befehl in kleinen Schritten bewegt (höchstens 12 Pixel je Bild); unter mehreren die
// mit den meisten Schritten. Stirbt der Grunt, setzt das Original x auf 0x80000000: dort endet die Spur.
Track read_track(std::istream& in, const Plan& plan) {
    struct Sample {
        long long t;
        int x, y;
    };
    std::map<int, std::vector<Sample>> spots;
    std::vector<long long> gaps;
    long long load = -1, command = -1;
    bool probed = false;
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream words(line);
        std::string what;
        long long t = 0, flip = 0;
        words >> what >> t >> flip;
        if (what == "mark") {
            int nr = 0;
            words >> nr;
            (nr == 0 ? load : command) = t;
        } else if (what == "probe") {
            probed = true;
        } else if (what == "gap") {
            gaps.push_back(t);
        } else if (what == "p") {
            int spot = 0;
            Sample s{t, 0, 0};
            words >> spot >> s.x >> s.y;
            spots[spot].push_back(s);
        }
    }
    Track out;
    if (load < 0 || command < 0 || !probed) return out;
    out.command_ms = int(command - load);
    std::vector<Sample>* best = nullptr;
    bool best_gone = false;
    for (auto& kv : spots) {
        const auto end =
            std::find_if(kv.second.begin(), kv.second.end(), [](const Sample& s) { return s.x == INT_MIN; });
        const bool gone = end != kv.second.end();
        kv.second.erase(end, kv.second.end());
        int x = plan.gwx, y = plan.gwy;
        bool smooth = true;
        for (const Sample& s : kv.second) {
            smooth = smooth && s.t >= command && std::abs(s.x - x) <= 12 && std::abs(s.y - y) <= 12;
            x = s.x;
            y = s.y;
        }
        if (smooth && !kv.second.empty() && (!best || kv.second.size() > best->size())) {
            best = &kv.second;
            best_gone = gone;
        }
    }
    Walk& w = out.walk;
    w.gone = best_gone;
    w.end_x = plan.gwx;
    w.end_y = plan.gwy;
    add_tile(w, plan.gwx, plan.gwy);
    long long started = -1, arrived = -1;
    if (best)
        for (const Sample& s : *best) {
            add_tile(w, s.x, s.y);
            w.end_x = s.x;
            w.end_y = s.y;
            if (started < 0) started = s.t;
            if (arrived < 0 && s.x == plan.twx && s.y == plan.twy) arrived = s.t;
        }
    w.arrived = arrived >= 0;
    w.stayed = w.arrived && !w.gone && w.end_x == plan.twx && w.end_y == plan.twy;
    w.ms = w.arrived ? int(arrived - started) : 0;
    out.usable = true;
    for (const long long g : gaps)
        if (g >= command && (arrived < 0 || g <= arrived)) out.usable = false;
    return out;
}

}  // namespace

GRUNTZ_TEST(original_walk_rules) {
    // Die Maßstäbe aus docs/original-vergleich.md: Toleranz und Auswertung der Spur an gebauten Zeilen.
    check(time_matches(4800 + 196, 4800) && time_matches(4800 - 196, 4800), "100 ms + 2 % zählt");
    check(!time_matches(4800 + 197, 4800) && !time_matches(4800 - 197, 4800), "mehr zählt nicht");
    Plan p;
    p.gwx = 48;
    p.gwy = 48;
    p.twx = 80;
    p.twy = 48;
    // Fundstelle 0 springt (Zielvariable), 1 läuft, 2 bleibt.
    std::string log = "mark 1000 10 0\nprobe 8000 900 48 48 3\nmark 9000 1000 1\np 9010 1001 0 80 48\n";
    for (int i = 1; i <= 32; ++i)
        log += "p " + std::to_string(9000 + i * 19) + " 1 1 " + std::to_string(48 + i) + " 48\n";
    std::istringstream in(log);
    const Track t = read_track(in, p);
    check(t.usable && t.command_ms == 8000 && t.walk.stayed && t.walk.ms == 31 * 19, "Spur: Ankunft und Zeit");
    std::istringstream stall(log + "gap 9300 5 150\n");
    check(!read_track(stall, p).usable, "Bild über 100 ms während des Laufs: Aufnahme unbrauchbar");
    std::istringstream still("mark 1000 10 0\nprobe 8000 900 48 48 3\nmark 9000 1000 1\n");
    const Track none = read_track(still, p);
    check(none.usable && !none.walk.arrived && none.walk.end_x == 48, "keine Bewegung ist ein Ergebnis");
    std::istringstream died(log + "p 9700 9 1 -2147483648 48\n");
    const Track dead = read_track(died, p);
    check(dead.walk.gone && dead.walk.arrived && !dead.walk.stayed, "angekommen und gestorben: nicht geblieben");
}

GRUNTZ_TEST_ORIGINAL(original_walk) {
    const std::string ref = game_dir + "/../orig-ref";
    const GameData data(game_dir);
    if (std::getenv("GRUNTZ_WALK_PLAN")) {
        CreateDirectoryA((ref + "/walk-plan").c_str(), nullptr);
        for (int i = 0; i < test::kOriginalLevels; ++i) {
            const std::string key = test::original_key(i);
            const std::string file = ref + "/walk-plan/" + key + ".txt";
            if (GetFileAttributesA(file.c_str()) != INVALID_FILE_ATTRIBUTES) continue;  // einmal gewählt, bleibt
            std::fflush(stdout);
            Plan p;
            if (!choose(data, test::original_level_path(i), p)) {
                std::printf("     %s: keine Kachel nach der Regel\n", key.c_str());
                continue;
            }
            std::ofstream(file) << plan_text(p);
            std::printf("     %s: Grunt %d,%d nach %d,%d (%d ms)\n", key.c_str(), p.gwx / 32, p.gwy / 32, p.twx / 32,
                        p.twy / 32, p.engine_ms);
        }
    }
    int equal = 0, recorded = 0, tile_equal = 0;
    for (int i = 0; i < test::kOriginalLevels; ++i) {
        const std::string key = test::original_key(i);
        std::string dir = ref;
        dir.append("/walk/").append(key).append("/");
        if (GetFileAttributesA((dir + "gueltig.txt").c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        std::ifstream plan_file(dir + "plan.txt");
        Plan p;
        std::ifstream log(dir + "track.log");
        const bool have = read_plan(plan_file, p) && log;
        check(have, key + ": Plan und Spur lesbar");
        if (!have) continue;
        const Track orig = read_track(log, p);
        if (!orig.usable) {
            std::printf("     %s: Aufnahme unbrauchbar\n", key.c_str());
            continue;
        }
        ++recorded;
        const Walk mine = walk_engine(data, test::original_level_path(i), p, orig.command_ms);
        const bool tiles = orig.walk.stayed && mine.stayed;
        const bool ok = tiles && time_matches(mine.ms, orig.walk.ms);
        tile_equal += tiles;
        equal += ok;
        std::printf("     %s: nach %d,%d: Original %s %d ms, Engine %s %d ms, %s\n", key.c_str(), p.twx / 32,
                    p.twy / 32,
                    orig.walk.gone     ? "TOT"
                    : orig.walk.stayed ? "da"
                                       : "NICHT da",
                    orig.walk.ms, mine.stayed ? "da" : "NICHT da", mine.ms, ok ? "gleich" : "ABWEICHEND");
        if (orig.walk.tiles != mine.tiles)
            std::printf("     %s: Weg Original%s\n     %s: Weg Engine  %s\n", key.c_str(), orig.walk.text().c_str(),
                        key.c_str(), mine.text().c_str());
    }
    std::printf("     aufgenommen %d, Kachel erreicht %d, Kachel und Zeit gleich %d von %d\n", recorded, tile_equal,
                equal, test::kOriginalLevels);
    if (recorded > 0) gruntz::test::progress("walk_like_original", equal, test::kOriginalLevels);
}
