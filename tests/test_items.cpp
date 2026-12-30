// Gegenstände (progress/features.txt, Bereich Items): Gesundheit, Megaphon, Spielzeugkiste. Werte nach Dizgruntled
// PickupController (HEALTH1..3, MEGAPHONE_DELAY, TOYBOX), TeamController.megaphone und InputController.pickupChip.
#include <algorithm>
#include <string>

#include "assets/rez_archive.h"
#include "assets/world.h"
#include "check.h"
#include "flow/level_play.h"
#include "flow/session.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {
GruntPose pose_of(Game& g, int32_t id) {
    for (const GruntPose& p : g.poses())
        if (p.id == id) return p;
    return GruntPose();
}
}  // namespace

// Items | Health (small, medium, large): +5, +10, +20, höchstens 20.
GRUNTZ_TEST_DATA(item_health) {
    Mini m(game_dir, 16, 8);
    m.grunt(2, 2);
    m.set(3, 2, "SPIKEZ");
    m.icon(6, 2, "GAME_INGAMEICONZ_UTILITIEZ_HEALTH1");
    m.icon(8, 2, "GAME_INGAMEICONZ_UTILITIEZ_HEALTH2");
    m.icon(10, 2, "GAME_INGAMEICONZ_UTILITIEZ_HEALTH3");
    m.start();
    const int32_t g = m.ready(2, 2);
    m.walk(g, 3, 2);
    m.run(5000);  // Stacheln: 2 sofort, dann alle 1000 ms 2
    m.walk(g, 4, 2);
    const int hurt = m.info(g).health;
    m.walk(g, 6, 2);
    const int h1 = m.info(g).health;
    check(hurt <= 10 && h1 == hurt + 5, "kleine Dose +5 (" + num(hurt) + " -> " + num(h1) + ")");
    m.walk(g, 8, 2);
    const int h2 = m.info(g).health;
    check(h2 == std::min(20, h1 + 10), "Zwei-Liter-Flasche +10 (" + num(h2) + ")");
    m.walk(g, 10, 2);
    check(m.info(g).health == 20, "Fass füllt ganz auf (" + num(m.info(g).health) + ")");
}

// Items | Megaphone: das nächste Megaphon-Teil (Reihenfolge aus score) kommt nach 1000 ms in die Grunt-Maschine,
// Werkzeuge in Reihe 0, Spielzeuge in Reihe 1; von dort an einen ruhenden Grunt.
GRUNTZ_TEST_DATA(item_megaphone) {
    Mini m(game_dir, 16, 8);
    m.grunt(2, 2);
    m.set(12, 6, "ROCK");
    WwdObject& a = m.add("CoveredPowerup", 12, 6);
    a.powerup = pickup_index("MEGAPHONEZ");
    a.points = pickup_index("BEACHBALL");
    a.score = 1;
    m.set(13, 6, "ROCK");
    WwdObject& b = m.add("CoveredPowerup", 13, 6);
    b.powerup = pickup_index("MEGAPHONEZ");
    b.points = pickup_index("SHOVEL");
    b.score = 0;
    m.icon(5, 2, "GAME_INGAMEICONZ_MEGAPHONEZ");
    m.icon(7, 2, "GAME_INGAMEICONZ_MEGAPHONEZ");
    m.start();
    const int32_t g = m.ready(2, 2);
    m.game.take_events();
    m.order(g, 5, 2);
    bool phone = false;
    m.run_until(5000, [&] {
        for (const GameEvent& e : m.game.take_events()) phone |= e.sound.find("VOICES/MEGAPHONEZ/SHOVELZPHONEZ") == 0;
        return phone;
    });
    check(phone, "Stimme kündigt die Schaufel an (VOICES/MEGAPHONEZ/SHOVELZPHONEZ)");
    const long long in = m.run_until(3000, [&] { return !m.game.machine_slots()[0].empty(); });
    check(in >= 900 && m.game.machine_slots()[0] == "SHOVEL",
          "Schaufel (score 0) zuerst in Reihe 0 der Grunt-Maschine");
    m.run_until(3000, [&] { return m.idle(g); });
    check(m.game.give_slot(0, g) && m.game.machine_slots()[0].empty(), "Schaufel aus der Maschine an den Grunt");
    m.run_until(3000, [&] { return m.idle(g); });
    check(m.info(g).tool == "SHOVEL", "Grunt hat die Schaufel");
    m.walk(g, 7, 2);
    m.run(1500);
    check(m.game.machine_slots()[4] == "BEACHBALL",
          "zweites Megaphon: Wasserball in Reihe 1 (" + m.game.machine_slots()[4] + ")");
}

