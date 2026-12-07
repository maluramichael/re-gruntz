// Restliche Abweichungen von der Spielhilfe (Karte 3456): je Punkt ein Fall.
#include <algorithm>
#include <string>
#include <vector>

#include "anim/grunt_anim.h"
#include "check.h"
#include "mini_level.h"
#include "scene/grunt_view.h"
#include "scene/sprite_cache.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

GruntPose pose(Mini& m, int32_t id) {
    for (const GruntPose& p : m.game.poses())
        if (p.id == id) return p;
    return GruntPose();
}

// Zeichnet der Renderer an dieser Höhe über dem Grunt etwas?
bool drawn_at(Mini& m, const GruntPose& p, int dy) {
    SpriteCache sprites(m.data);
    GruntRenderer renderer(sprites);
    std::vector<DrawItem> out;
    int seq = 0;
    renderer.collect(p, 0, out, seq);
    return std::any_of(out.begin(), out.end(), [&](const DrawItem& d) { return d.y == p.y + dy; });
}

}  // namespace

// Interface "Toy Bar": beim Spielen ein Balken, der mit der Restzeit leerer wird.
GRUNTZ_TEST_DATA(hilfe_toy_bar) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    m.grunt(6, 4, "", 1);
    m.start();
    const int32_t me = m.ready(2, 4), foe = m.game.grunt_at(TilePos{6, 4});
    check(pose(m, foe).toy_time < 0 && !drawn_at(m, pose(m, foe), kGruntToyTimeOffsetY), "ohne Spielzeug kein Balken");
    m.game.give_toy(me, "BEACHBALL");
    m.game.select(me);
    m.game.command_toy(tile_center(6), tile_center(4));
    m.run_until(10000, [&] { return pose(m, foe).action == GruntAction::Play; });
    const int full = pose(m, foe).toy_time;
    check(full == 20 && drawn_at(m, pose(m, foe), kGruntToyTimeOffsetY), "voll gezeichnet (" + num(full) + ")");
    m.run(5000);
    const int later = pose(m, foe).toy_time;
    check(later >= 0 && later < full, "läuft ab (" + num(later) + ")");
    m.run_until(60000, [&] { return pose(m, foe).action != GruntAction::Play; });
    check(pose(m, foe).toy_time < 0, "nach dem Spielen kein Balken");
}

// Interface "Wingz Bar": nur während des Fliegens.
GRUNTZ_TEST_DATA(hilfe_wingz_bar) {
    Mini m(game_dir, 16, 10);
    for (int x = 4; x < 9; ++x)
        for (int y = 0; y < 10; ++y) m.set(x, y, "WATER");
    m.grunt(2, 4, "WINGZ");
    m.start();
    const int32_t me = m.ready(2, 4);
    check(pose(m, me).flight < 0 && !drawn_at(m, pose(m, me), kGruntFlightOffsetY), "am Boden kein Balken");
    m.order(me, 10, 4);
    const long long up = m.run_until(10000, [&] { return pose(m, me).flight >= 0; });
    check(up >= 0 && drawn_at(m, pose(m, me), kGruntFlightOffsetY), "über Wasser gezeichnet (" + num(up) + ")");
    m.run_until(20000, [&] { return m.idle(me); });
    check(m.info(me).alive && pose(m, me).flight < 0, "gelandet, kein Balken");
}
