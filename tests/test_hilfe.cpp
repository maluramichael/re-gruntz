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
    enemy(m, 12, 4, 1, 2, "WELDER");  // Jäger mit Schweißer, sieht 2 + 2 + 2 = 6 weit: erst nach dem Versetzen
    m.start();
    const int32_t me = with_powerup(m);
    m.game.take_events();
    m.game.place_grunt(me, TilePos{8, 4});
    const long long hit = m.run_until(8000, [&] { return m.event(GameEventKind::Sound, "WELDERGRUNTPROJIMPACT"); });
    m.run(100);
    check(hit >= 0, "der Schweißer hat geschossen (" + num(hit) + ")");
    check(m.info(me).alive && m.info(me).health == 20 && died_of(m, me).empty(), "der Unverwundbare verbrennt nicht");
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
    check(m.info(mate).health == 20 && m.info(mate).team == 1 && m.idle(foe),
          "greift den alten Kameraden nicht von selbst an");
    check(m.info(foe).health == 20, "der Bekehrer schlägt den neuen Kameraden nicht weiter");
}

// Scrollz: nur der Besitzer liest sie, weder verschenken noch als Kiste ablegen. Ein Toyer mit Rolle jagt nicht.
GRUNTZ_TEST_DATA(hilfe_scroll_stays) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    enemy(m, 6, 4);
    enemy(m, 12, 4, 14, 3);  // Toyer
    m.objects().back().damage = toy_number("SCROLL");
    m.start();
    const int32_t me = m.ready(2, 4), foe = m.game.grunt_at(TilePos{6, 4}), toyer = m.game.grunt_at(TilePos{12, 4});
    m.game.give_toy(me, "SCROLL", 1);
    m.game.select(me);
    check(!m.game.command_toy(tile_center(6), tile_center(4)), "an den Gegner: abgelehnt");
    check(!m.game.command_toy(tile_center(4), tile_center(6)), "als Kiste auf den Boden: abgelehnt");
    m.run(5000);
    bool box = false;
    for (const Game::Item& it : m.game.items()) box |= it.item == "TOYBOX";
    check(!box && m.info(me).toy == "SCROLL" && pose(m, foe).action != GruntAction::Play, "Rolle bleibt in der Hand");
    m.game.place_grunt(me, TilePos{10, 4});
    m.run(3000);
    check(m.info(toyer).tile == (TilePos{12, 4}), "Toyer mit Rolle bleibt stehen");
}

// Wingz: Tornado auf Gegner aus der Ferne, der Treffer stößt in eine zufällige Richtung; Boden bleibt ein Flugziel.
GRUNTZ_TEST_DATA(hilfe_wingz_tornado) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4, "WINGZ");
    enemy(m, 6, 4);
    m.start();
    const int32_t me = m.ready(2, 4), foe = m.game.grunt_at(TilePos{6, 4});
    m.order(me, 6, 4, true);
    const long long hit = m.run_until(5000, [&] { return m.info(foe).health < 20; });
    check(hit >= 2150 && hit <= 2260 && m.info(foe).health == 18 && m.info(me).tile == (TilePos{2, 4}),
          "Tornado trifft aus 4 Kacheln, 2 Schaden (" + num(hit) + ", " + num(m.info(foe).health) + ")");
    const long long thrown = m.run_until(400, [&] { return m.info(foe).tile != (TilePos{6, 4}); });
    check(thrown >= 0, "weggestoßen");
    Mini g(game_dir, 16, 10);
    g.grunt(2, 4, "WINGZ");
    g.start();
    const int32_t f = g.ready(2, 4);
    g.walk(f, 5, 4, 20000, true);
    check(g.info(f).tile == (TilePos{5, 4}), "Klick auf Boden: hingehen statt schießen");
}

// Wingz fliegen auch über den Wasserrand (Gruntz.exe FUN_0044dc20: Flugmaske 0xD02 enthält 0x800, das FUN_00477660
// den Randkacheln gibt). Zu Fuß bleibt der Rand gesperrt.
GRUNTZ_TEST_DATA(hilfe_wingz_wasserrand) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4, "WINGZ");
    m.grunt(2, 6);
    for (int y = 0; y < 10; ++y) {
        m.set(4, y, "WATER_T");
        m.set(5, y, "WATER");
    }
    m.start();
    const int32_t flyer = m.ready(2, 4), walker = m.ready(2, 6);
    m.walk(flyer, 7, 4);
    m.walk(walker, 7, 6);
    check(m.info(flyer).tile == (TilePos{7, 4}), "fliegt über Rand und Wasser");
    check(m.info(walker).tile.x < 4, "zu Fuß nicht über den Rand");
}

