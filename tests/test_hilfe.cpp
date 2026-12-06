// Abweichungen von der Spielhilfe (Karte 3455): je Punkt ein Fall. Die Hilfe ist hier die Wahrheit; wo sie schweigt,
// steht "vermutet" in engine/game.
#include <algorithm>
#include <cstdlib>
#include <string>

#include "check.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

int32_t toy_number(const std::string& toy) {
    for (int32_t i = 1; i < 60; ++i)
        if (toy_from_index(i) == toy) return i;
    return 0;
}

GruntPose pose(Mini& m, int32_t id) {
    for (const GruntPose& p : m.game.poses())
        if (p.id == id) return p;
    return GruntPose();
}

std::string died_of(Mini& m, int32_t id) {
    const GruntPose p = pose(m, id);
    return p.action == GruntAction::Death ? p.death_kind : std::string();
}

// Gegner auf (x, y) mit KI-Nummer (data.ts AI) und Alarmweite.
void enemy(Mini& m, int x, int y, int ai = 0, int alert = 0, const std::string& tool = "") {
    m.grunt(x, y, tool, 1);
    m.objects().back().points = ai;
    m.objects().back().direction = alert;
}

// Eigener Grunt (2,4) hebt das Powerup auf (3,4) auf.
int32_t with_powerup(Mini& m) {
    const int32_t me = m.ready(2, 4);
    m.walk(me, 3, 4);
    return me;
}

}  // namespace

// Toyz: wer spielt, spielt bis das Spielzeug bricht oder ihn ein anderer Grunt trifft.
GRUNTZ_TEST_DATA(hilfe_toy_ends_on_hit) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    enemy(m, 6, 4);
    m.start();
    const int32_t me = m.ready(2, 4), foe = m.game.grunt_at(TilePos{6, 4});
    m.game.give_toy(me, "BEACHBALL");
    m.game.select(me);
    m.game.command_toy(tile_center(6), tile_center(4));
    m.run_until(10000, [&] { return pose(m, foe).action == GruntAction::Play; });
    m.order(me, 6, 4, true);
    const long long hit = m.run_until(5000, [&] { return m.info(foe).health < 20; });
    check(hit >= 0 && pose(m, foe).action != GruntAction::Play, "Schlag beendet das Spielen (" + num(hit) + ")");
}

// Powerupz Invulnerability: kein Angriff schadet, auch der Schweißbrenner nicht.
GRUNTZ_TEST_DATA(hilfe_invulnerable_welder) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    m.icon(3, 4, "GAME_INGAMEICONZ_POWERUPZ_INVULNERABILITY");
    enemy(m, 12, 4, 0, 0, "WELDER");
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{12, 4});
    const int32_t me = with_powerup(m);
    m.game.place_grunt(me, TilePos{9, 4});
    m.order(foe, 9, 4, true);  // Gegner ohne KI: der Test lässt ihn zurückschlagen
    m.order(me, 12, 4, true);
    m.run(8000);
    check(m.info(me).alive && m.info(me).health == 20, "Schweißer verbrennt den Unverwundbaren nicht");
    check(m.info(foe).health < 20, "der Kampf fand statt (" + num(m.info(foe).health) + ")");
}

// Powerupz Reactive Armor: auch bei Geschossen trägt der Werfer 75 %.
GRUNTZ_TEST_DATA(hilfe_reactive_armor_projectile) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    m.icon(3, 4, "GAME_INGAMEICONZ_POWERUPZ_REACTIVEARMOR");
    enemy(m, 12, 4, 1, 5, "ROCK");  // Jäger mit Stein (8 Schaden), sieht 5 + 2 + 2 = 9 weit: erst nach dem Aufheben
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{12, 4});
    const int32_t me = with_powerup(m);
    const long long hit = m.run_until(15000, [&] { return m.info(me).health < 20; });
    check(hit >= 0 && m.info(me).health == 18 && m.info(foe).health == 14,
          "Stein 8: Träger 2, Werfer 6 (" + num(m.info(me).health) + ", " + num(m.info(foe).health) + ")");
}

// Powerupz Conversion: der Bekehrte gehört dem Spieler und handelt nicht mehr als Gegnertyp.
GRUNTZ_TEST_DATA(hilfe_conversion_drops_ai) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    m.icon(3, 4, "GAME_INGAMEICONZ_POWERUPZ_CONVERSION");
    enemy(m, 6, 4, 1, 3);  // DumbChaser
    enemy(m, 8, 4);        // alter Teamkamerad ohne KI, in seiner Reichweite
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{6, 4}), mate = m.game.grunt_at(TilePos{8, 4});
    const int32_t me = with_powerup(m);
    m.order(me, 6, 4, true);
    m.run_until(5000, [&] { return m.info(foe).team == 0; });
    check(m.info(foe).team == 0 && m.info(foe).ai.empty(), "eigenes Team, keine KI (" + m.info(foe).ai + ")");
    m.run(3000);
    check(m.info(mate).health == 20 && m.info(mate).team == 1 && m.idle(foe), "greift den alten Kameraden nicht von selbst an");
    check(m.info(foe).health == 20, "der Bekehrer schlägt den neuen Kameraden nicht weiter");
}
