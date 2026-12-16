// Spiellogik (engine/game) gegen die echten Level aus GRUNTZ.REZ und GRUNTZ.ZZZ.
// Kachelzuordnung, Objekte, Wegsuche, Aufheben, Werkzeuge, Schalter, Tod und Ausgang an LEVEL1.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>

#include "assets/rez_archive.h"
#include "assets/world.h"
#include "check.h"
#include "game/game.h"
#include "game/items.h"
#include "game/tile_rules.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

template <class T>
std::string num(T v) {
    return std::to_string(v);
}

bool ends_with(const std::string& s, const char* suffix) {
    const std::string x(suffix);
    return s.size() >= x.size() && s.compare(s.size() - x.size(), x.size(), x) == 0;
}

std::string pos(TilePos p) {
    return "(" + num(p.x) + "," + num(p.y) + ")";
}

bool starts_with_warp(const std::string& tool) {
    return tool.compare(0, 10, "WARPSTONEZ") == 0;
}

// Alle Level: Pfad und Inhalt (Patch vor REZ, wie GameData::find).
std::vector<std::pair<std::string, WwdLevel>> all_levels(const GameData& data) {
    std::vector<std::pair<std::string, WwdLevel>> out;
    for (const RezEntry& e : data.rez().entries()) {
        if (!ends_with(e.name, ".WWD")) continue;
        out.emplace_back(e.path, WwdLevel::decode(data.data(*data.find(e.path))));
    }
    return out;
}

// Läuft, bis cond() gilt oder max_ms vergangen sind. Liefert die vergangene Zeit oder -1.
template <class F>
long long run_until(Game& g, uint32_t max_ms, F cond) {
    for (uint32_t t = 0; t <= max_ms; t += Game::kStepMs) {
        if (cond()) return t;
        g.tick(Game::kStepMs);
    }
    return cond() ? static_cast<long long>(max_ms) : -1;  // ohne Cast wird -1 zu 4294967295
}

int32_t px(int32_t tile) {
    return tile_center(tile);
}

struct Level1 {
    GameData data;
    WwdLevel level;
    Game game;
    explicit Level1(const std::string& dir) : data(dir), level(WwdLevel::decode(data.load("AREA1/WORLDZ/LEVEL1.WWD"))) {
        game.load(data, level);
    }
    // Startgrunt des Spielers bei (15,14), nach dem Eintritt bereit.
    int32_t ready_player() {
        const int32_t id = game.grunt_at(TilePos{15, 14});
        run_until(game, 10000, [&] {
            GruntInfo i;
            return game.grunt(id, i) && !i.busy;
        });
        return id;
    }
    bool walk(int32_t id, TilePos to, uint32_t max_ms = 60000, bool use = false) {
        game.select(id);
        const bool ok = use ? game.command_use(px(to.x), px(to.y)) : game.command_move(px(to.x), px(to.y));
        if (!ok) return false;
        return run_until(game, max_ms, [&] {
                   GruntInfo i;
                   return !game.grunt(id, i) || !i.busy;
               }) >= 0;
    }
};

}  // namespace

GRUNTZ_TEST(tile_rules_tables) {
    const TileRules a1(1), a2(2), a5(5);
    check(a1.type_name(1) == "DEF" && a1.type_name(157) == "WATER" && a1.type_name(199) == "BLIP",
          "Kachel 1 DEF, 157 WATER, 199 BLIP");
    check(a1.has(157, kTraitWater) && !a1.has(157, kTraitNogo), "Wasser: water, nicht nogo");
    check(a1.has(58, kTraitSolid) && a1.has(58, kTraitNogo), "Hügel 58 (HILL_R): solid und nogo");
    check(a1.has(191, kTraitPain) && a1.has(196, kTraitHole) && a1.has(195, kTraitDig),
          "191 Stacheln, 196 Loch, 195 Erdhügel grabbar");
    check(a1.type_name(117) == "DEATH" && a5.type_name(117) == "DEATH_R_Y",
          "Kachel 117 hängt vom Gebiet ab (DEATH / DEATH_R_Y)");
    check(a2.type_name(267) == "HOLE" && a1.type_name(267) == "ALT", "Kachel 267: Loch nur in Gebiet 2");
    check(a1.type_name(-1) == "DEATH" && a1.has(100001, kTraitDeath),
          "-1 und Nummern über 100000 gelten als Tod (Dizgruntled)");
    TileToggleEffect fx;
    check(a1.toggled(258, &fx) == 257 && fx.sound == "AREA1/SOUNDZ/WATERBRIDGEMOVE",
          "Brücke 258 (unten) -> 257 (oben) mit Ton aus AREA1");
    check(a1.toggled(78) == 1 && a1.toggled(82) == 9, "Fels -> DEF (1), Fels auf ALT -> ALT (9)");
    check(a1.toggled(195) == 196 && a1.toggled(196) == 195, "Erdhügel und Loch wechseln");
    check(a1.toggled(225) == 226 && a1.toggled(226) == 225, "Schalter 225 <-> 226");
    check(a1.toggled(1) == 1 && !a1.can_toggle(1), "DEF schaltet nicht");
    check(a1.first_tile_of("METAL_TILE") == 301 && a1.first_tile_of("BRICKZ_N") == 303, "METAL_TILE 301, BRICKZ_N 303");
    Facing f = Facing::South;
    check(TileRules::arrow_direction(207, f) && f == Facing::West && TileRules::arrow_direction(208, f) &&
              f == Facing::East && !TileRules::arrow_direction(209, f),
          "Pfeile 207 West, 208 Ost, 209 schiebt nicht");
    check(a1.type_name(206) == "ARROW_B" && a1.type_name(207) == "ARROW_L" && a1.type_name(208) == "ARROW_R",
          "Namen 206 bis 208 passen zur Schubrichtung");
    check(pickup_item(5) == "GAUNTLETZ" && pickup_item(80) == "COIN" && pickup_item(51) == "HEALTH1" &&
              pickup_item(13) == "SHOVEL",
          "Pickup-Nummern 5, 80, 51, 13");
    check(pickup_item_from_image("GAME_INGAMEICONZ_TOOLZ_GAUNTLETZ") == "GAUNTLETZ" &&
              pickup_item_from_image("GAME_INGAMEICONZ_TOYZ_BEACHBALLZ") == "BEACHBALL" &&
              pickup_item_from_image("GAME_INGAMEICONZ_TOOLZ_WARPSTONEZ1") == "WARPSTONEZ1" &&
              pickup_item_from_image("GAME_INGAMEICONZ_SECRETW") == "SECRETW",
          "Gegenstand aus Bildverweis");
}