// Boxing Glovez: der Stoß wirft auch von der Brücke ins Wasser.
GRUNTZ_TEST_DATA(hilfe_gloves_off_bridge) {
    Mini m(game_dir, 16, 10);
    m.grunt(4, 4, "GLOVEZ");
    enemy(m, 5, 4);
    m.set(5, 4, "BRIDGE");
    m.set(6, 4, "WATER");
    m.start();
    const int32_t me = m.ready(4, 4), foe = m.game.grunt_at(TilePos{5, 4});
    m.order(me, 5, 4, true);
    std::string kind;
    m.run_until(4000, [&] {
        if (kind.empty()) kind = died_of(m, foe);
        return !kind.empty();
    });
    check(kind == "SINK", "Gegner versinkt (" + kind + ")");
}

// Toob Spikez: nur der Schwimmreifen platzt, an Land und im Wasser.
GRUNTZ_TEST_DATA(hilfe_toob_spikez) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4, "TOOB");
    m.grunt(2, 6, "WINGZ");
    m.add("ToobSpikez", 4, 4);
    m.add("ToobSpikez", 4, 6);
    m.start();
    const int32_t a = m.ready(2, 4), b = m.ready(2, 6);
    m.walk(a, 6, 4);
    m.walk(b, 6, 6);
    check(m.info(a).tool.empty() && m.info(a).health == 20, "Reifen geplatzt, sonst nichts");
    check(m.info(b).tool == "WINGZ", "Flügel bleiben");
    Mini w(game_dir, 16, 10);
    w.grunt(2, 4, "TOOB");
    for (int x = 3; x <= 6; ++x) w.set(x, 4, "WATER");
    w.add("ToobSpikez", 5, 4);
    w.start();
    const int32_t s = w.ready(2, 4);
    w.order(s, 8, 4);
    std::string kind;
    w.run_until(15000, [&] {
        if (kind.empty()) kind = died_of(w, s);
        return !kind.empty();
    });
    check(kind == "SINK", "im Wasser: Reifen weg, der Grunt versinkt (" + kind + ")");
}

// Spyz und Toy Boxez: eine ausspionierte Kiste gehört dem Team des Spions.
GRUNTZ_TEST_DATA(hilfe_spy_claims_toybox) {
    Mini m(game_dir, 16, 10);
    m.grunt(5, 4, "GAUNTLETZ");
    m.grunt(7, 4, "SPY");
    m.grunt(6, 8);
    m.set(6, 4, "ROCK");
    WwdObject& box = m.add("CoveredPowerup", 6, 4);
    box.powerup = pickup_index("TOYBOX");
    box.points = toy_number("YOYO");
    box.score = 1;  // Kiste des Gegners
    m.start();
    const int32_t smash = m.ready(5, 4), spy = m.ready(7, 4), walker = m.ready(6, 8);
    m.walk(smash, 6, 4, 20000, true);
    m.walk(smash, 2, 4);
    m.game.take_object_changes();
    m.walk(spy, 6, 4, 20000, true);
    bool recolored = false;
    for (const ObjectChange& c : m.game.take_object_changes())
        recolored |= c.kind == ObjectChange::Kind::Added && c.item == "TOYBOX" && c.color == "ORANGE";
    check(recolored, "Kiste trägt jetzt die eigene Farbe");
    m.walk(walker, 6, 4);
    check(m.info(walker).toy == "YOYO" && pose(m, walker).action != GruntAction::Play, "aufgehoben statt gespielt");
}

// Tool Thievez: werden erst auf einen Grunt mit Werkzeug aufmerksam.
GRUNTZ_TEST_DATA(hilfe_toolthief_needs_tool) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 8);
    enemy(m, 10, 4, 13, 2);
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{10, 4}), me = m.ready(2, 8);
    m.game.place_grunt(me, TilePos{7, 4});
    m.run(4000);
    check(m.info(foe).tile == (TilePos{10, 4}) && m.info(me).health == 20, "ohne Werkzeug: Dieb bleibt stehen");
    m.game.give_tool(me, "CLUB");
    const long long stolen = m.run_until(6000, [&] { return m.info(foe).tool == "CLUB"; });
    check(stolen >= 0, "mit Keule: kommt und stiehlt sie (" + num(stolen) + ")");
}

