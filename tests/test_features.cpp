// Ein Testfall je Spielfunktion (progress/features.txt): kleine, künstliche Level, in denen genau eine Regel wirkt.
// Erwartete Werte stammen aus Dizgruntled (MIT, _extern/gruntz-dizgruntled), die Stelle steht am Fall.
#include <algorithm>
#include <string>
#include <vector>

#include "anim/grunt_anim.h"
#include "assets/image.h"
#include "assets/rez_archive.h"
#include "assets/world.h"
#include "check.h"
#include "flow/level_play.h"
#include "flow/level_totals.h"
#include "game/game.h"
#include "game/items.h"
#include "game/tile_rules.h"
#include "gfx/surface.h"
#include "mini_level.h"
#include "scene/sprite_cache.h"

using namespace gruntz;
using gruntz::test::check;
using namespace gruntz::test;

// Rules | Pick up tools, toys and items (Dizgruntled PickupController: PICKUP_DELAY 1240 ms, Werkzeug ersetzt das alte)
GRUNTZ_TEST_DATA(feature_pickup) {
    Mini m(game_dir);
    m.grunt(2, 2, "SHOVEL");
    m.icon(6, 2, "GAME_INGAMEICONZ_TOOLZ_GAUNTLETZ");
    m.start();
    const int32_t g = m.ready(2, 2);
    m.order(g, 6, 2);
    const long long arrive = m.run_until(10000, [&] { return m.info(g).tile == (TilePos{6, 2}); });
    const long long done = m.run_until(5000, [&] { return m.idle(g); });
    check(arrive >= 0 && m.info(g).tool == "GAUNTLETZ",
          "Aufheben: Gauntletz ersetzt die Schaufel (" + m.info(g).tool + ")");
    check(done >= 1200 && done <= 1300, "Aufheben dauert 1240 ms (" + num(done) + " ms nach der Ankunft)");
    check(m.game.items().empty(), "Gegenstand ist vom Boden verschwunden");
}

// Rules | Crumbling bridges (TileController: CRUMBLE_DELAY 1000 ms nach dem Betreten, CRUMBLE -> Gegenkachel)
GRUNTZ_TEST_DATA(feature_crumble) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.set(4, 2, "CRUMBLE");
    m.start();
    const int32_t g = m.ready(2, 2);
    const int32_t before = m.tile(4, 2);
    m.order(g, 6, 2);
    const long long on = m.run_until(5000, [&] { return m.info(g).tile == (TilePos{4, 2}); });
    const long long crumbled = m.run_until(3000, [&] { return m.tile(4, 2) != before; });
    check(on >= 0 && crumbled >= 990 && crumbled <= 1010, "Bröckelbrücke wechselt rund 1000 ms nach dem Betreten (" +
                                                              num(crumbled) + " ms nach der Ankunft, " + m.type(4, 2) +
                                                              ")");
    check(m.rules.toggled(before) == m.tile(4, 2), "Bröckelbrücke wird zu ihrer Gegenkachel");
}

// Rules | Coloured step switches (SwitchController: Druck schaltet, Verlassen hebt den Schalter ohne Rückschalten)
GRUNTZ_TEST_DATA(feature_step_switch) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.set(4, 2, "SWITCH_BSTEP");
    m.add("TileTriggerSwitch", 4, 2);
    m.set(8, 6, "BRIDGE_LO");
    m.trigger(8, 6, {Mini::link(4, 2)});
    m.start();
    const int32_t g = m.ready(2, 2);
    m.walk(g, 4, 2);
    check(m.type(4, 2) == "SWITCH_BSTEP_LO" && m.type(8, 6) == "BRIDGE", "Trittschalter gedrückt: Brücke hoch");
    m.walk(g, 5, 3);
    check(m.type(4, 2) == "SWITCH_BSTEP" && m.type(8, 6) == "BRIDGE",
          "Schalter verlassen: springt hoch, Brücke bleibt");
    m.walk(g, 4, 2);
    check(m.type(8, 6) == "BRIDGE_LO", "zweiter Druck: Brücke wieder unten");
}

// Rules | A switch under an item is pressed after the pickup (Gruntz.exe FUN_0044DC20 ruft nach dem Aufheben die
// Ankunft der Kachel auf, FUN_0046C000).
GRUNTZ_TEST_DATA(feature_switch_under_item) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.set(4, 2, "SWITCH_BSTEP");
    m.add("TileTriggerSwitch", 4, 2);
    m.icon(4, 2, "GAME_INGAMEICONZ_TOOLZ_GAUNTLETZ");
    m.set(8, 6, "BRIDGE_LO");
    m.trigger(8, 6, {Mini::link(4, 2)});
    m.start();
    const int32_t g = m.ready(2, 2);
    m.walk(g, 4, 2);
    m.run(2000);
    check(m.type(4, 2) == "SWITCH_BSTEP_LO" && m.type(8, 6) == "BRIDGE",
          "Schalter unter dem Gegenstand gedrückt (" + m.type(4, 2) + ", " + m.type(8, 6) + ")");
}

