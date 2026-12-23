// KI-Arten (progress/features.txt, Bereich AI): je Art ein Fall. Verhalten nach Dizgruntled AIController (think,
// onWalk, onChase, onAttack, onStruck, onEngage, onDeath), AttackController (chase, posesThreat: Alarmweite + 2,
// getAlertDistance) und GruntController.checkFlee. KI-Nummern aus data.ts AI.
#include <algorithm>
#include <cstdlib>
#include <set>
#include <string>

#include "check.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

enum Ai {
    DumbChaser = 1,
    SmartChaser,
    HitAndRun,
    Defender,
    PostGuard,
    ObjectGuard,
    Gauntletz = 9,
    Shovel = 11,
    ToolThief = 13,
    Toyer
};

int dist(TilePos a, TilePos b) {
    return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
}

int32_t toy_index(const std::string& toy) {
    for (int32_t i = 1; i < 60; ++i)
        if (toy_from_index(i) == toy) return i;
    return 0;
}

// Spieler kommt bei (2,8) an (weit weg, während der Ankunft sieht ihn keine KI), Gegner mit KI bei (10,4).
struct AiLevel {
    Mini m;
    int32_t me = 0, foe = 0;
    AiLevel(const std::string& dir, int ai, int alert, const std::string& tool = "", const std::string& my_tool = "")
        : m(dir, 18, 10) {
        m.grunt(2, 8, my_tool);
        m.grunt(10, 4, tool, 1);
        m.objects().back().points = ai;
        m.objects().back().direction = alert;
    }
    WwdObject& foe_object() { return m.objects().back(); }
    void start() {
        m.start();
        // Nicht über grunt_at: Arbeiter-KI läuft schon beim Laden los und belegt dann die nächste Kachel.
        for (int32_t id = 1; id < 10 && !foe; ++id) {
            GruntInfo i;
            if (m.game.grunt(id, i) && i.team == 1) foe = id;
        }
        me = m.ready(2, 8);
    }
    void put_me(int x, int y) { m.game.place_grunt(me, TilePos{x, y}); }
};

}  // namespace

// AI | Dumb chaser: sieht Gegner im Kreis dx² + dy² < (Alarmweite + 1 + ToolAA)² (Exe FUN_004679d0), ruft ENEMYSEES
// und läuft hin.
GRUNTZ_TEST_DATA(ai_dumbchaser) {
    AiLevel a(game_dir, DumbChaser, 2);  // Radius 4, Kreisrand ausgenommen
    a.start();
    a.put_me(6, 4);  // 4 gerade: auf dem Rand
    a.m.run(2000);
    check(a.m.info(a.foe).tile == (TilePos{10, 4}), "4 Kacheln gerade: Jäger bleibt stehen");
    a.put_me(7, 1);  // 3 und 3 schräg: 18, außerhalb
    a.m.run(2000);
    check(a.m.info(a.foe).tile == (TilePos{10, 4}), "3 und 3 schräg: Jäger bleibt stehen");
    a.m.game.take_events();
    a.put_me(7, 2);  // 3 und 2: 13, innerhalb
    bool seen = false;
    const long long t = a.m.run_until(6000, [&] {
        seen |= a.m.event(GameEventKind::Voice, "VOICES/ENEMYDETECT/ENEMYSEES");
        return a.m.info(a.me).health < 20;
    });
    check(t >= 0 && seen, "3 und 2: ENEMYSEES, kommt und schlägt zu (" + num(t) + ")");
}

// AI | Smart chaser: lässt Gegner mit stärkerem Werkzeug in Ruhe (isWeaker), jagt gleich starke.
GRUNTZ_TEST_DATA(ai_smartchaser) {
    AiLevel club(game_dir, SmartChaser, 2, "", "CLUB");
    club.start();
    club.put_me(7, 4);
    club.m.run(4000);
    check(club.m.info(club.foe).tile == (TilePos{10, 4}), "gegen Keule (8 > 1): bleibt stehen");
    AiLevel bare(game_dir, SmartChaser, 2);
    bare.start();
    bare.put_me(7, 4);
    bare.m.run(4000);
    check(bare.m.info(bare.foe).tile != (TilePos{10, 4}), "gegen gleich starken Grunt: jagt ihn");
}

