// Werkzeuge (progress/features.txt, Bereich Tools): je Werkzeug ein Fall. Werte aus Dizgruntled GruntInfo.ts
// ToolInfos, AttackController (Schild, Handschuh-Rutschen, Schwerkraftstiefel), MoveController (Schwimmen 1400/1520 ms,
// Fliegen 20 x 500 ms, Feder springt) und TileController (Stacheln kosten Schwimmreifen und Feder).
#include <string>

#include "check.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

// Spieler mit Werkzeug bei (3,4) schlägt einmal auf den Gegner (5,4) ohne KI. Liefert dessen Lebenspunkte danach.
struct Duel {
    Mini m;
    int32_t me = 0, foe = 0;
    Duel(const std::string& dir, const std::string& tool, const std::string& foe_tool = "") : m(dir, 16, 10) {
        m.grunt(3, 4, tool);
        m.grunt(5, 4, foe_tool, 1);
        m.start();
        foe = m.game.grunt_at(TilePos{5, 4});
        me = m.ready(3, 4);
    }
    long long first_hit() {
        m.order(me, 5, 4, kUse);
        return m.run_until(8000, [&] { return m.info(foe).health < 20 || m.info(foe).tile != (TilePos{5, 4}); });
    }
};

}  // namespace

// Tools | Wingz: nach dem Spielen sind die Flügel wieder voll (Gruntz.exe: FUN_0044DC20 legt nach dem Spielzeug das
// gemerkte Werkzeug neu an, der Fall WINGZ setzt die Flugzeit auf 100 %; Tipz: "vermutlich Fehler im Original").
GRUNTZ_TEST_DATA(tool_wingz_toy_refill) {
    Mini m(game_dir, 16, 10);
    m.grunt(1, 4, "WINGZ");
    for (int x = 3; x <= 8; ++x) m.set(x, 4, "HOLE");
    m.icon(9, 4, "GAME_INGAMEICONZ_TOYZ_BEACHBALLZ");
    m.start();
    const int32_t g = m.ready(1, 4);
    auto flight = [&] {
        const std::vector<GruntPose> poses = m.game.poses();
        return poses.empty() ? -1 : poses.front().flight;
    };
    auto fly_to = [&](int x) {  // höchste Flugzeit, die unterwegs zu sehen ist, und die letzte
        std::pair<int, int> seen{-1, -1};
        m.order(g, x, 4);
        m.run_until(15000, [&] {
            const int f = flight();
            if (f >= 0) seen = {f > seen.first ? f : seen.first, f};
            return m.info(g).tile == (TilePos{x, 4}) && m.idle(g);
        });
        return seen;
    };
    const std::pair<int, int> first = fly_to(9);
    m.run(2000);
    m.game.select(g);
    check(m.game.command_toy(tile_center(9), tile_center(4)), "spielt mit dem eigenen Ball");
    m.run(30000);
    const std::pair<int, int> second = fly_to(1);
    check(first.second >= 0 && first.second < 18 && second.first >= 19,
          "nach dem ersten Flug " + num(first.second) + ", nach dem Spielen " + num(second.first));
}

// Tools | Boomerang: der Werfer bleibt stehen und fängt ihn (Gruntz.exe FUN_00461B80 löscht beim Angriffsbeginn den
// Laufbefehl +0x218; ohne Werkzeug läuft er dem Ziel nicht nach).
GRUNTZ_TEST_DATA(tool_boomerang_stays) {
    Duel d(game_dir, "BOOMERANG");
    const bool use_tool = true;
    d.m.order(d.me, 5, 4, use_tool);
    d.m.run(5000);
    check(d.m.info(d.foe).health < 20 && d.m.info(d.me).tile == (TilePos{3, 4}) && d.m.info(d.me).tool == "BOOMERANG",
          "getroffen, stehen geblieben, wieder in der Hand (" + num(d.m.info(d.me).tile.x) + ", " +
              d.m.info(d.me).tool + ")");
}