// Rules | Hold switches pop up when the Grunt on them dies (Spielhilfe "Green Hold Switchez": zurück, wenn der Grunt
// nicht mehr darauf steht). In 11 Leveln startet ein Gegner auf einem gedrückten Halteschalter; Level 8 braucht den
// Doppelpfeil, der erst nach seinem Tod nach Osten zeigt.
GRUNTZ_TEST_DATA(feature_hold_switch_death) {
    Mini m(game_dir);
    m.grunt(2, 2, "GAUNTLETZ");
    m.grunt(4, 2, "", 1);
    m.set(4, 2, "SWITCH_GHOLD_LO");
    m.add("TileTriggerSwitch", 4, 2);
    m.set(8, 6, "BRIDGE");
    m.trigger(8, 6, {Mini::link(4, 2)});
    m.start();
    const int32_t own = m.ready(2, 2), guard = m.ready(4, 2);
    check(m.game.set_health(guard, 1), "Wache auf dem gedrückten Schalter");
    m.order(own, 4, 2, kUse);
    GruntInfo i;
    check(m.run_until(20000, [&] { return !m.game.grunt(guard, i); }) >= 0, "die Wache fällt");
    check(m.type(4, 2) == "SWITCH_GHOLD" && m.type(8, 6) == "BRIDGE_LO",
          "tot auf dem Halteschalter: Schalter hoch, Brücke zurück (" + m.type(4, 2) + ", " + m.type(8, 6) + ")");
}

// Rules | Coloured hold switches (SwitchController.release: Halteschalter schaltet beim Verlassen zurück)
GRUNTZ_TEST_DATA(feature_hold_switch) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.set(4, 2, "SWITCH_GHOLD");
    m.add("TileTriggerSwitch", 4, 2);
    m.set(8, 6, "BRIDGE_LO");
    m.trigger(8, 6, {Mini::link(4, 2)});
    m.start();
    const int32_t g = m.ready(2, 2);
    m.walk(g, 4, 2);
    check(m.type(8, 6) == "BRIDGE", "Halteschalter gedrückt: Brücke hoch");
    m.walk(g, 5, 3);
    check(m.type(4, 2) == "SWITCH_GHOLD" && m.type(8, 6) == "BRIDGE_LO",
          "Halteschalter verlassen: Brücke wieder unten");
}

// Rules | One-time and multi switches (SwitchController: SWITCH_ONE bleibt gedrückt; SWITCH_MANY schaltet erst,
// wenn alle verknüpften Schalter unten sind, und beim Verlassen wieder zurück)
GRUNTZ_TEST_DATA(feature_one_multi_switch) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.grunt(2, 6);
    m.set(4, 2, "SWITCH_ONE");
    m.add("TileTriggerSwitch", 4, 2);
    m.set(10, 2, "BRIDGE_LO");
    m.trigger(10, 2, {Mini::link(4, 2)});
    m.set(4, 5, "SWITCH_MANY");
    m.add("TileTriggerSwitch", 4, 5);
    m.set(4, 7, "SWITCH_MANY");
    m.add("TileTriggerSwitch", 4, 7);
    m.set(10, 6, "BRIDGE_LO");
    m.trigger(10, 6, {Mini::link(4, 5), Mini::link(4, 7)});
    m.start();
    const int32_t a = m.ready(2, 2), b = m.ready(2, 6);
    m.walk(a, 4, 2);
    m.walk(a, 5, 2);
    m.walk(a, 4, 2);
    check(m.type(4, 2) == "SWITCH_ONE_LO" && m.type(10, 2) == "BRIDGE",
          "Einmalschalter: bleibt unten, Brücke nur einmal hoch");
    m.walk(b, 4, 5);
    check(m.type(10, 6) == "BRIDGE_LO", "Mehrfachschalter: einer allein schaltet nichts");
    m.walk(a, 4, 7, 30000);
    check(m.type(10, 6) == "BRIDGE", "Mehrfachschalter: beide gedrückt, Brücke hoch");
    // Spielhilfe "Switchez" (Karte 3452): runter vom Schalter schaltet zurück, aber nur nach voller Gruppe.
    m.walk(a, 5, 7);
    check(m.type(10, 6) == "BRIDGE_LO", "Mehrfachschalter: einer geht, Brücke zurück");
    m.walk(b, 5, 5);
    check(m.type(10, 6) == "BRIDGE_LO", "Mehrfachschalter: der zweite geht, Brücke bleibt unten");
}