// AI | Hit and run: schlägt zu und flieht, solange die Ausdauer lädt. Ziele -2..+1 um sich, keines im 5x5-Feld um den
// Gegner (Gruntz.exe FUN_004EDB20): steht der Gegner östlich, weicht er nach Westen, steht er westlich, bleibt er.
GRUNTZ_TEST_DATA(ai_hitandrun) {
    for (const bool east : {true, false}) {
        AiLevel a(game_dir, HitAndRun, 2);
        a.start();
        a.put_me(east ? 13 : 7, 4);
        const long long hit = a.m.run_until(6000, [&] { return a.m.info(a.me).health < 20; });
        const TilePos at = a.m.info(a.foe).tile;
        int distant = 0;
        a.m.run_until(2500, [&] {
            distant = std::max(distant, dist(a.m.info(a.foe).tile, at));
            return false;
        });
        if (east)
            check(hit >= 0 && distant >= 2, "Gegner östlich: mindestens 2 Kacheln weg (" + num(distant) + ")");
        else
            check(hit >= 0 && distant == 0, "Gegner westlich: bleibt stehen (" + num(distant) + ")");
        const long long again = a.m.run_until(8000, [&] { return a.m.info(a.me).health < 19; });
        check(again >= 0, "mit voller Ausdauer zweiter Schlag");
    }
}

// AI | Hit and run flieht nicht über Pfeile (Gruntz.exe: Gegnerwege sperren Pfeilkacheln, Maske 0x1C000D83).
GRUNTZ_TEST_DATA(ai_hitandrun_arrows) {
    AiLevel a(game_dir, HitAndRun, 2);
    for (int y = 0; y < a.m.h; ++y)
        if (y != 4) a.m.set(9, y, "ARROW_L");
    a.start();
    a.put_me(7, 4);
    bool arrow = false;
    a.m.run_until(8000, [&] {
        const TilePos t = a.m.info(a.foe).tile;
        arrow |= t.x == 9 && t.y != 4;
        return false;
    });
    check(a.m.info(a.me).health < 20 && !arrow, "zugeschlagen und auf der Flucht keine Pfeilkachel betreten");
}

// AI | Hit and run beginnt mitten im Schritt keinen neuen: sonst bleibt die erste Zielkachel belegt (Level 13 hatte
// denselben Gegner auf fünf Kacheln). Der Spieler greift jede zweite Runde an, damit Schlag und Flucht sich
// überschneiden.
GRUNTZ_TEST_DATA(ai_hitandrun_occupancy) {
    AiLevel a(game_dir, HitAndRun, 2);
    a.start();
    a.put_me(13, 4);
    int most = 0;
    for (int round = 0; round < 60; ++round) {
        const TilePos t = a.m.info(a.foe).tile;
        const bool use_tool = true;
        if (round % 2) a.m.order(a.me, t.x, t.y, use_tool);
        a.m.run_until(700, [&] {
            int tiles = 0;
            for (int y = 0; y < a.m.h; ++y)
                for (int x = 0; x < a.m.w; ++x) tiles += a.m.game.grunt_at(TilePos{x, y}) == a.foe;
            most = std::max(most, tiles);
            return false;
        });
    }
    check(most == 1, "Gegner belegt nie mehr als eine Kachel (" + num(most) + ")");
}

