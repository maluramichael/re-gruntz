// Powerups (progress/features.txt, Bereich Powerups): je Powerup ein Fall. Wirkung nach Dizgruntled
// AttackController (posesThreat, struckByGrunt, struckForDamage, chargeStamina), ToolController.getTool,
// MoveController.getMoveRate und PickupController (pickupConversion), Dauer 20000 ms nach ATTRIBUTEZ [Powerupz].
#include <algorithm>
#include <cstdlib>
#include <string>

#include "check.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

int chebyshev_distance(TilePos a, TilePos b) {
    return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
}

// Spieler bei (2,4) hebt das Powerup auf (3,4) auf und steht danach dort.
struct PowerupLevel {
    Mini m;
    int32_t me = 0, foe = 0;  // foe: Gegner, gleich nach dem Laden ermittelt
    TilePos foe_at{-1, -1};
    PowerupLevel(const std::string& dir, const std::string& powerup, const std::string& tool = "") : m(dir, 16, 10) {
        m.grunt(2, 4, tool);
        m.icon(3, 4, "GAME_INGAMEICONZ_POWERUPZ_" + powerup);
    }
    // Gegner (KI-Nummer aus data.ts AI, Alarmweite) auf (x, y).
    void enemy(int x, int y, int ai, int alert, const std::string& tool = "") {
        m.grunt(x, y, tool, 1);
        foe_at = TilePos{x, y};
        m.objects().back().points = ai;
        m.objects().back().direction = alert;
    }
    void start() {
        m.start();
        if (foe_at.x >= 0) foe = m.game.grunt_at(foe_at);
        me = m.ready(2, 4);
        m.walk(me, 3, 4);
    }
};

}  // namespace

// Powerups | Ghost: Gegner-KI sieht den Grunt nicht (posesThreat), nach 20000 ms wieder sichtbar.
GRUNTZ_TEST_DATA(powerup_ghost) {
    PowerupLevel p(game_dir, "GHOST");
    p.enemy(
        8, 4, 1,
        4);  // DumbChaser, sieht unter 4 + 1 + 1 = 6 (Gruntz.exe FUN_004679d0): vom Start (2,4) 6 weit, vom Powerup 5
    p.start();
    const int32_t chaser = p.foe;
    check(p.m.info(p.me).powerup == "GHOST", "Geist aufgehoben");
    p.m.run(1000);  // laufenden Schritt beenden
    const TilePos stop = p.m.info(chaser).tile;
    p.m.run(5000);
    check(p.m.info(chaser).tile == stop && chebyshev_distance(stop, TilePos{3, 4}) > 1,
          "Jäger bleibt stehen und greift nicht an, solange der Grunt ein Geist ist");
    const long long gone = p.m.run_until(30000, [&] { return p.m.info(p.me).powerup.empty(); });
    p.m.run(3000);
    check(gone >= 0 && p.m.info(chaser).tile != stop, "nach dem Powerup kommt der Jäger");
}

// Powerups | Super speed: Schritt in rate / 2 (MoveController.getMoveRate).
GRUNTZ_TEST_DATA(powerup_superspeed) {
    PowerupLevel p(game_dir, "SUPERSPEED");
    p.start();
    p.m.order(p.me, 9, 4);
    const long long t = p.m.run_until(10000, [&] { return p.m.info(p.me).tile == (TilePos{9, 4}); });
    check(t >= 1780 && t <= 1820, "6 Kacheln in 1800 ms statt 3600 (" + num(t) + ")");
}

// Powerups | Invulnerability: auch Stacheln kosten nichts (Gruntz.exe FUN_0045D0E0, Zustand 0x38).
GRUNTZ_TEST_DATA(powerup_invulnerability_spikes) {
    PowerupLevel p(game_dir, "INVULNERABILITY");
    p.m.set(5, 4, "SPIKEZ");
    p.start();
    p.m.walk(p.me, 5, 4);
    p.m.run(3000);
    check(p.m.info(p.me).health == 20 && p.m.info(p.me).tile == (TilePos{5, 4}),
          "auf Stacheln: keine Schäden (" + num(p.m.info(p.me).health) + ")");
}