// Rules | Timer switches (Gruntz.exe 1.01 FUN_0046c000): Dauer im Auslöser wirkt nur bei Zeit- und geheimen Schaltern,
// ein Trittschalter schaltet sofort und bleibend (Level 8: Todesbrücken mit Dauer 2500 am blauen Schalter)
GRUNTZ_TEST_DATA(feature_switch_ignores_duration) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.set(4, 2, "SWITCH_BSTEP");
    m.add("TileTriggerSwitch", 4, 2);
    m.set(8, 6, "BRIDGE_LO");
    m.trigger(8, 6, {Mini::link(4, 2)}, 500, 3000);
    m.start();
    const int32_t g = m.ready(2, 2);
    m.walk(g, 4, 2);
    check(m.type(8, 6) == "BRIDGE", "Trittschalter schaltet sofort, ohne Verzögerung");
    m.run(6000);
    check(m.type(8, 6) == "BRIDGE", "und bleibt, trotz Dauer 3000 (" + m.type(8, 6) + ")");
}

// Rules | Timer switches (SwitchController: Zeitschalter gesperrt bis Verzögerung + Dauer, TriggerController
// schaltet nach der Dauer zurück)
GRUNTZ_TEST_DATA(feature_timer_switch) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.set(4, 2, "SWITCH_TIME");
    m.add("TileTriggerSwitch", 4, 2);
    m.set(8, 6, "BRIDGE_LO");
    m.trigger(8, 6, {Mini::link(4, 2)}, 0, 3000);
    m.start();
    const int32_t g = m.ready(2, 2);
    m.order(g, 4, 2);
    m.run_until(5000, [&] { return m.type(8, 6) == "BRIDGE"; });
    m.order(g, 5, 3);  // gleich wieder runter vom Schalter
    const long long off = m.run_until(3000, [&] { return m.info(g).tile == (TilePos{5, 3}); });
    check(off >= 0 && m.type(4, 2) == "SWITCH_TIME_LO", "Zeitschalter bleibt nach dem Verlassen gesperrt (unten)");
    const long long back = m.run_until(5000, [&] { return m.type(8, 6) == "BRIDGE_LO"; }) + off;
    check(back >= 2900 && back <= 3100, "Zeitschalter: Brücke nach 3000 ms wieder unten (" + num(back) + " ms)");
    m.run(100);
    check(m.type(4, 2) == "SWITCH_TIME", "Zeitschalter nach Ablauf wieder frei (" + m.type(4, 2) + ")");
}

// Rules | Orange and red switches (SwitchController: rot schaltet alle roten Pyramiden, orange gibt gesperrte
// orange Schalter frei und löst sie aus)
GRUNTZ_TEST_DATA(feature_orange_red_switch) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.set(4, 2, "SWITCH_RSTEP");
    m.add("TileTriggerSwitch", 4, 2);
    m.set(9, 1, "PYRAMID_RED");
    m.set(11, 8, "PYRAMID_RED");
    m.set(4, 6, "SWITCH_ORANGE");
    WwdObject& orange = m.add("TileTriggerSwitch", 4, 6);
    orange.move_rect.left = Mini::link(8, 8);
    m.set(8, 8, "SWITCH_ORANGE_LO");
    m.add("TileTriggerSwitch", 8, 8);
    m.set(12, 4, "BRIDGE_LO");
    m.trigger(12, 4, {Mini::link(8, 8)});
    m.start();
    const int32_t g = m.ready(2, 2);
    m.walk(g, 4, 2);
    check(m.type(9, 1) == "PYRAMID_RED_LO" && m.type(11, 8) == "PYRAMID_RED_LO",
          "roter Schalter: alle roten Pyramiden unten");
    m.walk(g, 4, 6);
    check(m.type(8, 8) == "SWITCH_ORANGE" && m.type(12, 4) == "BRIDGE",
          "oranger Schalter: gesperrter oranger Schalter frei, seine Brücke hoch (" + m.type(8, 8) + ")");
}

// Rules | Secret switches and secret tiles (SwitchController: Geheimschalter mit Ton SECRETSWITCH; TileSecretTrigger
// setzt eine feste Kachel)
GRUNTZ_TEST_DATA(feature_secret_switch) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.set(4, 2, "SWITCH_SECRET");
    m.add("TileTriggerSwitch", 4, 2);
    m.set(9, 5, "WATER");
    WwdObject& t = m.add("TileSecretTrigger", 9, 5);
    t.smarts = m.tile_id("BRIDGE");
    t.move_rect.left = Mini::link(4, 2);
    m.start();
    const int32_t g = m.ready(2, 2);
    m.game.take_events();
    m.order(g, 4, 2);
    bool sound = false;
    m.run_until(5000, [&] {
        for (const GameEvent& e : m.game.take_events())
            if (e.sound.find("SECRETSWITCH") != std::string::npos) sound = true;
        return m.type(9, 5) == "BRIDGE";
    });
    check(m.type(9, 5) == "BRIDGE", "Geheimschalter setzt die feste Kachel (Wasser -> Brücke)");
    check(sound, "Ton GAME/SOUNDZ/SECRETSWITCH");
}

