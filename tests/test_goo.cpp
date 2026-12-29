// Grunt-Pfützen, Goober, Kochen und Erschaffungspunkt (Karten 3261, 3257, 3259). Regeln nach Dizgruntled
// DeathController.goo/spawnPuddle, GruntPuddleController, ToolController.useGoober/startSuck/finishSuck/cookGrunt,
// InputController.dropGrunt und AIController.suckGoo.
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "anim/object_anim.h"
#include "assets/rez_archive.h"
#include "assets/world.h"
#include "check.h"
#include "game/items.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

bool has_puddle(Game& g, TilePos p) {
    for (const TilePos& t : g.puddles())
        if (t == p) return true;
    return false;
}

// Goober bei (2,4), vier Pfützen rund um (3,4). Saugt alle auf; liefert die Zeit vom Befehl bis zur leeren ersten
// Pfütze (oder -1).
long long suck_four(Mini& m, int32_t g) {
    const TilePos ring[] = {{4, 4}, {4, 3}, {4, 5}, {3, 5}};
    long long first = -1;
    m.walk(g, 3, 4);
    for (const TilePos& p : ring) {
        m.run_until(5000, [&] { return m.info(g).stamina == 20 && !m.info(g).busy; });
        m.order(g, p.x, p.y, kUse);
        const long long t = m.run_until(8000, [&] { return !has_puddle(m.game, p); });
        if (first < 0) first = t;
    }
    return first;
}

Mini& goober_level(Mini& m) {
    m.grunt(2, 4, "GOOBER");
    for (TilePos p : {TilePos{4, 4}, TilePos{4, 3}, TilePos{4, 5}, TilePos{3, 5}}) m.add("GruntPuddle", p.x, p.y);
    return m;
}

// The goober grunt of `team` sucks 24 puddles: five cooked grunts and a full well behind them. Then one grunt is
// dropped, so the waiting well has a free oven.
void drop_with_full_well(const std::string& game_dir, int team) {
    Mini m(game_dir, 16, 12);
    m.grunt(2, 2, "GOOBER", team);
    m.grunt(14, 10, "", 1 - team);  // the other side, so the level is not decided
    std::vector<TilePos> puddles;
    for (int y = 4; y <= 6; ++y)
        for (int x = 3; x <= 10; ++x) puddles.push_back({x, y});
    for (const TilePos& p : puddles) m.add("GruntPuddle", p.x, p.y);
    m.add("GruntCreationPoint", 13, 2).points = team;
    m.start();
    m.game.set_local_team(team);
    const int32_t g = m.ready(2, 2);
    for (const TilePos& p : puddles) {
        m.run_until(5000, [&] { return m.info(g).stamina == 20 && !m.info(g).busy; });
        if (m.info(g).tile == p) m.walk(g, p.x, 2);  // the straw does not work on the grunt's own tile
        m.order(g, p.x, p.y, kUse);
        m.run_until(20000, [&] { return !has_puddle(m.game, p); });
    }
    m.run(2 * 5000);
    const std::string who = "team " + std::to_string(team);
    check(m.game.puddles().empty(), who + ": all puddles sucked up");
    check(m.game.cooked_grunts() == Game::kOvens && m.game.goo() == 4,
          who + ": five ovens and the well are full (" + num(m.game.cooked_grunts()) + ", " + num(m.game.goo()) + ")");
    check(m.game.drop_cooked_grunt(TilePos{13, 2}) != 0, who + ": drops a cooked grunt");
    check(m.game.cooked_grunts() == Game::kOvens - 1, who + ": one oven is free");
    m.run(5000 + 100);
    check(m.game.cooked_grunts() == Game::kOvens,
          who + ": the waiting well cooks in the free oven (" + num(m.game.cooked_grunts()) + ")");
}

}  // namespace

// Objects | Grunt puddles: Glibber-Tod hinterlässt eine Pfütze in der Farbe des Grunts; wird die Kachel zu einem
// Loch, verschwindet sie.
GRUNTZ_TEST_DATA(feature_grunt_puddles) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    m.icon(3, 4, "GAME_INGAMEICONZ_POWERUPZ_DEATHTOUCH");
    m.grunt(5, 4, "", 1);
    m.start();
    const int32_t foe = m.game.grunt_at(TilePos{5, 4});
    const int32_t me = m.ready(2, 4);
    m.walk(me, 3, 4);
    m.order(me, 5, 4, kUse);
    const long long t = m.run_until(10000, [&] { return has_puddle(m.game, TilePos{5, 4}); });
    GruntInfo dead;
    check(t >= 0 && (!m.game.grunt(foe, dead) || !dead.alive),
          "Gegner stirbt am Todesgriff, auf (5,4) liegt eine Pfütze (" + num(t) + ")");
    m.game.set_tile(TilePos{5, 4}, m.tile_id("HOLE"));
    check(!has_puddle(m.game, TilePos{5, 4}), "Kachel wird Loch: Pfütze weg");
}