// Intersectionz: wer auf die Kreuzung tritt, läuft in seiner Richtung weiter.
GRUNTZ_TEST_DATA(hilfe_intersection) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    m.level.planes[0].tiles[size_t(4 * 16 + 4)] = 208;  // Pfeil nach Osten
    m.level.planes[0].tiles[size_t(4 * 16 + 5)] = 209;  // Kreuzung
    m.start();
    const int32_t me = m.ready(2, 4);
    m.walk(me, 4, 4);
    m.run(2000);
    check(m.info(me).tile == (TilePos{6, 4}), "geschoben über die Kreuzung (" + num(m.info(me).tile.x) + ")");
    Mini n(game_dir, 16, 10);
    n.grunt(5, 2);
    n.level.planes[0].tiles[size_t(4 * 16 + 5)] = 209;
    n.start();
    const int32_t other = n.ready(5, 2);
    n.walk(other, 5, 4);
    n.run(2000);
    check(n.info(other).tile == (TilePos{5, 5}), "zu Fuß von Norden: eine Kachel weiter nach Süden");
}

// Dumb Chaser: wer weit genug wegläuft, wird nicht weiter verfolgt.
GRUNTZ_TEST_DATA(hilfe_chaser_loses_sense) {
    Mini m(game_dir, 20, 10);
    m.grunt(1, 8);
    enemy(m, 14, 4, 1, 2);
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{14, 4}), me = m.ready(1, 8);
    m.game.place_grunt(me, TilePos{11, 4});  // gesehen wird im Kreis, dx² < (2 + 1 + 1)²
    m.run_until(3000, [&] { return m.info(foe).tile != (TilePos{14, 4}); });
    check(m.info(foe).tile != (TilePos{14, 4}), "in Reichweite: kommt");
    m.game.place_grunt(me, TilePos{1, 8});
    m.run(5000);
    const TilePos at = m.info(foe).tile;
    check(at.x >= 12 && m.idle(foe), "außer Reichweite: bleibt stehen (" + num(at.x) + "," + num(at.y) + ")");
}

// Smart Chaser: greift ein stärkeres Werkzeug nicht an, wehrt sich aber, und läuft ihm nicht nach.
GRUNTZ_TEST_DATA(hilfe_smartchaser_fights_back) {
    Mini m(game_dir, 20, 10);
    m.grunt(1, 8, "CLUB");
    enemy(m, 10, 4, 2, 3);
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{10, 4}), me = m.ready(1, 8);
    m.game.place_grunt(me, TilePos{9, 4});
    m.run(3000);
    check(m.info(me).health == 20, "von sich aus kein Angriff");
    m.order(me, 10, 4, true);
    const long long twice = m.run_until(7000, [&] { return m.info(me).health <= 18; });
    check(twice >= 0 && m.info(foe).alive, "angegriffen: schlägt wiederholt zurück (" + num(twice) + ")");
    m.order(me, 3, 8);
    m.run(4000);
    check(m.info(foe).tile == (TilePos{10, 4}), "läuft dem stärkeren Grunt nicht nach");
}

// Post Guard: rührt sich auch nach einem Angriff nicht von der Stelle.
GRUNTZ_TEST_DATA(hilfe_postguard_stays) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 8);
    enemy(m, 10, 4, 5, 3);
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{10, 4}), me = m.ready(2, 8);
    m.game.place_grunt(me, TilePos{9, 4});
    m.order(me, 10, 4, true);
    m.run_until(5000, [&] { return m.info(me).health < 20; });
    check(m.info(me).health < 20, "schlägt zurück");
    m.order(me, 3, 8);
    m.run(6000);
    check(m.info(foe).tile == (TilePos{10, 4}),
          "folgt nicht (" + num(m.info(foe).tile.x) + "," + num(m.info(foe).tile.y) + ")");
}

// Bombz: der Grunt rennt zum befohlenen Ort und explodiert dort, nicht darüber hinaus.
GRUNTZ_TEST_DATA(hilfe_bomb_stops_at_target) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4, "BOMB");
    enemy(m, 9, 4);
    m.set(4, 3, "ROCK");
    m.set(4, 4, "ROCK");  // im Weg: er läuft herum
    m.start();
    const int32_t me = m.ready(2, 4), foe = m.game.grunt_at(TilePos{9, 4});
    m.order(me, 6, 4, true);
    const long long t = m.run_until(6000, [&] { return !m.info(me).alive; });
    check(t >= 0 && m.info(me).tile == (TilePos{6, 4}),
          "explodiert auf (6,4) (" + num(m.info(me).tile.x) + "," + num(m.info(me).tile.y) + ")");
    check(m.info(foe).alive, "Gegner 3 Kacheln dahinter bleibt heil");
}