// Rules | Switches that need an item (SwitchController: Kontrollpunktschalter mit smarts = verlangter Gegenstand)
GRUNTZ_TEST_DATA(feature_item_switch) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.grunt(2, 6, "GAUNTLETZ");
    m.set(5, 4, "SWITCH_CHECK");
    m.add("TileTriggerSwitch", 5, 4).smarts = pickup_index("GAUNTLETZ");
    m.set(10, 4, "PYRAMID_CHECK");
    m.trigger(10, 4, {Mini::link(5, 4)});
    m.start();
    const int32_t a = m.ready(2, 2), b = m.ready(2, 6);
    m.walk(a, 5, 4);
    check(m.type(5, 4) == "SWITCH_CHECK", "ohne Gauntletz bleibt der Schalter oben");
    m.walk(a, 4, 2);
    m.walk(b, 5, 4);
    check(m.type(5, 4) == "SWITCH_CHECK_LO" && m.type(10, 4) == "PYRAMID_CHECK_LO",
          "mit Gauntletz: Schalter unten, Pyramide weg (" + m.type(10, 4) + ")");
}

// Rules | Pyramids toggled by switches (TileToggles: PYRAMID_ONE fest <-> PYRAMID_ONE_LO begehbar)
GRUNTZ_TEST_DATA(feature_pyramid) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.set(4, 2, "SWITCH_YSTEP");
    m.add("TileTriggerSwitch", 4, 2);
    m.set(8, 2, "PYRAMID_ONE");
    m.trigger(8, 2, {Mini::link(4, 2)});
    m.start();
    const int32_t g = m.ready(2, 2);
    check(!m.order(g, 8, 2) || m.info(g).tile != (TilePos{8, 2}), "Pyramide oben ist fest");
    m.walk(g, 4, 2);
    check(m.type(8, 2) == "PYRAMID_ONE_LO", "Schalter: Pyramide unten");
    m.walk(g, 8, 2);
    check(m.info(g).tile == (TilePos{8, 2}), "über die abgesenkte Pyramide laufen");
}

// Rules | Checkpoint switch and flag (CheckpointFlagController: Fahne, wenn alle Kontrollpunktschalter unten sind)
GRUNTZ_TEST_DATA(feature_checkpoint) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.set(4, 2, "SWITCH_CHECK");
    m.add("TileTriggerSwitch", 4, 2);
    m.add("CheckpointTrigger", 7, 5).move_rect.left = Mini::link(4, 2);
    m.start();
    const int32_t g = m.ready(2, 2);
    m.game.take_events();
    m.order(g, 4, 2);
    bool flag = false, rise = false;
    m.run_until(5000, [&] {
        for (const GameEvent& e : m.game.take_events()) {
            if (e.kind == GameEventKind::Checkpoint && e.x == tile_center(7) && e.y == tile_center(5)) flag = true;
            if (e.sound.find("FLAGRISE") != std::string::npos) rise = true;
        }
        return flag;
    });
    check(flag && rise, "Kontrollpunkt: Fahne bei (7,5) mit Ton FLAGRISE");
}

// Rules | Grunts enter through a wormhole (GruntController.init: Entrance ONE, TELEPORT_TIME 4600 + 1770 ms)
GRUNTZ_TEST_DATA(feature_entrance) {
    Mini m(game_dir);
    m.grunt(3, 3);
    m.start();
    const int32_t g = m.game.grunt_at(TilePos{3, 3});
    bool voice = false;
    for (const GameEvent& e : m.game.take_events())
        if (e.kind == GameEventKind::Voice && e.sound.find("VOICES/ENTRANCEZ/") == 0) voice = true;
    bool entrance = false;
    for (const GruntPose& p : m.game.poses())
        if (p.id == g && p.action == GruntAction::Entrance && p.entrance_kind == "ONE") entrance = true;
    const long long ready = m.run_until(10000, [&] { return m.idle(g); });
    check(entrance && voice, "Eintritt durch das Wurmloch (ENTRANCEZ/ONE) mit Eintrittsstimme");
    check(ready >= 6360 && ready <= 6380, "Eintritt dauert 6370 ms (" + num(ready) + ")");
}