// Powerups | Invulnerability: Treffer kosten nichts (struckForDamage).
GRUNTZ_TEST_DATA(powerup_invulnerability) {
    PowerupLevel p(game_dir, "INVULNERABILITY");
    p.enemy(11, 4, 1, 7, "CLUB");  // sieht unter 7 + 1 + 1 = 9: vom Start 9 weit, vom Powerup 8, kommt erst danach
    p.start();
    p.m.run(12000);
    check(p.m.info(p.me).health == 20, "Keulenschläge kosten nichts (" + num(p.m.info(p.me).health) + " Lebenspunkte)");
    const long long gone = p.m.run_until(30000, [&] { return p.m.info(p.me).powerup.empty(); });
    p.m.run(5000);
    check(gone >= 0 && p.m.info(p.me).health < 20,
          "danach treffen die Schläge wieder (" + num(p.m.info(p.me).health) + ", " + num(gone) + ")");
}

// Powerups | Conversion: Treffer bekehrt den Gegner (Team und Farbe), Angreifer +5; der Bekehrer verliert alle
// 500 ms 1 Lebenspunkt (ATTRIBUTEZ ConversionTime).
GRUNTZ_TEST_DATA(powerup_conversion) {
    PowerupLevel p(game_dir, "CONVERSION");
    p.enemy(5, 4, 0, 0);
    p.start();
    const int32_t other = p.foe;
    const int before = p.m.info(p.me).health;
    p.m.run(500 * 6);
    const int after = p.m.info(p.me).health;
    check(before - after == 6, "sechs mal 500 ms: 6 Lebenspunkte weniger (" + num(before) + " -> " + num(after) + ")");
    p.m.order(p.me, 5, 4, true);
    p.m.run_until(5000, [&] { return p.m.info(other).team == 0; });
    check(p.m.info(other).team == 0 && p.m.info(other).alive, "Gegner ist jetzt im eigenen Team");
}

// Powerups | Death touch: Werkzeug REAPER (Schaden 100), Schritt 800 ms.
GRUNTZ_TEST_DATA(powerup_deathtouch) {
    PowerupLevel p(game_dir, "DEATHTOUCH");
    p.enemy(5, 4, 0, 0);
    p.start();
    const int32_t other = p.foe;
    p.m.order(p.me, 5, 4, true);
    const long long dead = p.m.run_until(5000, [&] { return !p.m.info(other).alive || p.m.info(other).health == 0; });
    check(dead >= 0, "ein Schlag tötet");
    p.m.run(5000);
    p.m.order(p.me, 3, 7);
    const long long step = p.m.run_until(3000, [&] { return p.m.info(p.me).tile != (TilePos{4, 4}); });
    check(step >= 780 && step <= 820, "Schritt dauert 800 ms (" + num(step) + ")");
}

// Powerups | Roidz: Ausdauer bleibt voll (chargeStamina ohne Erholung).
GRUNTZ_TEST_DATA(powerup_roidz) {
    PowerupLevel p(game_dir, "ROIDZ", "GAUNTLETZ");
    p.m.set(5, 4, "ROCK");
    p.m.set(5, 5, "ROCK");
    p.start();
    p.m.walk(p.me, 5, 4, 20000, true);
    check(p.m.info(p.me).stamina == 20, "nach dem Felsbruch Ausdauer 20 (" + num(p.m.info(p.me).stamina) + ")");
    p.m.walk(p.me, 5, 5, 20000, true);
    check(p.m.tile(5, 5) != p.m.tile_id("ROCK"), "gleich der nächste Fels, ohne Pause");
}

// Powerups | Reactive armor: der Angreifer bekommt 75 % des Schadens zurück (struckByGrunt).
GRUNTZ_TEST_DATA(powerup_reactivearmor) {
    PowerupLevel p(game_dir, "REACTIVEARMOR");
    p.enemy(11, 4, 1, 7, "CLUB");  // Keule: Schaden 8; sieht unter 9, kommt erst nach dem Aufheben
    p.start();
    const int32_t club = p.foe;
    p.m.run_until(15000, [&] { return p.m.info(p.me).health < 20; });
    check(p.m.info(p.me).health == 18 && p.m.info(club).health == 14, "Keule 8: Träger verliert 2, Angreifer 6 (" +
                                                                          num(p.m.info(p.me).health) + ", " +
                                                                          num(p.m.info(club).health) + ")");
}