// Tools | Goober straw: saugt eine Pfütze in 800 + 3300 ms auf, vier Pfützen kochen in 5000 ms einen Grunt.
GRUNTZ_TEST_DATA(tool_goober) {
    Mini m(game_dir, 16, 10);
    goober_level(m).start();
    const int32_t g = m.ready(2, 4);
    check(m.game.puddles().size() == 4, "vier Pfützen aus dem Level");
    const long long first = suck_four(m, g);
    check(first >= 4090 && first <= 4110, "erste Pfütze nach 4100 ms leer (" + num(first) + ")");
    check(m.game.puddles().empty(), "alle vier aufgesaugt");
    check(m.game.cooked_grunts() == 0, "gleich danach ist noch nichts gekocht");
    const long long cooked = m.run_until(6000, [&] { return m.game.cooked_grunts() == 1; });
    check(cooked >= 0 && m.event(GameEventKind::Sound, "COOKINGCOMPLETE"),
          "nach dem Kochen: ein Grunt im Ofen (" + num(cooked) + ")");
}

// Objects | Grunt creation point: ein gekochter Grunt fällt auf den eigenen Erschaffungspunkt (Eintritt DROP,
// 1840 ms) und ist danach bereit; anderswo geht es nicht.
GRUNTZ_TEST_DATA(feature_creation_point) {
    Mini m(game_dir, 16, 10);
    goober_level(m);
    m.add("GruntCreationPoint", 8, 7).points = 0;
    m.start();
    const int32_t g = m.ready(2, 4);
    suck_four(m, g);
    m.run_until(6000, [&] { return m.game.cooked_grunts() == 1; });
    check(m.game.drop_cooked_grunt(TilePos{9, 7}) == 0, "neben dem Erschaffungspunkt: kein Abwurf");
    const int32_t fresh = m.game.drop_cooked_grunt(TilePos{8, 7});
    check(fresh != 0 && m.game.cooked_grunts() == 0, "auf dem Erschaffungspunkt: neuer Grunt, Ofen leer");
    check(m.info(fresh).action == GruntAction::Entrance && m.info(fresh).team == 0, "fällt als eigener Grunt herein");
    const long long ready = m.run_until(3000, [&] { return !m.info(fresh).busy; });
    check(ready >= 1830 && ready <= 1850, "nach 1840 ms bereit (" + num(ready) + ")");
}

// A full well has waited for the free oven, for every team and not only for team 0.
GRUNTZ_TEST_DATA(feature_full_well_cooks_after_drop) {
    drop_with_full_well(game_dir, 0);
    drop_with_full_well(game_dir, 1);
}

// Objects | Rolling balls: während des Abwurfs trifft die Kugel nicht (Gruntz.exe: Auftritt-Beginn 0x467AA0 setzt
// Grunt+0x1FC auf 0, Ende 0x467E50 auf 1, die Treffersuche 0x475B30 der Kugel überspringt 0), danach schon.
GRUNTZ_TEST_DATA(feature_ball_spares_drop) {
    Mini m(game_dir, 16, 10);
    goober_level(m);
    m.add("GruntCreationPoint", 8, 7).points = 0;
    std::vector<int32_t>& tiles = m.level.planes[0].tiles;
    tiles[size_t(5 * m.w + 8)] = 206;           // Pfeil nach Süden (TileRules::arrow_direction)
    tiles[size_t(9 * m.w + 8)] = 205;           // Pfeil nach Norden
    WwdObject& b = m.add("RollingBall", 8, 5);  // pendelt in Spalte 8, alle 1200 ms über den Erschaffungspunkt
    b.image_set = "LEVEL_ROLLINGBALL_SOUTH";
    b.speed = 300;
    m.start();
    const int32_t g = m.ready(2, 4);
    suck_four(m, g);
    m.run_until(6000, [&] { return m.game.cooked_grunts() == 1; });
    const int32_t fresh = m.game.drop_cooked_grunt(TilePos{8, 7});
    check(fresh != 0, "abgesetzt");
    check(m.run_until(1800, [&] { return m.game.fallen(fresh); }) < 0, "während des Abwurfs rollt die Kugel durch");
    check(m.run_until(1300, [&] { return m.game.fallen(fresh); }) >= 0, "danach zerquetscht sie ihn");
}