// Objects | Giant rocks break as a whole (GiantRockController: alle 9 Kacheln aus den Rechtecken)
GRUNTZ_TEST_DATA(feature_giant_rock) {
    Mini m(game_dir);
    m.grunt(2, 5, "GAUNTLETZ");
    for (int y = 4; y <= 6; ++y)
        for (int x = 6; x <= 8; ++x) m.set(x, y, "GROCK");
    WwdObject& r = m.add("GiantRock", 7, 5);
    const int32_t floor = m.tile_id("DEF");
    for (WwdRect* rc : {&r.move_rect, &r.hit_rect, &r.attack_rect}) rc->left = rc->top = rc->right = floor;
    m.start();
    const int32_t g = m.ready(2, 5);
    m.walk(g, 6, 5, 30000, kUse);
    int broken = 0;
    for (int y = 4; y <= 6; ++y)
        for (int x = 6; x <= 8; ++x) broken += m.tile(x, y) == floor;
    check(broken == 9, "Riesenfels bricht mit einem Schlag ganz (" + num(broken) + " von 9 Kacheln)");
}

// Teil von Objects | Brickz: Gauntletz nimmt den obersten Ziegel (BrickzController.break). Die Zeile zählt erst mit
// Legen (Werkzeug BRICK) und den Farben, siehe feature_brickz_lay.
GRUNTZ_TEST_DATA(feature_brickz_break) {
    Mini m(game_dir);
    m.grunt(2, 2, "GAUNTLETZ");
    m.set(5, 2, "BRICKZ_N");
    m.add("Brickz", 5, 2);
    m.start();
    const int32_t g = m.ready(2, 2);
    m.walk(g, 5, 2, 20000, kUse);
    check(m.rules.type_name(m.tile(5, 2)).compare(0, 7, "BRICKZ_") != 0, "Ziegel gebrochen (" + m.type(5, 2) + ")");
}

// Objects | Covered items revealed by tools (HiddenPickupController: Gegenstand unter Fels erscheint nach dem Bruch)
GRUNTZ_TEST_DATA(feature_covered_item) {
    Mini m(game_dir);
    m.grunt(2, 2, "GAUNTLETZ");
    m.set(5, 2, "ROCK");
    m.add("CoveredPowerup", 5, 2).powerup = pickup_index("COIN");
    m.start();
    const int32_t g = m.ready(2, 2);
    check(m.game.hidden_items() == 1, "Münze liegt verdeckt unter dem Fels");
    m.walk(g, 5, 2, 20000, kUse);
    bool shown = false;
    for (const Game::Item& it : m.game.items())
        if (it.item == "COIN" && it.tile == (TilePos{5, 2})) shown = true;
    check(shown && m.game.hidden_items() == 0, "nach dem Bruch liegt die Münze sichtbar auf der Kachel");
}

// Combat | Stamina recharge (AttackController.chargeStamina: nach dem Werkzeug 0, 20 Stufen über itemRecharge)
GRUNTZ_TEST_DATA(feature_stamina) {
    Mini m(game_dir);
    m.grunt(2, 2, "GAUNTLETZ");
    m.set(4, 2, "ROCK");
    m.start();
    const int32_t g = m.ready(2, 2);
    m.walk(g, 4, 2, 20000, kUse);
    const int after = m.info(g).stamina;
    const ToolInfo& ti = tool_info("GAUNTLETZ");
    const int recharge = ti.item_recharge ? ti.item_recharge : ti.recharge;
    const long long full = m.run_until(uint32_t(recharge + 2000), [&] { return m.info(g).stamina == 20; });
    check(after < 20, "nach dem Werkzeug ist die Ausdauer verbraucht (" + num(after) + ")");
    const long long expect = (20 - after) * recharge / 20;  // je Stufe itemRecharge / 20
    check(full >= expect - 20 && full <= expect + 20, "Ausdauer erholt sich in Stufen zu itemRecharge/20 (" +
                                                          num(recharge) + " ms für 20): erwartet " + num(expect) +
                                                          ", gemessen " + num(full));
}

// Karte 3381: Ein Linksklick auf den nächsten Fels, solange der Handschuh nachlädt, tut nichts (Dizgruntled
// ToolController.useTool: stamina < 20 -> false). Dafür steht der blaue Ausdauerbalken über dem Grunt (Pose und Bild);
// nach dem Nachladen bricht derselbe Klick den Fels.
GRUNTZ_TEST_DATA(feature_stamina_blocks_tool) {
    Mini m(game_dir);
    m.grunt(2, 2, "GAUNTLETZ");
    m.set(4, 2, "ROCK");
    m.set(3, 3, "ROCK");
    m.start();
    const int32_t g = m.ready(2, 2);
    m.walk(g, 4, 2, 20000, kUse);
    const int32_t rock = m.tile(3, 3);
    m.order(g, 3, 3, kUse);
    m.run(1000);
    int pose_stamina = 20;
    for (const GruntPose& p : m.game.poses())
        if (p.id == g) pose_stamina = p.stamina;
    check(m.tile(3, 3) == rock, "Klick während des Nachladens bricht den Fels nicht");
    check(pose_stamina < 20, "Pose trägt die Ausdauer für den Balken (" + num(pose_stamina) + ")");
    SpriteCache sprites(m.data);
    bool frames = true;
    for (int s = 0; s <= 20; ++s) frames = frames && sprites.image(grunt_stamina_image(s)) != nullptr;
    check(frames, "GRUNTSTAMINASPRITE hat alle 21 Bilder");
    m.run_until(4000, [&] { return m.info(g).stamina == 20; });
    m.order(g, 3, 3, kUse);
    m.run_until(4000, [&] { return m.tile(3, 3) != rock; });
    check(m.tile(3, 3) != rock, "nach dem Nachladen bricht derselbe Klick den Fels");
}