// AI | Defender: jagt nur, solange der Gegner höchstens Alarmweite + 2 vom Posten steht, und kehrt dann zurück.
GRUNTZ_TEST_DATA(ai_defender) {
    AiLevel a(game_dir, Defender, 2);
    a.start();
    a.put_me(7, 4);
    const long long left = a.m.run_until(4000, [&] { return a.m.info(a.foe).tile != (TilePos{10, 4}); });
    check(left >= 0, "Gegner in Reichweite: verlässt den Posten");
    a.put_me(2, 8);
    a.m.run(1000);
    const long long back =
        a.m.run_until(8000, [&] { return a.m.info(a.foe).tile == (TilePos{10, 4}) && a.m.idle(a.foe); });
    check(back >= 0, "Gegner weg: zurück auf den Posten (10,4)");
}

// AI | Post guard: rührt sich nicht und greift nicht an, bis er getroffen wird; dann schlägt er zurück.
GRUNTZ_TEST_DATA(ai_postguard) {
    AiLevel a(game_dir, PostGuard, 2);
    a.start();
    a.put_me(9, 4);
    a.m.run(4000);
    check(a.m.info(a.me).health == 20 && a.m.info(a.foe).tile == (TilePos{10, 4}), "Nachbar wird nicht angegriffen");
    a.m.order(a.me, 10, 4, kUse);
    a.m.run_until(3000, [&] { return a.m.info(a.foe).health < 20; });
    const long long back = a.m.run_until(5000, [&] { return a.m.info(a.me).health < 20; });
    check(back >= 0 && a.m.info(a.foe).tile == (TilePos{10, 4}), "getroffen: schlägt zurück und bleibt auf der Stelle");
}

// Karte 3910 (Gruntz.exe FUN_0045af20): ein getroffener eigener Grunt wehrt sich nur aus dem Stand.
GRUNTZ_TEST_DATA(ai_struck_player_stays) {
    AiLevel distant(game_dir, DumbChaser, 4, "ROCK");
    distant.start();
    distant.put_me(6, 4);
    distant.m.run_until(8000, [&] { return distant.m.idle(distant.me); });
    const int health = distant.m.info(distant.me).health;
    const long long hit = distant.m.run_until(8000, [&] { return distant.m.info(distant.me).health < health; });
    distant.m.run(2000);
    check(hit >= 0 && distant.m.info(distant.me).tile == (TilePos{6, 4}),
          "Angreifer außer Reichweite: läuft nicht hin");

    AiLevel nearby(game_dir, DumbChaser, 4);
    nearby.start();
    nearby.put_me(8, 4);
    const long long back = nearby.m.run_until(10000, [&] { return nearby.m.info(nearby.foe).health < 20; });
    check(back >= 0, "Angreifer daneben: schlägt ohne Befehl zurück");
}

// AI | Object guard: läuft im Uhrzeigersinn um das bewachte Objekt (minX, maxX = Kachel).
GRUNTZ_TEST_DATA(ai_objectguard) {
    AiLevel a(game_dir, ObjectGuard, 2);
    a.foe_object().min_x = 10;
    a.foe_object().max_x = 6;  // bewacht (10,6)
    a.start();
    std::set<int> ring;
    bool strayed = false;
    a.m.run_until(12000, [&] {
        const TilePos p = a.m.info(a.foe).tile;
        if (dist(p, TilePos{10, 6}) == 1)
            ring.insert(p.y * 100 + p.x);
        else if (!ring.empty())
            strayed = true;
        return false;
    });
    check(ring.size() >= 6 && !strayed, "umrundet (10,6) auf " + num(ring.size()) + " Nachbarkacheln");
}