// Items | Toy box: eigene Kiste gibt das Spielzeug zurück, ein Gegner spielt sofort damit (PickupController TOYBOX).
GRUNTZ_TEST_DATA(item_toybox) {
    Mini m(game_dir, 16, 8);
    m.grunt(2, 2);
    m.grunt(12, 2, "", 1);
    m.start();
    const int32_t me = m.ready(2, 2);
    const int32_t foe = m.game.grunt_at(TilePos{12, 2});
    m.game.give_toy(me, "YOYO");
    m.game.select(me);
    m.game.command_toy(tile_center(6), tile_center(2));
    m.run_until(10000, [&] { return m.idle(me) && m.info(me).toy.empty(); });
    m.walk(me, 6, 2);
    check(m.info(me).toy == "YOYO", "eigene Kiste: Jo-Jo wieder im Gepäck");
    m.game.select(me);
    m.game.command_toy(tile_center(9), tile_center(2));
    m.run_until(10000, [&] { return m.idle(me) && m.info(me).toy.empty(); });
    m.game.give_tool(foe, "");
    // Gegner kommt auf der Kiste an (ohne KI kein Laufbefehl für ihn, darum gesetzt wie nach einem Teleporter).
    m.game.place_grunt(foe, TilePos{9, 2}, kArrive);
    m.run(20);
    const GruntPose p = pose_of(m.game, foe);
    check(p.action == GruntAction::Play && p.tool == "YOYO", "Gegner tritt auf die Kiste und spielt sofort Jo-Jo");
}

// Items | Megaphone: in den echten Leveln trägt das Megaphon selbst Gegenstand und Reihenfolge (Karte 3451).
GRUNTZ_TEST_DATA(item_megaphone_levels) {
    const GameData data(game_dir);
    int levels = 0, right = 0;
    for (int n = 1; n <= 32; ++n) {
        LevelPlay lp(data, find_level_path(data, std::to_string(n)), 640, 480, nullptr, true);
        const WwdObject* first = nullptr;
        for (const WwdObject& o : lp.level().main_plane().objects)
            if (o.logic == "InGameIcon" && pickup_item_from_image(o.image_set) == "MEGAPHONEZ" && o.points &&
                (!first || o.score < first->score))
                first = &o;
        if (!first) continue;
        ++levels;
        if (lp.game().next_megaphone_item() == pickup_item(first->points)) ++right;
    }
    check(levels >= 25 && right == levels,
          num(right) + " von " + num(levels) + " Leveln mit Megaphon kennen den ersten Gegenstand");
}

// Items | Megaphone: verdeckt zählt nur, was selbst ein Megaphon ist (Gruntz.exe FUN_004D5400, powerup 0x32).
GRUNTZ_TEST_DATA(item_megaphone_covered) {
    Mini m(game_dir, 16, 8);
    m.grunt(2, 2);
    WwdObject& rest = m.add("CoveredPowerup", 5, 2);  // Gesundheit mit Resten in points
    rest.powerup = 51;
    rest.points = 13;
    WwdObject& phone = m.add("CoveredPowerup", 7, 2);
    phone.powerup = 50;
    phone.points = 5;
    phone.score = 1;
    m.start();
    check(m.game.next_megaphone_item() == pickup_item(5),
          "nur das Megaphon zählt (" + m.game.next_megaphone_item() + ")");
}

// Rules | Warpstein: stirbt der Träger, ist das Level verloren; er tauscht den Stein nicht gegen ein Werkzeug (Karte
// 3453).
GRUNTZ_TEST_DATA(item_warpstone_lost) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    m.grunt(2, 8);  // ein zweiter lebt weiter
    m.icon(3, 4, "GAME_INGAMEICONZ_TOOLZ_CLUBZ");
    m.add("RollingBall", 12, 4).image_set = "GAME_ROLLINGBALL_WEST";
    m.start();
    const int32_t g = m.game.grunt_at(TilePos{2, 4});
    m.run_until(1000, [&] { return m.idle(g); });
    m.game.give_tool(g, "WARPSTONEZ1");
    m.order(g, 3, 4);
    m.run_until(2000, [&] { return m.info(g).tile == (TilePos{3, 4}); });
    check(m.info(g).tool == "WARPSTONEZ1", "Träger läuft über die Keule und behält den Stein");
    const long long lost = m.run_until(20000, [&] { return m.game.state() == GameState::Lost; });
    check(lost > 0 && m.game.grunt_at(TilePos{2, 8}) != 0, "Träger tot: verloren, obwohl noch ein Grunt lebt");
    check(m.game.lost_reason() == LostReason::WarpstoneLost && m.game.lost_dialog_delay() == 3000,
          "reason: lost warpstone; without a king the dialog comes after 3000 ms");
}

// Rules | The end of a time limit is a reason of its own for the dialog of the defeat.
GRUNTZ_TEST_DATA(item_time_up_lost) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    m.start();
    m.game.set_time_limit(3000);
    check(m.game.lost_reason() == LostReason::None, "no reason while the level runs");
    const long long lost = m.run_until(20000, [&] { return m.game.state() == GameState::Lost; });
    check(lost > 0 && m.game.lost_reason() == LostReason::TimeUp, "time expired");
}