// Combat | Death animations by cause (TileController.checkTileDeath, DeathController DEATH_TIMES)
GRUNTZ_TEST_DATA(feature_death_kinds) {
    struct Case {
        const char* tile;
        const char* kind;
        int ms;
    };
    // Kachel unter dem stehenden Grunt wechselt (wie eine abgesenkte Brücke): Wasser SINK, Loch HOLE, Wand EXPLODE.
    const Case cases[] = {{"BRIDGE_LO", "SINK", 1850}, {"HOLE", "HOLE", 1300}, {"METAL", "EXPLODE", 480}};
    for (const Case& c : cases) {
        Mini m(game_dir);
        m.grunt(2, 2);
        m.start();
        const int32_t g = m.ready(2, 2);
        m.game.set_tile(TilePos{2, 2}, m.tile_id(c.tile));
        std::string kind;
        m.run_until(6000, [&] {
            for (const GruntPose& p : m.game.poses())
                if (p.id == g && p.action == GruntAction::Death) kind = p.death_kind;
            return !kind.empty();
        });
        const long long gone = m.run_until(10000, [&] {
            GruntInfo i;
            return !m.game.grunt(g, i);
        });
        check(kind == c.kind, std::string(c.tile) + ": Todesart " + c.kind + " (" + kind + ")");
        check(gone >= c.ms - 20 && gone <= c.ms + 20,
              std::string(c.kind) + " dauert " + num(c.ms) + " ms (" + num(gone) + ")");
    }
}

// Display | Light images (Dizgruntled rez/getImageRez.ts: Lichtbild = Farbe vom Code, Farbindex als Deckkraft)
GRUNTZ_TEST(feature_light_images) {
    PidImage img;
    img.width = 2;
    img.height = 1;
    img.pixels = {255, 128};
    img.opaque = {1, 1};
    const Sprite light = Sprite::from_light(img, rgb(0, 200, 0));
    Surface s(2, 1);
    s.clear(rgb(100, 0, 0));
    s.blit(light, 0, 0);
    check(s.pixels()[0] == rgb(0, 200, 0), "Index 255: volle Lichtfarbe");
    const uint32_t mid = s.pixels()[1];
    check(
        ((mid >> 16) & 0xff) > 45 && ((mid >> 16) & 0xff) < 55 && ((mid >> 8) & 0xff) > 95 && ((mid >> 8) & 0xff) < 105,
        "Index 128: halb Licht, halb Grund");
}

// Scheinwerfer (Karte 3538): Gruntz.exe hellt den Grund auf, statt eine Farbe darüber zu legen. Stufe = Farbindex
// des Lichtbilds / 16, Grund je Farbanteil auf 4 Bit (Mitte des Schritts), mal 1 + 2 * 16 * Stufe / 255. Index 168 auf
// (49, 8, 16) ergibt auf RGB565 (123, 16, 49), wie am Original in Level 17 gemessen.
GRUNTZ_TEST(feature_spotlight_blend) {
    PidImage img;
    img.width = 3;
    img.height = 1;
    img.pixels = {168, 42, 168};
    img.opaque = {1, 1, 0};
    const Sprite light = Sprite::from_brighten(img);
    Surface s(3, 1);
    s.clear(rgb(49, 8, 16));
    s.blit(light, 0, 0);
    check(s.pixels()[0] == rgb(126, 18, 54), "Stufe 10: 2,25-fach");
    check(s.pixels()[1] == rgb(70, 10, 30), "Stufe 2: 1,25-fach");
    check(s.pixels()[2] == rgb(49, 8, 16), "durchsichtig: Grund bleibt");
    s.clear(rgb(255, 200, 100));
    s.blit(light, 0, 0);
    check(s.pixels()[0] == rgb(255, 255, 234), "oben bei 255 begrenzt");
}

