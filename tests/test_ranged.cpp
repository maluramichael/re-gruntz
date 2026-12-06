// Fernwaffen (progress/features.txt, Bereiche Tools und Combat): Stein, Nerf-Pistole, Gun hat, Schweißer, Bumerang.
// Werte aus Dizgruntled GruntInfo.ts (range, throwDuration, attackDelay, damage), AttackController (useRangedTool,
// spawnProjectile, struckByProjectile, getAlertDistance) und ProjectileController (HIT_DISTANCE 16, returnBoomerang).
#include <string>

#include "check.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

// Werfer bei (2,4) mit Werkzeug, Gegner ohne KI bei (2 + dist, 4).
struct Range {
    Mini m;
    int32_t me = 0, foe = 0;
    TilePos foe_at;
    Range(const std::string& dir, const std::string& tool, int dist, const std::string& foe_tool = "")
        : m(dir, 16, 10), foe_at{2 + dist, 4} {
        m.grunt(2, 4, tool);
        m.grunt(foe_at.x, foe_at.y, foe_tool, 1);
        m.start();
        foe = m.game.grunt_at(foe_at);
        me = m.ready(2, 4);
    }
    // Angriffsbefehl auf den Gegner, Zeit bis zum ersten Treffer (Lebenspunkte oder Tod).
    long long first_hit() {
        m.order(me, foe_at.x, foe_at.y, true);
        return m.run_until(5000, [&] { return m.info(foe).health < 20 || !m.info(foe).alive; });
    }
    std::string death_kind(int32_t id) {
        for (const GruntPose& p : m.game.poses())
            if (p.id == id && p.action == GruntAction::Death) return p.death_kind;
        return "";
    }
};

}  // namespace

// Tools | Rock: Reichweite 4, Wurf nach 300 ms, Flugzeit 1000 ms, Schaden 8; der Werfer bleibt stehen.
GRUNTZ_TEST_DATA(tool_rock) {
    Range r(game_dir, "ROCK", 4);
    r.m.game.take_events();
    const long long t = r.first_hit();
    check(t >= 1290 && t <= 1320, "Treffer nach 300 + 1000 ms (" + num(t) + ")");
    check(r.m.info(r.foe).health == 12, "Stein: 8 Schaden (" + num(r.m.info(r.foe).health) + ")");
    check(r.m.info(r.me).tile == (TilePos{2, 4}), "Werfer bleibt auf seiner Kachel");
    check(r.m.event(GameEventKind::Sound, "ROCKZGRUNTPROJECTILE"), "Einschlag ROCKGRUNT/ROCKZGRUNTPROJECTILE");
}

// Tools | Nerf gun: Reichweite 5, Flugzeit 1500 ms, Schaden 1, stößt den Getroffenen eine Kachel weg.
GRUNTZ_TEST_DATA(tool_nerfgun) {
    Range r(game_dir, "NERFGUN", 5);
    const long long t = r.first_hit();
    check(t >= 1840 && t <= 1870, "Treffer nach 350 + 1500 ms (" + num(t) + ")");
    r.m.run(1000);
    check(r.m.info(r.foe).health == 19 && r.m.info(r.foe).tile == (TilePos{8, 4}),
          "1 Schaden und eine Kachel weggerutscht (" + num(r.m.info(r.foe).tile.x) + "," + num(r.m.info(r.foe).tile.y) +
              ")");
}

// Tools | Gun hat: Reichweite 6, Flugzeit 1500 ms, Schaden 10; ein Gun-Hat-Träger nimmt nur die Hälfte.
GRUNTZ_TEST_DATA(tool_gunhat) {
    Range r(game_dir, "GUNHAT", 6);
    const long long t = r.first_hit();
    check(t >= 1850 && t <= 1880, "Treffer nach 360 + 1500 ms (" + num(t) + ")");
    check(r.m.info(r.foe).health == 10, "Gun hat: 10 Schaden (" + num(r.m.info(r.foe).health) + ")");
    Range h(game_dir, "GUNHAT", 6, "GUNHAT");
    h.first_hit();
    check(h.m.info(h.foe).health == 15, "auf Gun-Hat-Träger: 5 Schaden (" + num(h.m.info(h.foe).health) + ")");
}