// Attributes | Werte der Attributdatei (Karte 3269): Tempo, Ladezeit, Powerup-Dauer (Vorgabe und am Chip), Bekehrung
// ohne Zeitende, Wegstoßen, Warpstein-Teil nach der Levelnummer, Schutz nach dem Abwurf.
GRUNTZ_TEST_DATA(attribute_values) {
    check(tool_info("SPRING").rate == 800 && tool_info("BOMB").recharge == 2000,
          "Feder 800 ms je Kachel, Bombe lädt 2000 ms");

    // Restzeit nach dem Aufheben; start() wartet die 1240 ms der Aufhebe-Animation schon ab.
    for (int chip : {0, 10000}) {
        PowerupLevel p(game_dir, "GHOST");
        p.m.objects().back().face_dir = chip;
        p.start();
        const long long left = p.m.run_until(40000, [&] { return p.m.info(p.me).powerup.empty(); });
        const long long want = (chip ? chip : 20000) - 1240;
        check(left >= want - 20 && left <= want + 20, "Powerup, Chip " + num(chip) + ": noch " + num(left) + " ms");
    }

    PowerupLevel c(game_dir, "CONVERSION");
    c.start();
    const long long dead = c.m.run_until(20000, [&] { return !c.m.info(c.me).alive; });
    check(dead >= 10000 - 1260 && dead <= 10000 - 1220, "Bekehrung: Tod 10 s nach dem Aufheben (" + num(dead) + ")");

    Mini k(game_dir, 16, 10);
    k.grunt(2, 4, "NERFGUN");
    k.grunt(6, 4, "SPRING", 1);
    k.start();
    const int32_t foe = k.game.grunt_at(TilePos{6, 4});
    k.order(k.ready(2, 4), 6, 4, true);
    k.run_until(5000, [&] { return k.info(foe).health < 20; });
    const long long slid = k.run_until(3000, [&] { return k.info(foe).tile == (TilePos{7, 4}); });
    check(slid >= 140 && slid <= 160, "Wegstoßen dauert 150 ms (" + num(slid) + ")");

    Mini w(game_dir);
    w.grunt(2, 4);
    w.icon(3, 4, "GAME_INGAMEICONZ_TOOLZ_WARPSTONEZ4");
    w.game.load(w.data, w.level, 23);
    bool redrawn = false;
    for (const ObjectChange& o : w.game.take_object_changes())
        redrawn |= o.kind == ObjectChange::Kind::Recolor && o.image_set.find("WARPSTONEZ3") != std::string::npos;
    const int32_t g = w.ready(2, 4);
    w.walk(g, 3, 4);
    check(w.info(g).tool == "WARPSTONEZ3" && redrawn,
          "Level 23: Teil 3 statt des gezeichneten 4 (" + w.info(g).tool + ")");

    const GameData data(game_dir);
    const WwdLevel level = WwdLevel::decode(data.load("GAME/BATTLEZ/RUMBLE IN THE ROCKZ.WWD"));
    Game battle;
    battle.load(data, level);
    battle.start_battle(Game::BattleSetup{});
    auto blinking = [&] {
        for (const GruntPose& pose : battle.poses())
            if (pose.blink_off) return true;
        return false;
    };
    bool late = false;
    battle.tick(3000);
    for (int i = 0; i < 40; ++i) {  // 3000 bis 7000 ms: nach der Abwurf-Animation (1840 ms) noch geschützt
        battle.tick(100);
        late |= blinking();
    }
    battle.tick(200);
    bool after = false;
    for (int i = 0; i < 3; ++i) {  // 7200 bis 7500 ms: vorbei, der nächste Abwurf der Computer kommt erst bei 7500
        after |= blinking();
        battle.tick(90);
    }
    check(late && !after, "Schutz nach dem Abwurf blinkt 7000 ms");
}