// Regenwolke (Gruntz.exe FUN_0054f5f0, Farbe 0x202020): Stufe 10 lässt vom 4-Bit-Anteil ein Drittel und hebt um 21.
GRUNTZ_TEST(feature_rain_cloud_shade) {
    PidImage img;
    img.width = 2;
    img.height = 1;
    img.pixels = {168, 168};
    img.opaque = {1, 0};
    Surface s(2, 1);
    s.clear(rgb(57, 146, 16));
    s.blit(Sprite::from_darken(img), 0, 0);
    check(s.pixels()[0] == rgb(37, 69, 21), "Stufe 10 auf (57,146,16)");
    check(s.pixels()[1] == rgb(57, 146, 16), "durchsichtig: Grund bleibt");
}

// Items | Coins (PickupController: Münze zählt für den Bootybildschirm; LevelTotals zählt sichtbare und verdeckte)
GRUNTZ_TEST_DATA(feature_coins) {
    Mini m(game_dir);
    m.grunt(2, 2, "GAUNTLETZ");
    m.icon(4, 2, "GAME_INGAMEICONZ_POWERUPZ_COIN");
    m.set(7, 2, "ROCK");
    m.add("CoveredPowerup", 7, 2).powerup = pickup_index("COIN");
    const LevelTotals totals = count_level_totals(m.level);
    m.start();
    const int32_t g = m.ready(2, 2);
    check(totals.coins == 2, "Münzen im Level: sichtbar und verdeckt zusammen 2 (" + num(totals.coins) + ")");
    m.walk(g, 4, 2);
    check(m.game.coins() == 1, "erste Münze aufgehoben: 1");
    m.walk(g, 7, 2, 20000, kUse);
    m.walk(g, 7, 2);
    check(m.game.coins() == 2, "verdeckte Münze freigelegt und aufgehoben: 2 (" + num(m.game.coins()) + ")");
}

// Items | Secret letters W, A, R, P (Pickup.ts REWARDS SECRETW..SECRETP, Zählung für Booty und Geheimlevel)
GRUNTZ_TEST_DATA(feature_secret_letters) {
    Mini m(game_dir);
    m.grunt(2, 2);
    const char* letters[] = {"W", "A", "R", "P"};
    for (int i = 0; i < 4; ++i) m.icon(4 + 2 * i, 2, std::string("GAME_INGAMEICONZ_SECRET") + letters[i]);
    const LevelTotals totals = count_level_totals(m.level);
    m.start();
    const int32_t g = m.ready(2, 2);
    for (int i = 0; i < 4; ++i) m.walk(g, 4 + 2 * i, 2);
    std::string got = m.game.secret_letters();
    std::sort(got.begin(), got.end());
    check(totals.letters == 4, "Geheimbuchstaben im Level: 4 (" + num(totals.letters) + ")");
    check(got == "APRW", "alle vier Buchstaben eingesammelt (" + m.game.secret_letters() + ")");
}

// Sound | Grunt voices (select, command, pickup, death): Pfade aus GruntVoices.ts, alle in GRUNTZ.VRZ vorhanden
GRUNTZ_TEST_DATA(feature_voices) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.icon(4, 2, "GAME_INGAMEICONZ_TOOLZ_SHOVEL");
    for (int y = 5; y <= 7; ++y)  // eingeschlossene Kachel (10,6): kein Weg
        for (int x = 9; x <= 11; ++x)
            if (x != 10 || y != 6) m.set(x, y, "METAL");
    m.start();
    const int32_t g = m.ready(2, 2);
    std::vector<std::string> said;
    auto collect = [&] {
        for (const GameEvent& e : m.game.take_events())
            if (e.kind == GameEventKind::Voice) said.push_back(e.sound);
    };
    auto heard = [&](const char* prefix) {
        for (const std::string& s : said)
            if (s.compare(0, std::string(prefix).size(), prefix) == 0) return true;
        return false;
    };
    m.game.take_events();
    m.game.select(g);
    collect();
    check(heard("VOICES/ACKNOWLEDGE/SELECTGRUNT"), "Auswahl: SELECTGRUNT");
    m.game.command_move(tile_center(4), tile_center(2));
    collect();
    check(heard("VOICES/ACKNOWLEDGE/GOODCOMMAND"), "Laufbefehl: GOODCOMMAND");
    m.run_until(5000, [&] {
        collect();
        return heard("VOICES/PICKUPZ/");
    });
    check(heard("VOICES/PICKUPZ/SHOVELZPICKUP"),
          "Aufheben: VOICES/PICKUPZ/SHOVELZPICKUP (PickupController.getSoundName)");
    m.run_until(3000, [&] { return m.idle(g); });
    m.game.command_move(tile_center(10), tile_center(6));
    collect();
    check(heard("VOICES/ACKNOWLEDGE/BADCOMMAND"), "unerreichbares Ziel: BADCOMMAND");
    m.game.set_tile(m.info(g).tile, m.tile_id("METAL"));  // DeathController: EXPLODE spricht, HOLE nicht
    m.run_until(3000, [&] {
        collect();
        return false;
    });
    bool death = false, all_exist = true;
    for (const std::string& s : said) {
        death |= s.compare(0, 20, "VOICES/DEATHZ/EXPLOD") == 0;
        all_exist &= m.data.voices() != nullptr && m.data.voices()->find(s) != nullptr;
    }
    std::string all;
    for (const std::string& s : said) all += s + " ";
    check(death, "Tod durch Wand: VOICES/DEATHZ/EXPLODE (" + all + ")");
    check(all_exist, "alle " + num(static_cast<long long>(said.size())) + " Stimmen liegen in GRUNTZ.VRZ");
}