// Tools | Club: Schaden 8, Erholung 3500 ms zwischen zwei Schlägen.
GRUNTZ_TEST_DATA(tool_club) {
    Duel d(game_dir, "CLUB");
    d.first_hit();
    check(d.m.info(d.foe).health == 12, "Keule: 8 Schaden (" + num(d.m.info(d.foe).health) + ")");
    const long long second = d.m.run_until(6000, [&] { return d.m.info(d.foe).health < 12; });
    check(second >= 3400 && second <= 4300, "nächster Schlag nach der Erholung von 3500 ms (" + num(second) + ")");
}

// Tools | Sword: Schaden 10.
GRUNTZ_TEST_DATA(tool_sword) {
    Duel d(game_dir, "SWORD");
    d.first_hit();
    check(d.m.info(d.foe).health == 10, "Schwert: 10 Schaden (" + num(d.m.info(d.foe).health) + ")");
}

// Tools | Shield: halbiert den Schaden, den der Träger bekommt (AttackController.struckByGrunt).
GRUNTZ_TEST_DATA(tool_shield) {
    Duel d(game_dir, "CLUB", "SHIELD");
    d.first_hit();
    check(d.m.info(d.foe).health == 16, "Keule 8 auf Schild: 4 Schaden (" + num(d.m.info(d.foe).health) + ")");
}

// Tools | Glovez: der Getroffene rutscht eine Kachel weg (getSlideTarget).
GRUNTZ_TEST_DATA(tool_glovez) {
    Duel d(game_dir, "GLOVEZ");
    d.first_hit();
    d.m.run(1000);
    check(d.m.info(d.foe).tile == (TilePos{6, 4}) && d.m.info(d.foe).health == 19,
          "Handschuh: 1 Schaden und eine Kachel weg (" + num(d.m.info(d.foe).tile.x) + "," +
              num(d.m.info(d.foe).tile.y) + ")");
}

// Card 7640: the push takes 150 ms for the tile, measured in the original (docs/original-vergleich.md, "Timing of three
// hazards").
GRUNTZ_TEST_DATA(tool_glovez_push_time) {
    Duel d(game_dir, "GLOVEZ");
    const auto foe_x = [&] {
        for (const GruntPose& p : d.m.game.poses())
            if (p.id == d.foe) return p.x;
        return 0;
    };
    d.first_hit();
    const int32_t from = foe_x();
    const long long at = d.m.run_until(1000, [&] { return foe_x() == from + 32; });
    check(at == 150, "one tile in " + num(at) + " ms");
}

// Tools | Gravity bootz: keine Stachelschäden, kein Wegrutschen.
GRUNTZ_TEST_DATA(tool_gravitybootz) {
    Duel d(game_dir, "GLOVEZ", "GRAVITYBOOTZ");
    d.first_hit();
    d.m.run(1000);
    check(d.m.info(d.foe).tile == (TilePos{5, 4}), "Schwerkraftstiefel: bleibt trotz Handschuh stehen");
    Mini m(game_dir);
    m.grunt(2, 2, "GRAVITYBOOTZ");
    m.set(4, 2, "SPIKEZ");
    m.start();
    const int32_t g = m.ready(2, 2);
    m.walk(g, 4, 2);
    m.run(4000);
    check(m.info(g).health == 20, "auf Stacheln: keine Schäden (" + num(m.info(g).health) + ")");
}

// Tools | Toob (swim): ins Wasser 1400 ms, schwimmen 1000 ms je Kachel, raus 1520 ms; Stacheln kosten den Reifen.
GRUNTZ_TEST_DATA(tool_toob) {
    Mini m(game_dir, 16, 8);
    m.grunt(2, 4, "TOOB");
    for (int x = 4; x <= 7; ++x) m.set(x, 4, "WATER");
    m.set(10, 4, "SPIKEZ");
    m.start();
    const int32_t g = m.ready(2, 4);
    m.order(g, 9, 4);
    m.run_until(5000, [&] { return m.info(g).tile == (TilePos{4, 4}); });
    const long long in = m.run_until(3000, [&] { return m.info(g).tool == "TOOBWATER"; });
    check(in >= 1390 && in <= 1410, "einsteigen 1400 ms (" + num(in) + ")");
    const long long step = m.run_until(3000, [&] { return m.info(g).tile == (TilePos{5, 4}); });
    check(step >= 990 && step <= 1010, "Schritt im Wasser 1000 ms (" + num(step) + ")");
    m.run_until(8000, [&] { return m.info(g).tile == (TilePos{8, 4}); });
    const long long out = m.run_until(3000, [&] { return m.info(g).tool == "TOOB"; });
    check(out >= 1510 && out <= 1530, "aussteigen 1520 ms (" + num(out) + ")");
    m.walk(g, 10, 4);
    check(m.info(g).tool.empty(), "Stacheln: Schwimmreifen kaputt");
}

