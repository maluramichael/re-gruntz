// Spielzeuge (progress/features.txt, Bereich Toys): je Spielzeug ein Fall. Werte aus Dizgruntled GruntInfo.ts
// ToyInfos und ToyController (Dauer, TOY-BREAK, Fahrt alle rate ms über tiles Kacheln, Schriftrolle zaubert).
#include <set>
#include <string>

#include "check.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

GruntPose pose_of(Game& g, int32_t id) {
    for (const GruntPose& p : g.poses())
        if (p.id == id) return p;
    return GruntPose();
}

// Spieler (2,4) mit Spielzeug gibt es dem Gegner (6,4). Prüft Spielen, Dauer, TOY-BREAK, Leerlauf und bei fahrendem
// Spielzeug die Fahrt. Liefert die Zahl der verschiedenen Kacheln, die der Gegner beim Spielen besucht hat.
int toy_case(const std::string& game_dir, const std::string& toy) {
    const ToyInfo* info = toy_info(toy);
    check(info != nullptr, toy + ": Werte bekannt");
    if (!info) return 0;
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    m.grunt(6, 4, "", 1);  // Gegner ohne KI
    m.start();
    const int32_t me = m.ready(2, 4);
    const int32_t enemy = m.game.grunt_at(TilePos{6, 4});
    m.game.give_toy(me, toy);
    m.game.select(me);
    check(m.game.command_toy(tile_center(6), tile_center(4)), toy + ": Befehl angenommen");
    const long long given = m.run_until(10000, [&] { return pose_of(m.game, enemy).action == GruntAction::Play; });
    const GruntPose start = pose_of(m.game, enemy);
    check(given >= 0 && start.tool == toy, toy + ": Gegner spielt damit (" + start.tool + ")");
    check(m.info(me).toy.empty(), toy + ": Geber hat es nicht mehr");
    std::set<long long> tiles;
    const long long broke = m.run_until(uint32_t(info->duration + 1000), [&] {
        const GruntInfo i = m.info(enemy);
        tiles.insert(i.tile.x * 100 + i.tile.y);
        const GruntPose p = pose_of(m.game, enemy);
        return p.action == GruntAction::Play && p.variant == 2;
    });
    check(broke >= info->duration - 20 && broke <= info->duration + 20,
          toy + ": spielt " + num(info->duration) + " ms (" + num(broke) + ")");
    const long long idle = m.run_until(uint32_t(info->break_duration + 1000), [&] { return m.idle(enemy); });
    check(idle >= info->break_duration - 20 && idle <= info->break_duration + 20,
          toy + ": TOY-BREAK " + num(info->break_duration) + " ms (" + num(idle) + ")");
    return int(tiles.size());
}

}  // namespace

// Toys | Baby walker (fährt alle 1200 ms eine Kachel, 5000 ms)
GRUNTZ_TEST_DATA(toy_babywalker) {
    const int tiles = toy_case(game_dir, "BABYWALKER");
    check(tiles >= 3, "Lauflernhilfe fährt herum (" + num(tiles) + " Kacheln)");
}

// Toys | Beach ball (25000 ms an Ort und Stelle); dazu: Spielzeugkiste auf eine freie Kachel legen und aufheben
GRUNTZ_TEST_DATA(toy_beachball) {
    const int tiles = toy_case(game_dir, "BEACHBALL");
    check(tiles == 1, "Wasserball: bleibt stehen");
    Mini m(game_dir);
    m.grunt(2, 2);
    m.grunt(2, 6);
    m.start();
    const int32_t a = m.ready(2, 2), b = m.ready(2, 6);
    m.game.give_toy(a, "BEACHBALL");
    m.game.select(a);
    m.game.command_toy(tile_center(6), tile_center(2));
    m.run_until(10000, [&] { return m.idle(a) && m.info(a).toy.empty(); });
    bool box = false;
    for (const Game::Item& it : m.game.items()) box |= it.item == "TOYBOX" && it.tile == (TilePos{6, 2});
    check(box && m.info(a).toy.empty(), "freie Kachel: Spielzeugkiste liegt auf (6,2)");
    m.walk(b, 6, 2, 20000);
    check(m.info(b).toy == "BEACHBALL", "Kiste aufgehoben: Wasserball im Gepäck");
}

// Toys | Big wheel (alle 600 ms, 3 Kacheln je Richtung, 15000 ms)
GRUNTZ_TEST_DATA(toy_bigwheel) {
    const int tiles = toy_case(game_dir, "BIGWHEEL");
    check(tiles >= 5, "Dreirad fährt herum (" + num(tiles) + " Kacheln)");
}