// Prüft die Zuordnung Kachelnummer -> Typ an allen Leveln: keine unbekannten Nummern auf der Hauptebene,
// Pfeile schieben nicht in Wände, Schalter liegen auf Schalterkacheln, Startpunkte auf begehbaren Kacheln.
GRUNTZ_TEST_DATA(tile_rules_match_levels) {
    const GameData data(game_dir);
    size_t death_numbers = 0;
    std::map<int, size_t> death_by_area;
    size_t levels = 0, area_ok = 0, unknown = 0, total = 0, arrows = 0, bad_arrows = 0, name_arrows_bad = 0;
    size_t switches = 0, bad_switches = 0, covered_switches = 0, starts = 0, bad_starts = 0, triggers = 0,
           bad_triggers = 0;
    size_t icons = 0, bad_icons = 0, covered = 0, bad_covered = 0;
    std::map<int32_t, size_t> unknown_tiles;
    std::string first_bad;
    for (const auto& lv : all_levels(data)) {
        const WwdLevel& w = lv.second;
        ++levels;
        const int area = level_area_number(w);
        const size_t p = lv.first.find("AREA");
        if (p == std::string::npos || lv.first[p + 4] - '0' == area) ++area_ok;
        const TileRules rules(area);
        const WwdPlane& plane = w.main_plane();
        auto at = [&](int x, int y) {
            return x < 0 || y < 0 || x >= plane.tiles_x || y >= plane.tiles_y ? -2 : plane.tile(x, y);
        };
        for (int y = 0; y < plane.tiles_y; ++y)
            for (int x = 0; x < plane.tiles_x; ++x) {
                const int32_t t = plane.tile(x, y);
                ++total;
                if (t < 0 || t > 100000) {
                    ++death_numbers;
                    ++death_by_area[area];
                }
                const std::string& name = rules.type_name(t);
                if (name.empty() || name == "INVALID") {
                    ++unknown;
                    ++unknown_tiles[t];
                }
                // Pfeil schiebt nie in eine feste Wand oder über den Rand. Pyramiden und Felsen davor sind
                // erlaubt (schalten um oder brechen). Gegenprobe: Richtung nach den Typnamen aus TileTypes.ts
                // (205 ARROW_T, 206 ARROW_R, 207 ARROW_B, 208 ARROW_L) müsste viel öfter in Wände schieben.
                static const int d[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
                Facing f = Facing::South;
                if (TileRules::arrow_direction(t, f)) {
                    ++arrows;
                    const int32_t n = at(x + d[int(f)][0], y + d[int(f)][1]);
                    if (n == -2 || (rules.has(n, kTraitSolid | kTraitNogo) && !rules.can_toggle(n))) {
                        ++bad_arrows;
                        if (first_bad.empty())
                            first_bad = lv.first + " Pfeil " + num(t) + " bei " + num(x) + "," + num(y);
                    }
                }
                if (t >= 205 && t <= 208) {
                    static const Facing by_name[4] = {Facing::North, Facing::East, Facing::South, Facing::West};
                    const Facing g = by_name[t - 205];
                    const int32_t n = at(x + d[int(g)][0], y + d[int(g)][1]);
                    if (n == -2 || (rules.has(n, kTraitSolid | kTraitNogo) && !rules.can_toggle(n))) ++name_arrows_bad;
                }
            }
        // Verdeckte Schalter: unter Fels oder Erdhügel liegt ein CoveredPowerup, dessen smarts die Schalterkachel
        // ist; unter einem Riesenfelsen steht sie in dessen Kachelliste (move/hit/attack_rect).
        auto covered_switch = [&](const WwdObject& s) {
            const int sx = s.x / 32, sy = s.y / 32;
            for (const WwdObject& c : plane.objects) {
                const int cx = c.x / 32, cy = c.y / 32;
                if (c.logic == "CoveredPowerup" && cx == sx && cy == sy && rules.has(c.smarts, kTraitSwitch))
                    return true;
                if (c.logic == "GiantRock" && std::abs(cx - sx) <= 1 && std::abs(cy - sy) <= 1) {
                    const int k = (sy - cy + 1) * 3 + (sx - cx + 1);
                    const WwdRect* rc[3] = {&c.move_rect, &c.hit_rect, &c.attack_rect};
                    const int32_t v[3] = {rc[k / 3]->left, rc[k / 3]->top, rc[k / 3]->right};
                    if (rules.has(v[k % 3], kTraitSwitch)) return true;
                }
            }
            return false;
        };
        for (const WwdObject& o : plane.objects) {
            const int32_t t = at(o.x / 32, o.y / 32);
            const uint64_t tr = rules.traits(t);
            if (o.logic == "TileTriggerSwitch") {
                ++switches;
                if (!(tr & (kTraitSwitch | kTraitLowSwitch))) {
                    if (covered_switch(o))
                        ++covered_switches;
                    else
                        ++bad_switches;
                }
            } else if (o.logic == "GruntStartingPoint") {
                ++starts;
                if (tr & (kTraitSolid | kTraitNogo | kTraitDeath | kTraitHole)) ++bad_starts;
            } else if (o.logic == "TileTrigger") {
                ++triggers;
                if (!rules.can_toggle(t)) ++bad_triggers;
            } else if (o.logic == "InGameIcon") {
                ++icons;
                if (tr & (kTraitSolid | kTraitNogo)) ++bad_icons;
            } else if (o.logic == "CoveredPowerup") {
                ++covered;
                if (!(tr & (kTraitBreak | kTraitDig | kTraitBrickz)) && !rules.can_toggle(t)) {
                    ++bad_covered;
                    if (first_bad.empty()) first_bad = lv.first + " CoveredPowerup auf " + rules.type_name(t);
                }
            }
        }
    }
    std::string list;
    for (const auto& kv : unknown_tiles) list += " " + num(kv.first) + "x" + num(kv.second);
    std::printf("     %zu Level, %zu Kacheln, INVALID/unbekannt %zu:%s\n", levels, total, unknown, list.c_str());
    std::printf(
        "     Pfeile %zu (nach Typnamen schlecht: %zu), Schalter %zu (verdeckt %zu), Startpunkte %zu, TileTrigger %zu, "
        "InGameIcon %zu, CoveredPowerup %zu %s\n",
        arrows, name_arrows_bad, switches, covered_switches, starts, triggers, icons, covered, first_bad.c_str());
    check(levels == 54, "54 Level aus GRUNTZ.REZ (Patch überlagert)");
    check(area_ok == levels, "Gebietsnummer aus dem WWD-Kopf passt zum Verzeichnis AREAn");
    // Dizgruntled führt 85..96 als INVALID (ohne Merkmale = begehbar). Benutzt werden davon nur 91..95: Bodenkacheln
    // in Gebiet 5 und 6 und in den Mehrspieler-Leveln (Teppichränder, blaue Fliesen; Bilder angesehen).
    bool only_floor = true;
    for (const auto& kv : unknown_tiles)
        if (kv.first < 91 || kv.first > 95) only_floor = false;
    std::string dlist;
    for (const auto& kv : death_by_area) dlist += " Gebiet " + num(kv.first) + ": " + num(kv.second);
    std::printf("     leere Kacheln (-1, zählen als Tod):%s\n", dlist.c_str());
    // Leere Kacheln gelten in Dizgruntled als DEATH. Sie kommen nur in Gebieten vor, deren Todesart FALL ist
    // (Abgrund), das stützt die Deutung.
    bool only_fall = !death_by_area.empty();
    for (const auto& kv : death_by_area)
        if (std::string(TileRules(kv.first).area_info().death) != "FALL") only_fall = false;
    check(only_fall, "leere Kacheln (-1) nur in Gebieten mit Todesart FALL:" + dlist);
    check(only_floor, "Kacheln ohne Typ sind nur 91..95 (Boden, begehbar): " + num(unknown) + " Stück");
    check(arrows > 2000 && bad_arrows <= 2, "Pfeile 201..208 schieben fast nie in feste Wände: " + num(bad_arrows) +
                                                " von " + num(arrows) + " (Typnamen-Richtung: " + num(name_arrows_bad) +
                                                ")");
    check(name_arrows_bad > 100 * bad_arrows, "Gegenprobe: Richtung nach Typnamen passt nicht zu den Leveln");
    check(switches > 0 && bad_switches == 0, "alle " + num(switches) +
                                                 " TileTriggerSwitch auf Schalterkacheln oder verdeckt (" +
                                                 num(covered_switches) + ")");
    check(starts > 0 && bad_starts == 0, "alle " + num(starts) + " Startpunkte auf betretbaren Kacheln");
    check(triggers > 0 && bad_triggers <= 1, "TileTrigger auf umschaltbaren Kacheln: " + num(bad_triggers) +
                                                 " Ausnahme von " + num(triggers) + " (LEVEL24 bei 55,7 auf DEF)");
    check(icons > 0 && bad_icons == 0, "alle " + num(icons) + " InGameIcon auf betretbaren Kacheln");
    check(covered > 0 && bad_covered == 0,
          "alle " + num(covered) + " CoveredPowerup unter brechbarer/grabbarer Kachel");
}

GRUNTZ_TEST_DATA(game_loads_all_levels) {
    const GameData data(game_dir);
    size_t ok = 0, grunts = 0, players = 0;
    std::string err;
    for (const auto& lv : all_levels(data)) {
        try {
            Game g;
            g.load(data, lv.second);
            for (const GruntInfo& i : g.grunts()) {
                ++grunts;
                if (i.team == 0) ++players;
            }
            g.tick(15000);
            ++ok;
        } catch (const std::exception& e) {
            if (err.empty()) err = lv.first + ": " + e.what();
        }
    }
    std::printf("     %zu Grunts, davon %zu eigene\n", grunts, players);
    check(ok == 54, "alle 54 Level laden und laufen 15 s (" + num(ok) + ") " + err);
}

GRUNTZ_TEST_DATA(game_level1_objects) {
    Level1 l(game_dir);
    Game& g = l.game;
    check(g.tiles_x() == 32 && g.tiles_y() == 32 && g.rules().area() == 1, "LEVEL1: 32x32 Kacheln, Gebiet 1");
    const std::vector<GruntInfo> gs = g.grunts();
    int own = 0, enemy = 0;
    for (const GruntInfo& i : gs) (i.team == 0 ? own : enemy)++;
    check(gs.size() == 3 && own == 2 && enemy == 1, "LEVEL1: 3 Grunts (2 eigene, 1 Gegner)");
    GruntInfo club;
    check(g.grunt(g.grunt_at(TilePos{2, 4}), club) && club.tool == "CLUB" && club.team == 0,
          "Grunt bei (2,4) trägt Keule (powerup 4)");
    GruntInfo foe;
    check(g.grunt(g.grunt_at(TilePos{4, 23}), foe) && foe.team == 1 && foe.ai == "Defender" && foe.tool == "GOOBER",
          "Gegner bei (4,23): Defender mit Goober");
    std::map<std::string, int> items;
    for (const Game::Item& it : g.items()) ++items[it.item];
    check(items["GAUNTLETZ"] == 1 && items["WARPSTONEZ1"] == 1 && items["COIN"] == 1 && items["BEACHBALL"] == 1 &&
              items["SECRETW"] == 1,
          "Gegenstände: Gauntletz, Warpstein, Münze, Wasserball, Buchstabe W");
    check(items["HELPBOX"] == 4 && g.items().size() == 9, "dazu 4 Hilfebücher (9 sichtbar)");
    check(g.hidden_items() == 2, "2 verdeckte Münzen (CoveredPowerup)");
    const std::vector<GruntPose> poses = g.poses();
    bool entering = false;
    for (const GruntPose& p : poses)
        if (p.id == g.grunt_at(TilePos{15, 14}))
            entering = p.action == GruntAction::Entrance && p.entrance_kind == "ONE" && p.x == px(15) &&
                       p.y == px(14) && p.color == "ORANGE";
    check(poses.size() == 3 && entering, "Pose des Startgrunts: Eintritt ONE bei Kachelmitte (496,464), Farbe ORANGE");
    check(g.missing_assets() == 0, "alle bisher genannten Töne gibt es im Archiv");
}

GRUNTZ_TEST_DATA(game_pathfinding) {
    Level1 l(game_dir);
    Game& g = l.game;
    const int32_t id = l.ready_player();
    // Ziel jenseits einer Mauer/Wassers: der Weg darf nur begehbare Kacheln nutzen und Diagonalen nur, wenn
    // keine Wand die Ecke sperrt.
    const TilePos from{15, 14}, to{20, 13};
    const std::vector<TilePos> path = g.find_path(id, to);
    bool clean = !path.empty() && path.back() == to;
    TilePos prev = from;
    for (const TilePos& p : path) {
        const uint64_t tr = g.traits(p);
        if (tr & (kTraitSolid | kTraitNogo | kTraitWater | kTraitDeath | kTraitHole)) clean = false;
        if (std::abs(p.x - prev.x) > 1 || std::abs(p.y - prev.y) > 1) clean = false;
        if (p.x != prev.x && p.y != prev.y &&
            ((g.traits(TilePos{prev.x, p.y}) & kTraitSolid) || (g.traits(TilePos{p.x, prev.y}) & kTraitSolid)))
            clean = false;
        prev = p;
    }
    check(clean, "Weg (15,14) -> (20,13): " + num(path.size()) + " Schritte, nur begehbar, Ecken frei");
    // Hinter der abgesenkten Brücke (Wasser) gibt es keinen Weg zu den Gauntletz (27,10).
    check(g.find_path(id, TilePos{27, 10}).empty(),
          "kein Weg zu den Gauntletz bei (27,10), solange die Brücke unten ist");
    // Mitten im See (29,12) ist kein Ufer erreichbar: kein Weg (wie Dizgruntled Flood: nur von erreichbaren
    // Nachbarn aus).
    check(g.find_path(id, TilePos{29, 12}).empty(), "kein Weg in die Mitte des Sees (29,12)");
    // Auf eine Wand geklickt: der Grunt geht daneben (Nachbarkachel).
    g.set_tile(TilePos{18, 16}, 199);  // BLIP (nogo)
    const std::vector<TilePos> near = g.find_path(id, TilePos{18, 16});
    check(
        !near.empty() && !(g.traits(near.back()) & kTraitNogo) &&
            std::max(std::abs(near.back().x - 18), std::abs(near.back().y - 16)) == 1,
        "Ziel auf nicht betretbarer Kachel: Weg endet daneben " + (near.empty() ? std::string("-") : pos(near.back())));
}

GRUNTZ_TEST_DATA(game_switch_bridge_pickup) {
    Level1 l(game_dir);
    Game& g = l.game;
    const int32_t id = l.ready_player();
    g.take_tile_changes();
    check(g.tile(TilePos{22, 10}) == 258, "Brücke (22,10) anfangs unten (258)");
    const bool reached = l.walk(id, TilePos{20, 13});
    GruntInfo i;
    g.grunt(id, i);
    check(reached && i.tile == (TilePos{20, 13}), "Grunt läuft zum blauen Schalter (20,13)");
    const std::vector<TileChange> ch = g.take_tile_changes();
    int bridge = 0;
    for (const TileChange& c : ch)
        if (c.x == 22 && c.y >= 8 && c.y <= 12 && c.tile == 257) ++bridge;
    check(bridge == 5 && g.tile(TilePos{20, 13}) == 226,
          "Schalter gedrückt (226): 5 Brückenkacheln (22,8..12) hoch (257)");
    // Jetzt gibt es einen Weg zu den Gauntletz; der Grunt hebt sie auf.
    check(!g.find_path(id, TilePos{27, 10}).empty(), "Weg zu den Gauntletz über die Brücke");
    const bool got = l.walk(id, TilePos{27, 10});
    g.grunt(id, i);
    check(got && i.tool == "GAUNTLETZ" && i.tile == (TilePos{27, 10}), "Grunt hebt die Gauntletz auf");
    bool pickup_event = false, removed = false;
    for (const GameEvent& e : g.take_events())
        if (e.kind == GameEventKind::Pickup && e.detail == "GAUNTLETZ" &&
            e.animation == "GRUNTZ/ANIZ/PICKUPS/GAUNTLETZ")
            pickup_event = true;
    for (const ObjectChange& c : g.take_object_changes())
        if (c.kind == ObjectChange::Kind::Removed && c.item == "GAUNTLETZ" && c.wwd_index >= 0) removed = true;
    check(pickup_event && removed, "Ereignis Pickup mit Animation und Objektwechsel Removed");
    const std::vector<GruntPose> ps = g.poses();
    bool tool_pose = false;
    for (const GruntPose& p : ps)
        if (p.id == id) tool_pose = p.tool == "GAUNTLETZ";
    check(tool_pose, "Pose zeigt das Werkzeug GAUNTLETZ");
    check(g.missing_assets() == 0, "alle Töne vorhanden (" + num(g.missing_assets()) + " fehlen)");
}

GRUNTZ_TEST_DATA(game_tool_break_rock) {
    Level1 l(game_dir);
    Game& g = l.game;
    const int32_t id = l.ready_player();
    // Grunt mit Gauntletz links neben den Felsen (4,17), unter dem eine Münze liegt (CoveredPowerup).
    g.give_tool(id, "GAUNTLETZ");
    check(g.place_grunt(id, TilePos{3, 17}), "Grunt nach (3,17) gesetzt");
    check(g.rules().has(g.tile(TilePos{4, 17}), kTraitBreak), "(4,17) ist ein Fels (break)");
    g.take_events();
    g.select(id);
    check(g.command_use(px(4), px(17)), "Befehl: Gauntletz auf (4,17)");
    const long long t = run_until(g, 5000, [&] { return g.tile(TilePos{4, 17}) == 1; });
    check(t >= 1100 && t <= 1400, "Fels bricht nach 1200 ms (" + num(t) + " ms)");
    bool rock_anim = false, added = false;
    for (const GameEvent& e : g.take_events())
        if (e.kind == GameEventKind::Animation && e.animation == "AREA1/ANIZ/ROCKBREAK") rock_anim = true;
    for (const ObjectChange& c : g.take_object_changes())
        if (c.kind == ObjectChange::Kind::Added && c.item == "COIN" && !c.image_set.empty()) added = true;
    check(rock_anim && added, "Felsbruch-Animation, Münze erscheint mit Bildersatz");
    GruntInfo i;
    g.grunt(id, i);
    check(i.stamina < 20, "Ausdauer nach dem Werkzeug verbraucht");
    l.walk(id, TilePos{4, 17});
    check(g.coins() == 1, "Münze eingesammelt");
}

GRUNTZ_TEST_DATA(game_shovel_digs) {
    Level1 l(game_dir);
    Game& g = l.game;
    const int32_t id = l.ready_player();
    g.give_tool(id, "SHOVEL");
    const TilePos hole{16, 15};
    g.set_tile(hole, 195);  // Erdhügel (FHOLE)
    g.select(id);
    check(g.command_use(px(hole.x), px(hole.y)), "Befehl: Schaufel auf Erdhügel (16,15)");
    const long long t = run_until(g, 8000, [&] { return g.tile(hole) == 196; });
    check(t >= 3700 && t <= 4300, "Schaufel gräbt in 3800 ms ein Loch (" + num(t) + " ms)");
}

GRUNTZ_TEST_DATA(game_death_tiles) {
    {
        Level1 l(game_dir);
        Game& g = l.game;
        const int32_t id = l.ready_player();
        g.take_events();
        g.set_tile(TilePos{15, 14}, 157);  // Wasser unter dem Grunt
        bool died = false;
        for (const GameEvent& e : g.take_events())
            if (e.kind == GameEventKind::Death && e.grunt_id == id && e.detail == "SINK") died = true;
        bool pose = false;
        for (const GruntPose& p : g.poses())
            if (p.id == id) pose = p.action == GruntAction::Death && p.death_kind == "SINK";
        check(died && pose, "Wasser unter dem Grunt: Tod SINK, Pose Death/SINK");
        run_until(g, 3000, [&] { return g.poses().size() == 2; });
        check(g.poses().size() == 2 && g.state() == GameState::Running,
              "nach 1850 ms ist der Grunt weg, Spiel läuft weiter (2. Grunt)");
    }
    {
        Level1 l(game_dir);
        Game& g = l.game;
        const int32_t id = l.ready_player();
        g.set_tile(TilePos{17, 15}, 196);  // offenes Loch als Ziel
        // Wie im Original (Karte 3521, Level 25): ein eigener Grunt weicht dem Loch nicht aus.
        const std::vector<TilePos> through = g.find_path(id, TilePos{18, 15});
        check(std::find(through.begin(), through.end(), TilePos{17, 15}) != through.end(),
              "Wegsuche führt auch durch das Loch");
        g.take_events();
        l.walk(id, TilePos{17, 15}, 5000);
        bool hole = false;
        for (const GameEvent& e : g.take_events())
            if (e.kind == GameEventKind::Death && e.detail == "HOLE") hole = true;
        check(hole, "Loch als Ziel: Grunt fällt hinein (HOLE)");
    }
    {
        // Gebiet 3: Todeskacheln brennen (AreaInfo BURN).
        const GameData data(game_dir);
        const WwdLevel lv = WwdLevel::decode(data.data(*data.list("AREA3/WORLDZ").front()));
        Game g;
        g.load(data, lv);
        g.tick(7000);
        int32_t id = 0;
        for (const GruntInfo& i : g.grunts())
            if (i.team == 0 && !id) id = i.id;
        GruntInfo i;
        g.grunt(id, i);
        g.take_events();
        g.set_tile(i.tile, g.rules().first_tile_of("DEATH"));
        bool burn = false;
        for (const GameEvent& e : g.take_events())
            if (e.kind == GameEventKind::Death && e.detail == "BURN") burn = true;
        check(burn, "Gebiet 3: Todeskachel tötet mit BURN");
    }
}

GRUNTZ_TEST_DATA(game_spikes_hurt) {
    Level1 l(game_dir);
    Game& g = l.game;
    const int32_t id = l.ready_player();
    g.set_tile(TilePos{16, 14}, 191);  // Stacheln neben dem Grunt
    l.walk(id, TilePos{16, 14}, 3000);
    GruntInfo i;
    g.grunt(id, i);
    const int h0 = i.health;
    g.tick(3000);
    g.grunt(id, i);
    check(h0 == 18 && i.health == 12,
          "Stacheln: 2 Punkte sofort, dann 2 je Sekunde (" + num(h0) + " -> " + num(i.health) + ")");
}

GRUNTZ_TEST_DATA(game_arrow_pushes) {
    Level1 l(game_dir);
    Game& g = l.game;
    const int32_t id = l.ready_player();
    g.set_tile(TilePos{16, 14}, 208);  // Pfeil nach Osten
    l.walk(id, TilePos{16, 14}, 5000);
    GruntInfo i;
    g.grunt(id, i);
    check(i.tile == (TilePos{17, 14}), "Pfeil 208 schiebt nach Osten auf (17,14), steht bei " + pos(i.tile));
}

GRUNTZ_TEST_DATA(game_combat) {
    Level1 l(game_dir);
    Game& g = l.game;
    const int32_t id = l.ready_player();
    const int32_t foe = g.grunt_at(TilePos{4, 23});
    g.give_tool(id, "CLUB");
    check(g.place_grunt(id, TilePos{6, 23}), "Grunt mit Keule nach (6,23)");
    g.select(id);
    check(g.command_use(px(4), px(23)), "Angriffsbefehl auf den Gegner");
    const long long t = run_until(g, 20000, [&] {
        GruntInfo i;
        return !g.grunt(foe, i) || !i.alive;
    });
    GruntInfo me;
    g.grunt(id, me);
    check(t >= 0 && me.alive, "Gegner (20 Punkte, Keule 8 je Treffer) fällt nach " + num(t) +
                                  " ms, eigener Grunt lebt (" + num(me.health) + " Punkte)");
}

GRUNTZ_TEST_DATA(game_win_level1) {
    // Level 1 nur mit Befehlen, wie ein Spieler mit der Maus: blauer Schalter (Brücke) -> Gauntletz ->
    // Kontrollpunkt-Schalter mit Gauntletz (Pyramiden senken sich) -> durch die Pfeile nach Westen (schieben bis
    // (10,2), Befehl neu geben) -> Fels (3,16) brechen -> unter den Riesenfelsen (9,25) -> Riesenfelsen brechen ->
    // Warpstein (9,21) -> Festung (29,27).
    Level1 l(game_dir);
    Game& g = l.game;
    const int32_t id = l.ready_player();
    GruntInfo i;
    auto at = [&](TilePos p) { return g.grunt(id, i) && i.tile == p; };
    check(l.walk(id, TilePos{20, 13}) && at(TilePos{20, 13}), "1. blauer Schalter (20,13): Brücke hoch");
    check(l.walk(id, TilePos{27, 10}) && g.grunt(id, i) && i.tool == "GAUNTLETZ", "2. Gauntletz (27,10) aufgehoben");
    g.take_events();
    check(l.walk(id, TilePos{20, 2}) && at(TilePos{20, 2}) && g.tile(TilePos{17, 2}) == 214 &&
              g.tile(TilePos{2, 5}) == 214,
          "3. Kontrollpunkt-Schalter (20,2) mit Gauntletz: Pyramiden (17,2), (17,3), (2,5) unten (214)");
    bool flag = false;
    for (const GameEvent& e : g.take_events())
        if (e.kind == GameEventKind::Checkpoint) flag = true;
    check(flag, "   Ereignis Checkpoint (Fahne bei (20,1))");
    l.walk(id, TilePos{3, 16}, 60000, true);
    check(at(TilePos{10, 2}), "4. Pfeile (11..15,2) schieben den Grunt nach Westen bis (10,2), Auftrag endet dort");
    check(l.walk(id, TilePos{3, 16}, 60000, true) && g.tile(TilePos{3, 16}) == 1, "5. Fels (3,16) gebrochen");
    check(l.walk(id, TilePos{9, 25}) && at(TilePos{9, 25}), "6. unter den Riesenfelsen (9,25), am Gegner vorbei");
    check(l.walk(id, TilePos{9, 24}, 60000, true) && g.tile(TilePos{9, 23}) == 1 && g.tile(TilePos{8, 22}) == 1,
          "7. Riesenfelsen (8..10, 22..24) gebrochen");
    check(l.walk(id, TilePos{9, 21}) && g.grunt(id, i) && starts_with_warp(i.tool), "8. Warpstein (9,21) aufgehoben");
    l.walk(id, TilePos{29, 27}, 120000);
    run_until(g, 8000, [&] { return g.state() == GameState::Won; });
    bool exit = false, won = false;
    for (const GameEvent& e : g.take_events()) {
        if (e.kind == GameEventKind::LevelExit) exit = true;
        if (e.kind == GameEventKind::Won) won = true;
    }
    check(g.state() == GameState::Won && exit && won,
          "9. Festung (29,27) erreicht: Level geschafft, Spielzeit " + num(g.time_ms()) + " ms");
    check(g.missing_assets() == 0, "alle Ton- und Bildpfade des Durchlaufs vorhanden");

    // Speichern und Laden (Karte 3262) beruht darauf: dieselben Befehle zur selben Levelzeit auf einem frisch
    // geladenen Level ergeben denselben Ausgang (Kampf, Schalter, Pfeile, Felsen, Festung).
    Level1 r(game_dir);
    auto advance = [&](uint32_t t) {
        while (r.game.time_ms() < t) r.game.tick(std::min<uint32_t>(100, t - r.game.time_ms()));
    };
    for (const GameCommand& c : g.commands()) {
        advance(c.time_ms);
        r.game.apply(c);
    }
    advance(g.time_ms());
    check(g.commands().size() >= 10 && r.game.state() == GameState::Won && r.game.time_ms() == g.time_ms() &&
              r.game.coins() == g.coins() && r.game.tile(TilePos{8, 22}) == 1 &&
              r.game.grunts().size() == g.grunts().size(),
          "nachgespielt mit " + num(static_cast<long long>(g.commands().size())) + " Befehlen: gleicher Ausgang");
}

// Karte 3544: Schnappschüsse teilen die Liste der WAV-Pfade. Nach dem Wiederherstellen, auch wenn das Spiel mit der
// ursprünglichen Liste schon weg ist, nennt die Logik weiter Töne und vermisst keinen.
GRUNTZ_TEST_DATA(game_snapshot_keeps_sounds) {
    std::shared_ptr<const Game::Impl> copy;
    int32_t id = 0;
    {
        Level1 first(game_dir);
        id = first.ready_player();
        copy = first.game.snapshot();
    }
    Level1 l(game_dir);
    l.game.restore(copy);
    l.game.take_events();
    l.walk(id, TilePos{20, 13});
    bool heard = false;
    for (const GameEvent& e : l.game.take_events())
        if (e.kind == GameEventKind::Sound && e.sound == "GAME/SOUNDZ/SWITCHDOWN.WAV") heard = true;
    check(heard && l.game.missing_assets() == 0, "Schalterton nach dem Wiederherstellen eines Schnappschusses");
}

// Karte 3903: Ein Schnappschuss hält den ganzen Takt fest (Rollkugeln, Zufall, Aufgaben): Wiederherstellen und
// Weiterlaufen ergibt dasselbe wie der erste Lauf. Das Routenwerkzeug (try ... endtry) verlässt sich darauf.
GRUNTZ_TEST_DATA(game_snapshot_replays_identically) {
    const GameData data(game_dir);
    const WwdLevel level = WwdLevel::decode(data.load("AREA4/WORLDZ/LEVEL13.WWD"));  // viele Rollkugeln
    Game game;
    game.load(data, level);
    run_until(game, 30000, [] { return false; });
    const auto saved = game.snapshot();
    const auto signature = [&] {
        std::string out = std::to_string(game.time_ms()) + ";";
        for (const Game::BallInfo& b : game.rolling_balls())
            out += std::to_string(b.tile.x) + "," + std::to_string(b.tile.y) + "," + std::to_string(b.dx) + "," +
                   std::to_string(b.dy) + "," + std::to_string(b.rate) + ";";
        for (const GruntInfo& i : game.grunts())
            out += std::to_string(i.id) + ":" + std::to_string(i.tile.x) + "," + std::to_string(i.tile.y) + "," +
                   std::to_string(i.health) + ";";
        for (const GruntPose& p : game.poses()) out += std::to_string(p.x) + "," + std::to_string(p.y) + ";";
        return out;
    };
    std::string runs[2];
    for (std::string& out : runs) {
        game.restore(saved);
        run_until(game, 60000, [] { return false; });
        out = signature();
    }
    check(!game.rolling_balls().empty() && runs[0] == runs[1],
          "nach dem Wiederherstellen laufen Kugeln und Gruntz wie beim ersten Mal (" +
              num(game.rolling_balls().size()) + " Kugeln)");
}

GRUNTZ_TEST_DATA(game_selection_and_determinism) {
    std::string runs[2];
    for (std::string& out : runs) {
        Level1 l(game_dir);
        Game& g = l.game;
        const int32_t id = l.ready_player();
        g.clear_selection();
        check(g.select_at(px(15) + 5, px(14) - 3) && g.selection().size() == 1 && g.selection()[0] == id,
              "Klick auf den Grunt wählt ihn");
        check(!g.select_at(px(18), px(15)) && g.selection().size() == 1, "Klick daneben lässt die Auswahl stehen");
        check(g.select_rect(0, 0, 32 * 32, 32 * 32) == 2, "Rahmen über das ganze Level wählt beide eigenen Grunts");
        g.select(id);
        g.command_move(px(20), px(13));
        // Ungleichmäßige Zeitscheiben wie bei echten Bildern: Ablauf hängt nur von der Summe ab.
        const uint32_t slices[] = {16, 17, 33, 7, 50};
        for (int k = 0; k < 400; ++k) g.tick(slices[k % 5]);
        for (const GameEvent& e : g.take_events())
            out += std::to_string(int(e.kind)) + "@" + std::to_string(e.time_ms) + e.sound + ";";
        for (const GruntPose& p : g.poses()) out += std::to_string(p.x) + "," + std::to_string(p.y) + ";";
    }
    check(!runs[0].empty() && runs[0] == runs[1], "zwei gleiche Läufe ergeben dieselben Ereignisse und Posen");
}