// Tools | Wingz: fliegt über Wasser und Löcher, Flugzeit 20 x 500 ms, danach fällt der Grunt.
GRUNTZ_TEST_DATA(tool_wingz) {
    Mini m(game_dir, 16, 8);
    m.grunt(2, 4, "WINGZ");
    for (int x = 3; x <= 5; ++x) m.set(x, 4, "WATER");
    m.set(6, 4, "HOLE");
    m.start();
    const int32_t g = m.ready(2, 4);
    m.walk(g, 8, 4);
    check(m.info(g).tile == (TilePos{8, 4}) && m.info(g).alive && m.info(g).tool == "WINGZ",
          "über Wasser und Loch geflogen, gelandet");
    Mini lake(game_dir, 16, 8);
    lake.grunt(2, 4, "WINGZ");
    for (int x = 3; x <= 13; ++x)
        for (int y = 1; y <= 6; ++y) lake.set(x, y, "WATER");
    lake.start();
    const int32_t f = lake.ready(2, 4);
    // Hin und her über dem See, bis die Flugzeit aufgebraucht ist.
    lake.order(f, 12, 4);
    lake.run_until(8000, [&] { return lake.info(f).tile == (TilePos{12, 4}); });
    lake.order(f, 4, 2);
    std::string kind;
    const long long fall = lake.run_until(12000, [&] {
        for (const GruntPose& p : lake.game.poses())
            if (p.id == f && p.action == GruntAction::Death) kind = p.death_kind;
        return !kind.empty();
    });
    check(fall >= 0 && kind == "SINK", "Flugzeit aufgebraucht über Wasser: versinkt (" + kind + ")");
}

// Tools | Spring: springt über Wasser, Loch und Stacheln auf die übernächste Kachel; Stacheln kosten die Feder.
GRUNTZ_TEST_DATA(tool_spring) {
    Mini m(game_dir, 16, 8);
    m.grunt(2, 4, "SPRING");
    for (int y = 0; y < 8; ++y) m.set(4, y, "WATER");  // Graben quer durchs Level
    m.start();
    const int32_t g = m.ready(2, 4);
    bool wet = false;
    m.order(g, 6, 4);
    m.run_until(10000, [&] {
        wet |= m.info(g).tile.x == 4;
        return m.info(g).tile == (TilePos{6, 4}) && m.idle(g);
    });
    check(m.info(g).tile == (TilePos{6, 4}) && !wet && m.info(g).alive, "über den Wassergraben gesprungen");
    Mini s(game_dir);
    s.grunt(2, 2, "SPRING");
    s.set(5, 1, "METAL");
    s.set(5, 3, "METAL");
    s.set(4, 2, "SPIKEZ");
    s.set(5, 2, "SPIKEZ");
    s.start();
    const int32_t h = s.ready(2, 2);
    s.walk(h, 4, 2);
    check(s.info(h).tool.empty(), "auf Stacheln gelandet: Feder kaputt");
}

namespace {
std::string death_of(Mini& m, int32_t id) {
    for (const GruntPose& p : m.game.poses())
        if (p.id == id && p.action == GruntAction::Death) return p.death_kind;
    return "";
}
}  // namespace