// AI | Gauntletz user: wartet, bis er jemanden spürt, und bricht sich dann durch die Felsen zu ihm (Spielhilfe).
GRUNTZ_TEST_DATA(ai_gauntletz) {
    AiLevel a(game_dir, Gauntletz, 3);
    for (int y = 0; y < 10; ++y) a.m.set(8, y, "ROCK");  // Wand ohne Lücke
    a.start();
    check(a.m.info(a.foe).tool == "GAUNTLETZ", "KI Gauntletz trägt Handschuhe (AI_TOOLS)");
    a.m.run(5000);
    int rocks = 0;
    for (int y = 0; y < 10; ++y) rocks += a.m.tile(8, y) == a.m.tile_id("ROCK");
    check(rocks == 10 && a.m.info(a.foe).tile == (TilePos{10, 4}), "ohne Gegner in Reichweite: Felsen bleiben");
    a.put_me(6, 4);  // 4 Kacheln, innerhalb des Radius 5, hinter der Wand
    const long long t = a.m.run_until(20000, [&] { return a.m.info(a.me).health < 20; });
    check(t >= 0, "bricht durch die Wand und schlägt zu (" + num(t) + ")");
}

// AI | Shovel user: gräbt Erdhügel in Alarmweite + 1 auf.
GRUNTZ_TEST_DATA(ai_shovel) {
    AiLevel a(game_dir, Shovel, 2);
    a.m.set(12, 6, "FHOLE");
    a.start();
    check(a.m.info(a.foe).tool == "SHOVEL", "KI Shovel trägt eine Schaufel (AI_TOOLS)");
    const long long t = a.m.run_until(12000, [&] { return a.m.tile(12, 6) != a.m.tile_id("FHOLE"); });
    check(t >= 0, "Erdhügel aufgegraben");
}

// AI | Tool thief: nimmt dem Gegner das Werkzeug statt nur zu schlagen und lässt es beim Tod fallen.
GRUNTZ_TEST_DATA(ai_toolthief) {
    AiLevel a(game_dir, ToolThief, 2, "", "CLUB");
    a.start();
    a.put_me(7, 4);
    a.m.run_until(6000, [&] { return a.m.info(a.foe).tool == "CLUB"; });
    check(a.m.info(a.foe).tool == "CLUB" && a.m.info(a.me).tool.empty(), "Dieb hat die Keule, Spieler die Hand leer");
    const TilePos at = a.m.info(a.foe).tile;
    a.m.game.set_tile(at, a.m.tile_id("HOLE"));
    a.m.run(100);
    bool dropped = false;
    for (const Game::Item& it : a.m.game.items()) dropped |= it.item == "CLUB" && it.tile == at;
    check(!a.m.info(a.foe).alive && dropped, "Tod: Keule liegt auf seiner Kachel");
}

// AI | Toyer: jagt nur mit Spielzeug und gibt es dem Gegner, der dann spielt.
GRUNTZ_TEST_DATA(ai_toyer) {
    AiLevel none(game_dir, Toyer, 2);
    none.start();
    none.put_me(7, 4);
    none.m.run(4000);
    check(none.m.info(none.foe).tile == (TilePos{10, 4}), "ohne Spielzeug: bleibt stehen");
    AiLevel a(game_dir, Toyer, 2);
    a.foe_object().damage = toy_index("YOYO");
    a.start();
    check(a.m.info(a.foe).toy == "YOYO", "Spielzeug aus damage (TOYS[damage - 23])");
    a.put_me(7, 4);
    bool plays = false;
    a.m.run_until(8000, [&] {
        for (const GruntPose& p : a.m.game.poses())
            if (p.id == a.me && p.action == GruntAction::Play) plays = true;
        return plays;
    });
    check(plays && a.m.info(a.me).health == 20, "Spieler bekommt das Jo-Jo und spielt");
}

namespace {
std::string death_kind(Mini& m, int32_t id) {
    for (const GruntPose& p : m.game.poses())
        if (p.id == id && p.action == GruntAction::Death) return p.death_kind;
    return "";
}
}  // namespace