// AI | Goober: saugt eine Pfütze in Alarmweite + 1 auf.
GRUNTZ_TEST_DATA(ai_goober) {
    Mini m(game_dir, 18, 10);
    m.grunt(2, 8);
    m.grunt(10, 4, "", 1);
    m.objects().back().points = 10;  // data.ts AI: Goober
    m.objects().back().direction = 2;
    m.add("GruntPuddle", 13, 4);
    m.start();
    int32_t foe = 0;
    for (int32_t id = 1; id < 10 && !foe; ++id) {
        GruntInfo i;
        if (m.game.grunt(id, i) && i.team == 1) foe = id;
    }
    check(m.info(foe).tool == "GOOBER", "KI Goober trägt den Strohhalm (AI_TOOLS)");
    const long long t = m.run_until(15000, [&] { return m.game.puddles().empty(); });
    check(t >= 0, "Pfütze 3 Kacheln weg aufgesaugt (" + num(t) + ")");
}

// Farbe der Pfützen im Level wie im Original (Karte 3521): Feld score, Farbreihenfolge der Exe. LEVEL15 hat eine
// violette (4) und eine dunkelblaue (8), LEVEL9 eine dunkelrote (11), pinke (12) und schwarze (7).
GRUNTZ_TEST_DATA(level_puddle_colors) {
    const GameData data(game_dir);
    for (const auto& want : {std::make_pair(15, std::string("PURPLE DKBLUE HOTPINK BLUE ")),
                             std::make_pair(9, std::string("BLUE RED BLUE DKRED PINK BLACK "))}) {
        const WwdLevel level = WwdLevel::decode(data.load("AREA" + std::to_string((want.first - 1) / 4 + 1) +
                                                          "/WORLDZ/LEVEL" + std::to_string(want.first) + ".WWD"));
        std::string got;
        bool palettes = true;
        for (const WwdObject& o : level.main_plane().objects) {
            if (o.logic != "GruntPuddle") continue;
            const std::vector<ObjectVisual> v = describe_object(level, o);
            got += (v.empty() ? std::string("?") : v.front().color) + " ";
        }
        for (int i = 0; i < 17; ++i)
            palettes = palettes && data.find("GRUNTZ/PALETTEZ/" + std::string(palette_color_name(i)) + "TOOL.PAL");
        check(got == want.second, "LEVEL" + std::to_string(want.first) + " Pfützen " + got);
        check(palettes && std::string(palette_color_name(17)).empty(), "alle 17 Farben haben eine Palette");
    }
}

// Pfützen, Pickups, Hilfebücher und Wurmlöcher stehen im Original auf der Kachelmitte, Fortfahnen dort, wo das WWD
// sie nennt (Karte 3529). LEVEL15: die dunkelblaue Pfütze liegt im WWD bei (245, 325), das Original zeichnet sie bei
// (240, 336), die violette bei (112, 400) statt (107, 396).
GRUNTZ_TEST_DATA(level_objects_on_tile_center) {
    const GameData data(game_dir);
    const WwdLevel level = WwdLevel::decode(data.load("AREA4/WORLDZ/LEVEL15.WWD"));
    std::string puddles;
    for (const WwdObject& o : level.main_plane().objects) {
        if (o.logic != "GruntPuddle") continue;
        const std::vector<ObjectVisual> v = describe_object(level, o);
        if (!v.empty()) puddles += std::to_string(o.x + v[0].dx) + "," + std::to_string(o.y + v[0].dy) + " ";
    }
    check(puddles == "112,400 240,336 240,560 432,688 ", "LEVEL15: Pfützen auf Kachelmitten, " + puddles);

    std::map<std::string, size_t> seen, off;
    for (const RezEntry& e : data.rez().entries()) {
        if (e.name.size() < 4 || e.name.compare(e.name.size() - 4, 4, ".WWD") != 0) continue;
        const WwdLevel w = WwdLevel::decode(data.rez().data(e));
        for (const WwdObject& o : w.main_plane().objects) {
            const bool snaps = o.logic == "GruntPuddle" || o.logic == "InGameIcon" || o.logic == "InGameText" ||
                               o.logic == "Teleporter";
            if (!snaps && o.logic != "FortressFlag") continue;
            for (const ObjectVisual& v : describe_object(w, o)) {
                ++seen[o.logic];
                const bool centered = (o.x + v.dx) % 32 == 16 && (o.y + v.dy) % 32 == 16;
                if (snaps ? !centered : (v.dx != 0 || v.dy != 0)) ++off[o.logic];
            }
        }
    }
    check(seen.size() == 5, "alle fünf Arten kommen in den Leveln vor");
    check(off.empty(), "vier Arten auf der Kachelmitte, Fortfahnen wie im WWD");
}