// Tools | Bomb: anzünden 400 ms, Lunte 400 ms, dann mit 200 ms je Kachel zum befohlenen Ort; dort explodieren
// 3 x 3 Kacheln (TileController.explodeTile): Fels bricht, Grunts darin explodieren, der Bomber auch.
GRUNTZ_TEST_DATA(tool_bomb) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4, "BOMB");
    m.grunt(7, 5, "", 1);  // neben dem Explosionspunkt (7,4)
    m.grunt(7, 7, "", 1);  // außerhalb
    m.set(8, 4, "ROCK");
    m.start();
    const int32_t nearby = m.game.grunt_at(TilePos{7, 5});
    const int32_t distant = m.game.grunt_at(TilePos{7, 7});
    const int32_t g = m.ready(2, 4);
    m.order(g, 7, 4, kUse);
    const long long t = m.run_until(5000, [&] { return !m.info(g).alive; });
    check(t >= 1790 && t <= 1820, "Explosion nach 400 + 400 + 5 x 200 ms (" + num(t) + ")");
    check(death_of(m, g) == "EXPLODE" && death_of(m, nearby) == "EXPLODE", "Bomber und Nachbar explodieren");
    check(m.info(distant).alive, "zwei Kacheln weg: überlebt");
    check(m.tile(8, 4) != m.tile_id("ROCK"), "Fels neben dem Ziel zerbrochen");
}

// Tools | Time bomb: Ablegen 800 ms, tickt 4000 ms langsam (1000 ms) und 1000 ms schnell (200 ms), dann 3 x 3.
GRUNTZ_TEST_DATA(tool_timebomb) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4, "TIMEBOMB");
    m.grunt(4, 5, "", 1);
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{4, 5});
    const int32_t g = m.ready(2, 4);
    m.game.take_events();
    m.order(g, 3, 4, kUse);
    int ticks = 0;
    bool moved = false;
    const long long t = m.run_until(8000, [&] {
        for (const GameEvent& e : m.game.take_events()) ticks += e.sound == "GAME/SOUNDZ/TIMEBOMB1.WAV";
        if (!moved && m.idle(g)) moved = m.order(g, 2, 8);  // abgelegt: weg da
        return !m.info(foe).alive;
    });
    check(t >= 5790 && t <= 5820, "Explosion nach 800 + 4000 + 1000 ms (" + num(t) + ")");
    check(ticks == 10, "Ticken: Start, 3 langsam, schnell, 5 schnell (" + num(ticks) + ")");
    check(death_of(m, foe) == "EXPLODE" && m.info(g).alive, "Gegner neben der Bombe explodiert, Leger ist weg");
}

// Tools | Warpstein: der Träger läuft mit seinem eigenen Takt (800 ms je Kachel, nicht die 600 ohne Werkzeug),
// gesetzt wie aufgehoben (Karte 3554).
GRUNTZ_TEST_DATA(tool_warpstone_rate) {
    for (const bool picked : {false, true}) {
        Mini m(game_dir, 16, 8);
        m.grunt(2, 2, picked ? "" : "WARPSTONE");
        if (picked) m.icon(3, 2, "GAME_INGAMEICONZ_TOOLZ_WARPSTONEZ1");
        m.start();
        const int32_t g = m.ready(2, 2);
        if (picked) {
            m.walk(g, 3, 2);
            m.run(4000);
        }
        const TilePos from = m.info(g).tile;
        m.order(g, from.x + 5, from.y);
        const long long ms = m.run_until(9000, [&] { return m.info(g).tile.x == from.x + 5; });
        check(m.info(g).tool.compare(0, 9, "WARPSTONE") == 0, "Werkzeug " + m.info(g).tool);
        check(ms >= 3900, std::string(picked ? "aufgehoben" : "gesetzt") + ": 5 Kacheln in " + num(ms) + " ms");
    }
}

// Karte 3976: der Angriffsbefehl verfolgt das Ziel nur bis zum ersten Schlag (Gruntz.exe FUN_0046d9b0 löscht ihn).
GRUNTZ_TEST_DATA(tool_attack_no_chase_after_hit) {
    Duel d(game_dir, "GAUNTLETZ");
    const long long hit = d.first_hit();
    d.m.game.set_local_team(1);  // der Gegner geht weg
    d.m.order(d.foe, 12, 4);
    d.m.game.set_local_team(0);
    d.m.run(8000);
    check(hit >= 0 && d.m.info(d.foe).tile == (TilePos{12, 4}) && d.m.info(d.me).tile == (TilePos{4, 4}),
          "Gegner weg, der Angreifer bleibt stehen (" + num(d.m.info(d.me).tile.x) + ")");
}
