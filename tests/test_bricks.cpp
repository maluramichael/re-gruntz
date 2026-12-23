// Ziegel, Spion, Zauberstab (progress/features.txt, Bereiche Tools und Objects). Werte nach Dizgruntled
// ToolController (BRICK_DELAY 2400, SPY_DELAY 1920, WAND_DELAY 1120, finishSpy 5 x 5, finishWand -5 Lebenspunkte)
// und BrickzController (break: schwarz sprengt, Gold widersteht dem Handschuh, Rot kostet ihn; addBrick).
#include <string>
#include <vector>

#include "check.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {
std::string pose_death(Mini& m, int32_t id) {
    for (const GruntPose& p : m.game.poses())
        if (p.id == id && p.action == GruntAction::Death) return p.death_kind;
    return "";
}
}  // namespace

// Tools | Brick: legt in 2400 ms einen Ziegel auf Ziegelboden (METAL_TILE -> BRICKZ_N -> BRICKZ_NN),
// danach 15000 ms Erholung.
GRUNTZ_TEST_DATA(tool_brick) {
    Mini m(game_dir, 16, 8);
    m.grunt(2, 4, "BRICK");
    m.set(3, 4, "METAL_TILE");
    m.start();
    const int32_t g = m.ready(2, 4);
    m.order(g, 3, 4, kUse);
    const long long t = m.run_until(5000, [&] { return m.type(3, 4) == "BRICKZ_N"; });
    check(t >= 2390 && t <= 2420, "erster Ziegel nach 2400 ms (" + num(t) + ")");
    m.run(1000);
    m.order(g, 3, 4, kUse);
    m.run(3000);
    check(m.type(3, 4) == "BRICKZ_N", "ohne Ausdauer kein zweiter Ziegel");
    m.run_until(15000, [&] { return m.info(g).stamina == 20; });
    m.walk(g, 3, 4, 10000, kUse);
    check(m.type(3, 4) == "BRICKZ_NN", "mit voller Ausdauer der zweite (" + m.type(3, 4) + ")");
}

// Objects | Brickz: break and lay, colours: Ziegel brechen von oben, Rot kostet den Handschuh, Gold widersteht,
// Schwarz sprengt die Nachbarn (auch den Brecher).
GRUNTZ_TEST_DATA(objects_brickz) {
    Mini m(game_dir, 12, 10);
    const int rows[] = {1, 3, 5, 8};
    const char* bricks[] = {"BRICKZ_NN", "BRICKZ_R", "BRICKZ_Y", "BRICKZ_K"};
    for (int i = 0; i < 4; ++i) {
        m.grunt(2, rows[i], "GAUNTLETZ");
        m.set(3, rows[i], bricks[i]);
        m.add("Brickz", 3, rows[i]);
    }
    m.grunt(4, 8, "", 1);
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{4, 8});
    std::vector<int32_t> g;
    for (int r : rows) g.push_back(m.game.grunt_at(TilePos{2, r}));
    for (int r : rows) m.ready(2, r);

    m.walk(g[0], 3, 1, 10000, kUse);
    check(m.type(3, 1) == "BRICKZ_N", "NN -> N (" + m.type(3, 1) + ")");
    m.run_until(5000, [&] { return m.info(g[0]).stamina == 20; });
    m.walk(g[0], 3, 1, 10000, kUse);
    check(m.type(3, 1) == "METAL_TILE", "N -> Ziegelboden (" + m.type(3, 1) + ")");

    m.walk(g[1], 3, 3, 10000, kUse);
    check(m.type(3, 3) == "METAL_TILE" && m.info(g[1]).tool.empty(), "roter Ziegel bricht und kostet den Handschuh");

    m.walk(g[2], 3, 5, 10000, kUse);
    check(m.type(3, 5) == "BRICKZ_Y" && m.info(g[2]).tool == "GAUNTLETZ", "Gold hält dem Handschuh stand");

    m.order(g[3], 3, 8, kUse);
    std::string me_kind, foe_kind;
    m.run_until(3000, [&] {
        if (me_kind.empty()) me_kind = pose_death(m, g[3]);
        if (foe_kind.empty()) foe_kind = pose_death(m, foe);
        return !me_kind.empty() && !foe_kind.empty();
    });
    check(m.type(3, 8) == "METAL_TILE", "schwarzer Ziegel zerbrochen");
    check(me_kind == "EXPLODE" && foe_kind == "EXPLODE",
          "Brecher und Nachbar explodieren (" + me_kind + ", " + foe_kind + ")");
}

// Tools | Spy: nach 1920 ms leuchten versteckte Gegenstände in 5 x 5 Kacheln auf (GAME/ANIZ/HIDDENITEM).
GRUNTZ_TEST_DATA(tool_spy) {
    Mini m(game_dir, 16, 8);
    m.grunt(5, 4, "SPY");
    m.set(6, 5, "ROCK");
    m.add("CoveredPowerup", 6, 5).powerup = pickup_index("COIN");
    m.set(9, 4, "ROCK");
    m.add("CoveredPowerup", 9, 4).powerup = pickup_index("COIN");
    m.start();
    const int32_t g = m.ready(5, 4);
    m.game.take_events();
    m.order(g, 6, 4, kUse);
    bool nearby = false, distant = false;
    const long long t = m.run_until(4000, [&] {
        for (const GameEvent& e : m.game.take_events())
            if (e.animation == "GAME/ANIZ/HIDDENITEM") {
                nearby |= e.x == tile_center(6) && e.y == tile_center(5);
                distant |= e.x == tile_center(9);
            }
        return nearby;
    });
    check(t >= 1910 && t <= 1930, "nach 1920 ms (" + num(t) + ")");
    check(nearby && !distant, "Gegenstand unter dem Fels daneben leuchtet, 4 Kacheln weg nicht");
    check(m.info(g).stamina < 20, "danach Erholung (5000 ms)");
}

// Tools | Wand: Zauber aus dem Symbol (faceDir, 1 = Frost) nach 1120 ms auf alle in 8 Kacheln, kostet 5 Lebenspunkte.
GRUNTZ_TEST_DATA(tool_wand) {
    Mini m(game_dir, 16, 8);
    m.grunt(2, 4);
    m.icon(3, 4, "GAME_INGAMEICONZ_TOOLZ_WAND");
    m.objects().back().face_dir = 1;
    m.grunt(6, 4, "", 1);
    m.grunt(12, 4, "", 1);
    m.start();
    const int32_t nearby = m.game.grunt_at(TilePos{6, 4});
    const int32_t distant = m.game.grunt_at(TilePos{12, 4});
    const int32_t g = m.ready(2, 4);
    m.walk(g, 3, 4);
    check(m.info(g).tool == "WAND", "Zauberstab aufgehoben");
    m.order(g, 4, 4, kUse);
    const long long t = m.run_until(3000, [&] { return pose_death(m, nearby) == "FREEZE"; });
    check(t >= 1110 && t <= 1130, "Frost nach 1120 ms (" + num(t) + ")");
    check(pose_death(m, distant).empty(), "9 Kacheln weg: nicht eingefroren");
    check(m.info(g).health == 15, "kostet 5 Lebenspunkte (" + num(m.info(g).health) + ")");
}