// Toys | Go-kart (alle 600 ms, 4 Kacheln je Richtung, 20000 ms)
GRUNTZ_TEST_DATA(toy_gokart) {
    const int tiles = toy_case(game_dir, "GOKART");
    check(tiles >= 5, "Gokart fährt herum (" + num(tiles) + " Kacheln)");
}

// Toys | Jack in the box (20000 ms)
GRUNTZ_TEST_DATA(toy_jackinthebox) {
    check(toy_case(game_dir, "JACKINTHEBOX") == 1, "Springteufel: bleibt stehen");
}

// Toys | Jump rope (15000 ms)
GRUNTZ_TEST_DATA(toy_jumprope) {
    check(toy_case(game_dir, "JUMPROPE") == 1, "Springseil: bleibt stehen");
}

// Toys | Pogo stick (alle 600 ms, 2 Kacheln je Richtung, 10000 ms)
GRUNTZ_TEST_DATA(toy_pogostick) {
    const int tiles = toy_case(game_dir, "POGOSTICK");
    check(tiles >= 4, "Springstock hüpft herum (" + num(tiles) + " Kacheln)");
}

// Toys | Squeak toy (10000 ms)
GRUNTZ_TEST_DATA(toy_squeaktoy) {
    check(toy_case(game_dir, "SQUEAKTOY") == 1, "Quietschente: bleibt stehen");
}

// Toys | Yo-yo (5000 ms)
GRUNTZ_TEST_DATA(toy_yoyo) {
    check(toy_case(game_dir, "YOYO") == 1, "Jo-Jo: bleibt stehen");
}

// Toys | Scroll (ToyController.castSpell: nach 4200 ms Zauber im Umkreis von 4 Kacheln; 1 Frost 10000 + 2000 ms,
// 2 Heilung auf 20; selbst gelesen verschwindet die Rolle). Weitergeben geht nicht (hilfe_scroll_stays).
GRUNTZ_TEST_DATA(toy_scroll) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    m.grunt(5, 4, "", 1);
    m.grunt(12, 4, "", 1);  // zu weit weg
    m.start();
    const int32_t me = m.ready(2, 4);
    const int32_t nearby = m.game.grunt_at(TilePos{5, 4}), distant = m.game.grunt_at(TilePos{12, 4});
    m.game.give_toy(me, "SCROLL", 1);
    m.game.select(me);
    m.game.command_toy(tile_center(2), tile_center(4));  // auf sich selbst: liest selbst
    const long long cast = m.run_until(6000, [&] { return pose_of(m.game, nearby).death_kind == "FREEZE"; });
    check(cast >= 4180 && cast <= 4220, "Frostzauber nach 4200 ms (" + num(cast) + ")");
    check(pose_of(m.game, distant).action != GruntAction::Death, "Grunt außerhalb von 4 Kacheln bleibt frei");
    const long long thaw = m.run_until(11000, [&] { return pose_of(m.game, nearby).death_kind == "UNFREEZE"; });
    const long long free = m.run_until(3000, [&] { return m.idle(nearby); });
    check(thaw >= 9980 && thaw <= 10020 && free >= 1980 && free <= 2020,
          "starr 10000 ms, Auftauen 2000 ms (" + num(thaw) + ", " + num(free) + ")");
    check(m.info(me).toy.empty() && m.idle(me), "Schriftrolle nach dem Lesen weg");
}

// Toys | Scroll: Zauber 3 (Auferstehen) und 6 (Rollkugeln), Karte 3452.
GRUNTZ_TEST_DATA(toy_scroll_resurrect_and_balls) {
    {
        Mini m(game_dir, 16, 10);
        m.grunt(2, 4);
        m.add("GruntPuddle", 4, 4);
        m.start();
        const int32_t me = m.ready(2, 4);
        m.game.give_toy(me, "SCROLL", 3);
        m.game.select(me);
        m.game.command_toy(tile_center(2), tile_center(4));
        const long long up = m.run_until(6000, [&] { return m.game.grunt_at(TilePos{4, 4}) != 0; });
        check(up > 0 && m.info(m.game.grunt_at(TilePos{4, 4})).team == 0 && m.game.puddles().empty(),
              "Auferstehung: aus der Pfütze wird ein eigener Grunt");
    }
    Mini m(game_dir, 16, 10);
    m.grunt(5, 4);
    m.grunt(8, 4, "", 1);
    m.start();
    const int32_t me = m.ready(5, 4);
    const int32_t foe = m.game.grunt_at(TilePos{8, 4});
    m.game.give_toy(me, "SCROLL", 6);
    m.game.select(me);
    m.game.command_toy(tile_center(5), tile_center(4));
    const long long hit = m.run_until(8000, [&] { return pose_of(m.game, foe).action == GruntAction::Death; });
    check(hit > 0 && m.game.grunt_at(TilePos{5, 4}) == me, "Rollkugeln treffen den Gegner, der Zaubernde bleibt");
}