// Bomberz: zünden beim Entdecken und rennen geradeaus; wer ausweicht, überlebt. Der Bomber rennt über die alte
// Stelle hinaus, bis ihn etwas aufhält (Hilfebuch Level 23 (27,54): zwischen Bomber und Ziel stellen, weggehen), und
// sprengt dort, was im Weg steht.
GRUNTZ_TEST_DATA(hilfe_bomber_can_be_dodged) {
    Mini m(game_dir, 18, 10);
    m.grunt(2, 8);
    enemy(m, 12, 4, 7, 3);
    m.set(5, 4, "ROCK");
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{12, 4}), me = m.ready(2, 8);
    const int32_t rock = m.tile(5, 4);
    m.game.place_grunt(me, TilePos{8, 4});  // 4 Kacheln
    const long long run =
        m.run_until(4000, [&] { return m.info(foe).tile != (TilePos{12, 4}) || pose(m, foe).x != tile_center(12); });
    check(run >= 790 && run <= 1500, "zündet auf der Stelle und läuft dann los (" + num(run) + ")");
    m.game.place_grunt(me, TilePos{8, 8});
    const long long boom = m.run_until(4000, [&] { return !m.info(foe).alive; });
    check(boom >= 0 && m.info(foe).tile == (TilePos{6, 4}) && m.info(me).alive,
          "rennt über die alte Stelle bis vor den Fels (" + num(m.info(foe).tile.x) + "," + num(m.info(foe).tile.y) +
              ")");
    check(m.tile(5, 4) != rock, "der Fels im Weg ist gesprengt");
}

// Spielzeug für den Bomber (Yoyo-Trick der Tipps): Wer ihm ein Spielzeug gibt, nachdem er gezündet hat, sprengt sich
// nicht, auch nicht nach dem Spielen, wenn nichts mehr in Reichweite ist.
GRUNTZ_TEST_DATA(hilfe_toy_stops_bomber) {
    Mini m(game_dir, 18, 10);
    m.grunt(2, 8);
    enemy(m, 12, 4, 7, 3);
    m.set(5, 4, "ROCK");
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{12, 4}), me = m.ready(2, 8);
    const int32_t rock = m.tile(5, 4);
    m.game.give_toy(me, "YOYO");
    m.game.place_grunt(me, TilePos{10, 4});  // 2 Kacheln: er zündet
    m.run(100);
    m.game.place_grunt(me, TilePos{2, 8});  // weg: er rennt über die alte Stelle
    m.run_until(4000, [&] { return pose(m, foe).x != tile_center(12); });
    m.game.place_grunt(me, TilePos{12, 5});  // neben den Rennenden
    m.game.select(me);
    check(m.game.command_toy(tile_center(12), tile_center(4)), "Yoyo an den laufenden Bomber");
    m.run(300);
    check(pose(m, foe).action == GruntAction::Play, "Bomber spielt (" + num(int(pose(m, foe).action)) + ")");
    m.game.place_grunt(me, TilePos{2, 8});  // nichts mehr in Reichweite, was ihn wieder zündet
    m.run(12000);                           // Spielzeug bricht irgendwann, danach läuft er nicht weiter
    check(m.info(foe).alive && m.tile(5, 4) == rock && m.info(foe).tile == (TilePos{12, 4}),
          "der Bomber hat sich nicht gesprengt (bei " + num(m.info(foe).tile.x) + "," + num(m.info(foe).tile.y) + ")");
}

// Timebomberz: sprengen mit Zeitbomben frei, was ihnen im Weg steht, und kommen dann.
GRUNTZ_TEST_DATA(hilfe_timebomber_blasts_through) {
    Mini m(game_dir, 18, 10);
    m.grunt(1, 8);
    enemy(m, 10, 4, 12, 3);
    for (int y = 0; y < 10; ++y) m.set(8, y, "ROCK");
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{10, 4}), me = m.ready(1, 8);
    m.game.place_grunt(me, TilePos{5, 4});
    const long long open = m.run_until(15000, [&] {
        for (int y = 0; y < 10; ++y)
            if (m.tile(8, y) != m.tile_id("ROCK")) return true;
        return false;
    });
    check(open >= 0 && m.info(foe).alive, "Wand aufgesprengt, der Leger lebt (" + num(open) + ")");
    const long long boom = m.run_until(30000, [&] { return !m.info(me).alive; });
    check(boom >= 0 && m.info(foe).alive, "danach legt er die nächste beim Gegner (" + num(boom) + ")");
}