// Interface | Scroll with keys and screen edge (LevelPlay: 400 Pixel je Sekunde, Bildrand 8 Pixel, nur mit echter Maus)
GRUNTZ_TEST_DATA(feature_scroll) {
    const GameData data(game_dir);
    LevelPlay play(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr);
    play.set_camera(100, 100);
    LevelInput keys;
    keys.scroll_right = true;
    keys.scroll_down = true;
    for (int t = 0; t < 500; t += 10) play.update(10, keys);
    check(play.cam_x() == 300 && play.cam_y() == 300,
          "Pfeiltasten: 500 ms nach rechts unten = 200 Pixel (" + num(play.cam_x()) + ", " + num(play.cam_y()) + ")");
    LevelInput edge;
    edge.pointer.x = 3;
    edge.pointer.y = 240;
    for (int t = 0; t < 250; t += 10) play.update(10, edge);
    check(play.cam_x() == 300, "Maus am Rand ohne echte Maus im Vordergrund: kein Scrollen");
    edge.edge_scroll = true;
    for (int t = 0; t < 250; t += 10) play.update(10, edge);
    check(play.cam_x() == 200, "Maus am linken Rand: 250 ms = 100 Pixel nach links (" + num(play.cam_x()) + ")");
    edge.pointer.x = 320;
    for (int t = 0; t < 250; t += 10) play.update(10, edge);
    check(play.cam_x() == 200, "Maus in der Mitte: steht");
}

// Videoaufnahme (Karte 3915): die Kamera gleitet dem gewählten Grunt nach, ohne zu springen.
GRUNTZ_TEST_DATA(feature_ease_camera) {
    const GameData data(game_dir);
    LevelPlay play(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr);
    play.update(7000, LevelInput());
    for (const GruntInfo& g : play.game().grunts())
        if (g.team == 0) {
            play.game().select(g.id);
            break;
        }
    play.set_camera(0, 0);
    int far_x = 0, far_y = 0, x = 0, y = 0;
    check(play.own_grunt_screen(1, far_x, far_y), "eigener Grunt sichtbar");
    play.ease_camera(33);
    const int first = play.cam_x();
    for (int t = 0; t < 3000; t += 33) play.ease_camera(33);
    check(play.own_grunt_screen(1, x, y), "eigener Grunt nach dem Nachziehen sichtbar");
    check(first < play.cam_x() / 4, "erster Schritt ist ein Bruchteil des Wegs (" + num(first) + ")");
    check(x < far_x && x > 200 && x < 440 && y > 150 && y < 330,
          "Grunt steht nahe der Mitte (" + num(x) + ", " + num(y) + ")");
}

// Interface | Selection marker and health bar (Dizgruntled GruntView.drawSelect: GRUNTSELECTEDSPRITE am Boden,
// Lebensbalken GRUNTHEALTHSPRITE über dem Grunt, sichtbar bei Auswahl)
GRUNTZ_TEST_DATA(feature_selection_marker) {
    const GameData data(game_dir);
    LevelPlay play(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr);
    play.update(7000, LevelInput());
    int gx = 0, gy = 0;
    check(play.own_grunt_screen(1, gx, gy), "eigener Grunt sichtbar");
    Surface plain(640, 480), selected(640, 480);
    play.draw(plain);
    for (const GruntInfo& g : play.game().grunts())
        if (g.team == 0) {
            play.game().select(g.id);
            break;
        }
    play.update(10, LevelInput());
    play.draw(selected);
    long long below = 0, above = 0;
    for (int y = (std::max)(0, gy - 70); y < (std::min)(480, gy + 20); ++y)
        for (int x = (std::max)(0, gx - 30); x < (std::min)(640, gx + 30); ++x) {
            const bool d = plain.pixels()[size_t(y * 640 + x)] != selected.pixels()[size_t(y * 640 + x)];
            (y < gy - 16 ? above : below) += d;
        }
    check(below > 30, "Auswahlmarke am Boden des Grunts (" + num(below) + " Pixel)");
    check(above > 10, "Lebensbalken über dem Grunt (" + num(above) + " Pixel)");
}