// AI | Bomber: läuft mit der Bombe (AI_TOOLS) zum Gegner und zündet sie dort (checkTool statt Angriff).
GRUNTZ_TEST_DATA(ai_bomber) {
    AiLevel a(game_dir, 7, 2);
    a.start();
    check(a.m.info(a.foe).tool == "BOMB", "KI Bomber trägt eine Bombe");
    a.put_me(6, 4);  // Radius 2 + 2 = 4, Kreisrand ausgenommen (Exe FUN_004679d0)
    a.m.run(2000);
    check(a.m.info(a.foe).tile == (TilePos{10, 4}), "4 Kacheln gerade: Bomber bleibt stehen");
    a.put_me(7, 4);
    const long long t = a.m.run_until(8000, [&] { return !a.m.info(a.me).alive; });
    check(t >= 0 && death_kind(a.m, a.me) == "EXPLODE" && !a.m.info(a.foe).alive, "Spieler und Bomber explodieren");
}

// AI | Time bomber: legt die Zeitbombe unter den Gegner und geht von einer Zeitbombe neben sich weg.
GRUNTZ_TEST_DATA(ai_timebomber) {
    AiLevel a(game_dir, 12, 2);
    a.start();
    check(a.m.info(a.foe).tool == "TIMEBOMB", "KI TimeBomb trägt Zeitbomben");
    a.put_me(7, 4);
    const long long t = a.m.run_until(12000, [&] { return !a.m.info(a.me).alive; });
    check(t >= 0 && death_kind(a.m, a.me) == "EXPLODE", "Spieler auf der Zeitbombe explodiert (" + num(t) + ")");
    check(a.m.info(a.foe).alive && dist(a.m.info(a.foe).tile, TilePos{7, 4}) >= 2, "Leger ist rechtzeitig weggegangen");
}

// AI | Brick layer: legt Ziegel auf Ziegelboden in Alarmweite + 1 (layBricks, AI_TOOLS BRICK).
GRUNTZ_TEST_DATA(ai_bricklayer) {
    AiLevel a(game_dir, 8, 0);
    a.m.set(11, 5, "METAL_TILE");
    a.start();
    check(a.m.info(a.foe).tool == "BRICK", "KI Brick trägt Ziegel");
    const long long t = a.m.run_until(8000, [&] { return a.m.type(11, 5) == "BRICKZ_N"; });
    check(t >= 0, "Ziegel auf (11,5) gelegt");
}

// AI | Wand user: trägt den Zauberstab (AI_TOOLS), sieht den Gegner in Alarmweite + 2 und greift ihn im Nahkampf an
// (Dizgruntled AttackController.attack: WAND ist kein Fernwerkzeug, Schaden 0 laut GruntInfo.ts).
GRUNTZ_TEST_DATA(ai_wand) {
    AiLevel a(game_dir, 15, 2);
    a.start();
    check(a.m.info(a.foe).tool == "WAND", "KI Wand trägt den Zauberstab");
    a.put_me(6, 4);
    bool attacked = false;
    const long long t = a.m.run_until(8000, [&] {
        attacked |= a.m.info(a.foe).action == GruntAction::Attack;
        return attacked;
    });
    check(t >= 0 && dist(a.m.info(a.foe).tile, a.m.info(a.me).tile) == 1,
          "kommt heran und schlägt zu (" + num(t) + ")");
    check(a.m.info(a.me).health == 20, "Zauberstab macht im Nahkampf keinen Schaden");
}

// AI | Scroll user: ohne eigenes Werkzeug und ohne eigene Regel in Dizgruntled (AIController.think kennt nur die
// gemeinsame Gegnersuche): jagt wie ein Jäger in Alarmweite + 2. Wie das Original die Rolle nutzt, ist nicht belegt.
GRUNTZ_TEST_DATA(ai_scroll) {
    AiLevel a(game_dir, 16, 2);
    a.start();
    a.put_me(5, 4);
    a.m.run(2000);
    check(a.m.info(a.foe).tile == (TilePos{10, 4}), "5 Kacheln weg: bleibt stehen");
    a.put_me(6, 4);
    const long long t = a.m.run_until(8000, [&] { return a.m.info(a.me).health < 20; });
    check(t >= 0, "4 Kacheln: kommt und schlägt zu (" + num(t) + ")");
}