// Das Fort steht im Original auf der Kachelmitte, im WWD daneben: TRAINING4 2 Pixel, LEVEL1 13 Pixel (Karte 3521).
GRUNTZ_TEST_DATA(level_fort_position) {
    const GameData data(game_dir);
    const WwdLevel level = WwdLevel::decode(data.load("AREA1/WORLDZ/TRAINING4.WWD"));
    size_t forts = 0;
    for (const WwdObject& o : level.main_plane().objects) {
        if (o.logic != "ExitTrigger") continue;
        ++forts;
        const std::vector<ObjectVisual> v = describe_object(level, o);
        check(!v.empty() && o.y % 32 == 14 && v.front().dy == 2 && v.front().dx == 0, "Fort auf der Kachelmitte");
    }
    check(forts == 1, "ein Fort in TRAINING4");
    const WwdLevel first = WwdLevel::decode(data.load("AREA1/WORLDZ/LEVEL1.WWD"));
    for (const WwdObject& o : first.main_plane().objects) {
        if (o.logic != "ExitTrigger") continue;
        const std::vector<ObjectVisual> v = describe_object(first, o);
        check(!v.empty() && o.y % 32 == 3 && v.front().dy == 13 && v.front().dx == -2, "LEVEL1: Fort 13 Pixel tiefer");
    }
}

// Karte 3897 (Level 25 und 28): ein Gegenstand auf einer Bröckelkachel wird aufgehoben, bevor sie bricht.
GRUNTZ_TEST_DATA(feature_pickup_before_crumble) {
    Mini m(game_dir, 14, 10);
    m.set(5, 4, "CRUMBLE");
    m.grunt(4, 4, "");
    m.icon(5, 4, "GAME_INGAMEICONZ_TOOLZ_GAUNTLETZ");
    m.start();
    const int32_t id = m.ready(4, 4);
    check(m.order(id, 5, 4), "Befehl auf den Gegenstand angenommen");
    m.run(uint32_t(tool_info("").rate + 1100));  // länger als die Bröckelzeit, kürzer als das Aufheben
    check(m.info(id).alive && m.game.tile({5, 4}) == m.tile_id("CRUMBLE"), "die Kachel hält während des Aufhebens");
    m.run(600);
    check(!m.info(id).tool.empty() && m.order(id, 4, 4), "aufgehoben, der Grunt geht zurück (" + m.info(id).tool + ")");
    m.run(1500);
    check(m.info(id).alive && m.game.tile({5, 4}) != m.tile_id("CRUMBLE"), "danach bricht die Kachel");
}

// Gruntz.exe FUN_004996E0: liegende Gegenstände hebt in Questz nur das eigene Team auf (Level 29: sonst nimmt ein
// Gegner den Todeshauch weg).
GRUNTZ_TEST_DATA(feature_enemy_leaves_items) {
    Mini m(game_dir, 14, 10);
    m.grunt(4, 4, "", 1);
    m.grunt(1, 1, "");
    m.icon(5, 4, "GAME_INGAMEICONZ_TOOLZ_GAUNTLETZ");
    m.start();
    const int32_t id = m.ready(4, 4);
    check(m.game.place_grunt(id, {5, 4}, kArrive), "Gegner auf den Gegenstand gestellt");
    m.run(2000);
    check(m.info(id).tool.empty() && m.info(id).alive, "der Gegner steht darauf, ohne aufzuheben");
    const int32_t own = m.ready(1, 1);
    check(m.game.place_grunt(id, {7, 4}, kArrive) && m.game.place_grunt(own, {5, 4}, kArrive),
          "eigener Grunt an dieselbe Stelle");
    m.run(2000);
    check(m.info(own).tool == "GAUNTLETZ", "der eigene Grunt hebt auf");
}
