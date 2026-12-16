#include "flow/autopilot.h"

#include "assets/world.h"
#include "flow/level_play.h"
#include "game/items.h"

namespace gruntz {

namespace {
void run(LevelPlay& lp, uint32_t ms) {
    const LevelInput idle;
    for (uint32_t t = 0; t < ms && lp.state() == GameState::Running; t += 100) {
        lp.close_overlay();  // ein Hilfebuch hält sonst das Spiel an
        lp.update(100, idle);
    }
}

}  // namespace

int32_t first_own_grunt(const Game& game) {
    for (const GruntInfo& g : game.grunts())
        if (g.team == 0 && g.alive) return g.id;
    return 0;
}

bool teleport_first_grunt(LevelPlay& level, TilePos tile) {
    const int32_t id = first_own_grunt(level.game());
    if (!id || !level.game().place_grunt(id, tile, true)) return false;
    level.set_camera(tile_center(tile.x) - level.play_w() / 2, tile_center(tile.y) - 240);
    return true;
}

SolveResult solve_level(LevelPlay& lp, uint32_t max_ms) {
    SolveResult r;
    const uint32_t start = lp.game().time_ms();
    auto done = [&](const std::string& why) {
        r.game_ms = lp.game().time_ms() - start;
        r.won = lp.state() == GameState::Won;
        r.detail = r.won ? std::string() : why;
        return r;
    };
    TilePos fort{-1, -1};
    for (const WwdObject& o : lp.level().main_plane().objects) {
        if (o.logic == "ExitTrigger") fort = tile_at(o.x, o.y);
        if (o.logic == "CoveredPowerup" && pickup_item(o.powerup).compare(0, 9, "WARPSTONE") == 0)
            r.has_warpstone = true;
        if (o.logic == "InGameIcon" && o.image_set.find("WARPSTONE") != std::string::npos) r.has_warpstone = true;
    }
    if (fort.x < 0) return done("kein Fort (ExitTrigger) im Level");
    run(lp, 12000);  // die Gruntz kommen an (Eintritt durch das Wurmloch, bei vielen Gruntz nacheinander)
    const int32_t id = first_own_grunt(lp.game());
    if (!id) return done("kein lebender eigener Grunt nach 12 s");
    // Der Warpstein kommt direkt in die Hand: ein Aufheben am Start kann in Gefahren liegen (Level 24: Küchenschleim).
    if (!lp.game().give_tool(id, "WARPSTONEZ1")) return done("Werkzeug Warpstein nicht vergeben");
    // Ans Fort: erst die Kacheln im 3x3-Feld, die frei sind; ein laufender Grunt lässt sich nicht versetzen, also
    // warten.
    bool placed = false;
    for (int attempt = 0; attempt < 20 && !placed; ++attempt) {
        for (int dy = 1; dy >= -1 && !placed; --dy)
            for (int dx = -1; dx <= 1 && !placed; ++dx) {
                const TilePos p{fort.x + dx, fort.y + dy};
                if (lp.game().grunt_at(p) == 0 || lp.game().grunt_at(p) == id)
                    placed = lp.game().place_grunt(id, p, true);
            }
        if (!placed) run(lp, 500);
    }
    if (!placed) return done("kein Platz am Fort");
    for (uint32_t t = 0; t < max_ms && lp.state() == GameState::Running; t += 1000) run(lp, 1000);
    return done("nach " + std::to_string(max_ms / 1000) + " s nicht gewonnen");
}

}  // namespace gruntz
