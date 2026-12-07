// Schrittzeit und Lage beim Laufen wie in Gruntz.exe (Karte 3537): FUN_0045f1e0 zeigt die Lage als abgeschnittenes
// (Lage +- 0,5 Pixel), +0,5 auf Achsen nach rechts/unten, -0,5 nach links/oben. Der Schritt endet, sobald diese Lage
// auf der Kachelmitte steht; der Überhang verfällt. Im 10-ms-Takt dauert ein Kachelschritt von TimePerTile 600
// damit 600 ms mit einer Achse nach rechts oder unten und 580 ms nur nach links oder oben.
#include <string>

#include "check.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

GruntPose walker(Game& g, int32_t id) {
    for (const GruntPose& p : g.poses())
        if (p.id == id) return p;
    return GruntPose();
}

// Zeit vom Befehl bis zum Stillstand für den Weg von (fx, fy) nach (tx, ty).
long long walk_ms(const std::string& dir, const std::string& tool, int fx, int fy, int tx, int ty) {
    Mini m(dir, 14, 14);
    m.grunt(fx, fy, tool);
    m.start();
    const int32_t id = m.ready(fx, fy);
    if (!m.order(id, tx, ty)) return -1;
    return m.run_until(20000, [&] { return m.info(id).tile == TilePos{tx, ty} && m.idle(id); });
}

}  // namespace

GRUNTZ_TEST_DATA(walk_time_per_direction) {
    struct Case {
        const char* name;
        int dx, dy, ms;
    };
    for (const Case& c : {Case{"Ost", 1, 0, 600}, Case{"Süd", 0, 1, 600}, Case{"Südost", 1, 1, 600},
                          Case{"Nordost", 1, -1, 600}, Case{"Südwest", -1, 1, 600}, Case{"West", -1, 0, 580},
                          Case{"Nord", 0, -1, 580}, Case{"Nordwest", -1, -1, 580}}) {
        const long long took = walk_ms(game_dir, "", 7, 7, 7 + 5 * c.dx, 7 + 5 * c.dy);
        check(took == 5 * c.ms, std::string(c.name) + ": 5 Kacheln in " + num(5 * c.ms) + " ms (" + num(took) + ")");
    }
}

// Dieselbe Rechnung für jedes TimePerTile: Spion 500, Sprungfeder 800.
GRUNTZ_TEST_DATA(walk_time_per_tool) {
    for (const auto& c : {std::pair<const char*, std::pair<int, int>>{"SPY", {500, 480}}, {"SPRING", {790, 770}}}) {
        const long long east = walk_ms(game_dir, c.first, 4, 7, 8, 7);
        const long long west = walk_ms(game_dir, c.first, 8, 7, 4, 7);
        check(east == 4 * c.second.first, std::string(c.first) + " nach Osten (" + num(east) + ")");
        check(west == 4 * c.second.second, std::string(c.first) + " nach Westen (" + num(west) + ")");
    }
}

// Die Lage in Pixeln: nach rechts floor(s + 0,5), nach links ceil(s + 0,5) mit s = 32 * t / 600.
GRUNTZ_TEST_DATA(walk_pixels) {
    for (const int dir : {1, -1}) {
        Mini m(game_dir, 14, 10);
        m.grunt(7, 4);
        m.start();
        const int32_t id = m.ready(7, 4);
        const int32_t x0 = tile_center(7);
        check(m.order(id, 7 + 2 * dir, 4), "Laufbefehl");
        check(walker(m.game, id).x == x0, "vor dem ersten Schritt auf der Mitte");
        m.run(10);  // s = 0,533
        const int after10 = (walker(m.game, id).x - x0) * dir;
        check(after10 == (dir > 0 ? 1 : 2), "nach 10 ms (" + num(after10) + ")");
        m.run(270);  // 280 ms, s = 14,93
        const int after280 = (walker(m.game, id).x - x0) * dir;
        check(after280 == (dir > 0 ? 15 : 16), "nach 280 ms (" + num(after280) + ")");
    }
}
