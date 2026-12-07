// Fernwaffen (progress/features.txt, Bereiche Tools und Combat): Stein, Nerf-Pistole, Gun hat, Schweißer, Bumerang.
// Werte aus Dizgruntled GruntInfo.ts (range, throwDuration, attackDelay, damage), AttackController (useRangedTool,
// spawnProjectile, struckByProjectile, getAlertDistance) und ProjectileController (HIT_DISTANCE 16, returnBoomerang).
#include <algorithm>
#include <map>
#include <set>
#include <string>

#include "check.h"
#include "mini_level.h"
#include "scene/sprite_cache.h"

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

// Geschosse sind zu sehen (Karte 3506): Bild und Schatten aus den Spieldaten, geworfene steigen im Bogen durch fünf
// Höhenstufen, der Bumerang schwebt, am Ende sind die Bilder weg und geworfene zeigen ihren Einschlag über den Grunts.
GRUNTZ_TEST_DATA(tool_projectiles_drawn) {
    for (const std::string tool : {"ROCK", "GUNHAT", "NERFGUN", "WELDER", "BOOMERANG"}) {
        Range r(game_dir, tool, 4);
        SpriteCache sprites(r.m.data);
        r.m.game.take_object_changes();
        r.m.game.take_events();
        r.m.order(r.me, r.foe_at.x, r.foe_at.y, true);

        const std::string dir = "GRUNTZ/IMAGEZ/" + tool + "GRUNT/PROJECTILE/";
        std::set<int32_t> objects, shadows, shown;
        std::set<std::string> levels;
        std::map<int32_t, int32_t> y;  // letzte Höhe je Bild
        int top = 0, unreadable = 0;
        std::string impact;
        bool on_top = false;
        for (int step = 0; step < 400; ++step) {
            r.m.run(Game::kStepMs);
            for (const ObjectChange& c : r.m.game.take_object_changes()) {
                if (c.kind == ObjectChange::Kind::Added && c.image_set.compare(0, dir.size(), dir) == 0) {
                    const SpriteClip* clip = sprites.clip(c.image_set, c.ani, c.color);
                    if (!clip || !clip->complete()) ++unreadable;
                    (c.image_set == dir + "OBJECT" ? objects : shadows).insert(c.item_id);
                    levels.insert(c.ani);
                    shown.insert(c.item_id);
                    y[c.item_id] = c.y;
                } else if (c.kind == ObjectChange::Kind::Moved) {
                    y[c.item_id] = c.y;
                } else if (c.kind == ObjectChange::Kind::Removed) {
                    shown.erase(c.item_id);
                }
            }
            // Je Schritt höchstens ein Geschoss: Abstand zwischen Schatten und Bild darüber.
            int32_t object_y = 0, shadow_y = 0;
            for (int32_t id : shown) (objects.count(id) ? object_y : shadow_y) = y[id];
            if (shown.size() == 2) top = (std::max)(top, int(shadow_y - object_y));
            for (const GameEvent& e : r.m.game.take_events())
                if (e.kind == GameEventKind::Animation &&
                    e.animation.find(tool + "GRUNT/PROJECTILE") != std::string::npos) {
                    impact = e.animation;
                    on_top = e.on_top;
                    const SpriteClip* clip = sprites.clip(e.images, e.animation + ".ANI");
                    if (!clip || !clip->first()) ++unreadable;
                }
        }
        check(!objects.empty() && !shadows.empty() && unreadable == 0,
              tool + ": Geschoss und Schatten sind lesbar (" + num(unreadable) + ")");
        check(shown.empty(), tool + ": am Ende ist nichts mehr in der Luft");
        if (tool == "BOOMERANG") {
            check(top == 10 && levels.size() == 1 && impact.empty(),
                  tool + ": 10 px über dem Schatten (" + num(top) + ")");
        } else {
            check(top == 60 && levels.size() == 5,
                  tool + ": Bogen mit fünf Höhenstufen (" + num(top) + ", " + num(int(levels.size())) + ")");
            check(impact == "GRUNTZ/ANIZ/" + tool + "GRUNT/PROJECTILEIMPACT" && on_top,
                  std::string(tool).append(": Einschlag ").append(impact));
        }
    }

    // Ins Leere geworfen, unter dem Ziel ein Loch: das Geschoss versinkt.
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4, "ROCK");
    m.start();
    const int32_t me = m.ready(2, 4);
    m.game.set_tile(TilePos{6, 4}, m.tile_id("HOLE"));
    m.game.take_events();
    m.order(me, 6, 4, true);
    m.run(2000);
    bool fell = false;
    for (const GameEvent& e : m.game.take_events()) fell |= e.animation == "GRUNTZ/ANIZ/ROCKGRUNT/PROJECTILEFALL";
    check(fell, "Stein ins Loch: PROJECTILEFALL");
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

// Hilfebuch Level 29 (Karte 3584): der Ball stößt auch einen Grunt, den ein Pfeil gerade schiebt, vom Pfeil aus. Ein
// gewöhnlicher Schritt wird nicht unterbrochen (nicht belegt, dass das Original dort stößt).
GRUNTZ_TEST_DATA(tool_nerfgun_knocks_moving_grunt) {
    for (const bool arrow : {false, true}) {
        Mini m(game_dir, 16, 10);
        if (arrow) m.level.planes[0].tiles[size_t(4 * m.w + 7)] = 206;  // Pfeil nach unten
        m.grunt(2, 4, "NERFGUN");
        m.grunt(7, 3, "");
        m.start();
        const int32_t me = m.ready(2, 4), walker = m.ready(7, 3);
        check(m.order(me, 7, 4, true), "Schuss auf die leere Kachel angenommen");
        // Einschlag 1850 ms nach dem Befehl. Ohne Pfeil ist der Läufer dann zu drei Vierteln auf (7,4), mit Pfeil
        // schiebt der ihn seit einer Viertelkachel weiter.
        const int rate = tool_info("").rate;
        m.run(uint32_t(1850 - (arrow ? rate * 5 / 4 : rate * 3 / 4)));
        check(m.order(walker, 7, 4), "Läufer geht in die Bahn");
        // Mit Pfeil landet er jenseits und bleibt dort, ohne Pfeil kommt er an seinem Ziel an.
        const bool knocked = m.run_until(1500, [&] { return m.info(walker).tile == (TilePos{8, 4}); }) >= 0;
        m.run(3000);
        const GruntInfo i = m.info(walker);
        // Ohne Pfeil sagt der Test nur, dass der Treffer zählt und der Läufer an seinem Ziel ankommt.
        check((!arrow || knocked) && i.health == 19 && i.tile == (arrow ? TilePos{8, 4} : TilePos{7, 4}),
              std::string(arrow ? "vom Pfeil aus weggestoßen" : "mitten im Schritt getroffen, Ziel erreicht") +
                  " (am Ende " + num(i.tile.x) + "," + num(i.tile.y) + ", Leben " + num(i.health) + ")");
    }
}