// Tools | Welder: Reichweite 4, Flugzeit 1500 ms, verbrennt den Getroffenen; Gun-Hat-Träger nehmen 20 / 2 Schaden.
GRUNTZ_TEST_DATA(tool_welder) {
    Range r(game_dir, "WELDER", 4);
    const long long t = r.first_hit();
    check(t >= 1740 && t <= 1770, "Treffer nach 250 + 1500 ms (" + num(t) + ")");
    check(r.death_kind(r.foe) == "BURN", "Getroffener verbrennt (" + r.death_kind(r.foe) + ")");
    Range h(game_dir, "WELDER", 4, "GUNHAT");
    h.first_hit();
    check(h.m.info(h.foe).alive && h.m.info(h.foe).health == 10, "Gun-Hat-Träger: 10 Schaden statt Tod");
}

// Tools | Boomerang: fliegt im Kreis durch das Ziel (400 ms je Kachel Abstand, 1200 ms bei Abstand 3), trifft unterwegs
// (6 Schaden), ist so lange weg und kommt zum Werfer zurück.
GRUNTZ_TEST_DATA(tool_boomerang) {
    Range r(game_dir, "BOOMERANG", 3);
    const long long t = r.first_hit();
    check(t >= 850 && t <= 1050, "Treffer auf halber Runde, 400 + etwa 600 ms (" + num(t) + ")");
    check(r.m.info(r.foe).health == 14, "Bumerang: 6 Schaden (" + num(r.m.info(r.foe).health) + ")");
    // Wurf auf eine leere Kachel: der Werfer bleibt stehen und fängt ihn wieder.
    Range e(game_dir, "BOOMERANG", 8);
    e.m.order(e.me, 5, 4, true);
    e.m.run(1000);
    check(e.m.info(e.me).tool.empty() && e.m.info(e.me).tile == (TilePos{2, 4}), "Bumerang unterwegs, Hand leer");
    const long long back = e.m.run_until(2000, [&] { return e.m.info(e.me).tool == "BOOMERANG"; });
    check(back >= 590 && back <= 620, "zurück nach 400 + 1200 ms (" + num(1000 + back) + ")");
}

// Combat | Ranged attacks and projectiles: KI wirft aus Alarmweite + Reichweite - 2 + 2 statt heranzulaufen, wer die
// Zielkachel vor dem Einschlag verlässt, wird nicht getroffen, außer Reichweite läuft der Werfer erst heran.
GRUNTZ_TEST_DATA(combat_ranged) {
    Mini m(game_dir, 16, 10);
    m.grunt(5, 4);
    m.grunt(9, 4, "ROCK", 1);
    m.objects().back().points = 1;     // DumbChaser
    m.objects().back().direction = 0;  // ohne Alarmweite: 0 + (4 - 2) + 2 = 4 Kacheln
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{9, 4});
    const int32_t me = m.game.grunt_at(TilePos{5, 4});
    // Während der Ankunft (6370 ms) ist der Grunt keine Bedrohung (IGNORE_ACTIONS Enter).
    const long long hit = m.run_until(10000, [&] { return m.info(me).health < 20; });
    check(hit >= 6370, "kein Wurf während der Ankunft (" + num(hit) + ")");
    check(hit >= 0 && m.info(me).health == 12, "KI-Steinwerfer trifft aus 4 Kacheln (" + num(m.info(me).health) + ")");
    check(m.info(foe).tile == (TilePos{9, 4}), "KI bleibt stehen und wirft");

    Range d(game_dir, "ROCK", 4);
    d.m.order(d.me, 6, 4, true);
    d.m.run(400);  // Stein fliegt seit 100 ms
    d.m.game.place_grunt(d.foe, TilePos{6, 7});
    d.m.run(1500);
    check(d.m.info(d.foe).health == 20, "Ziel hat die Kachel verlassen: kein Treffer");

    Range f(game_dir, "ROCK", 5);
    f.first_hit();
    check(f.m.info(f.foe).health == 12 && f.m.info(f.me).tile == (TilePos{3, 4}),
          "aus 5 Kacheln: erst eine Kachel heran, dann geworfen");
}
