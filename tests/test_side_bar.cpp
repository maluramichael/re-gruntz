// Seitenleiste und Mauszeiger im Level (Karte 3263, engine/flow/side_bar.h). Lage der Bilder nach Dizgruntled
// draw/SideBar.ts; geprüft wird die Bedienung über Session und LevelPlay und dass die Leiste den Spielstand zeigt.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>

#include "assets/exe_strings.h"
#include "check.h"
#include "core/file.h"
#include "flow/level_play.h"
#include "flow/session.h"
#include "flow/side_bar.h"
#include "gfx/surface.h"
#include "mini_level.h"
#include "scene/sprite_cache.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

// Linksklick (Drücken, Loslassen) an (x, y), danach ein Bild ohne Taste.
void click(Session& s, int x, int y) {
    SessionInput in;
    in.pointer.x = x;
    in.pointer.y = y;
    in.pointer.left = true;
    s.update(20, in);
    in.pointer.left = false;
    s.update(20, in);
}

bool click_button(Session& s, const std::string& name) {
    int x = 0, y = 0;
    ScriptStep step;
    step.kind = ScriptStep::Kind::Button;
    step.text = name;
    if (!s.locate(step, x, y)) return false;
    click(s, x, y);
    return true;
}

// Summe der Farbwerte in einem Rechteck (Bildvergleich vorher/nachher).
long long region_sum(const Surface& s, int x0, int y0, int w, int h) {
    long long sum = 0;
    for (int y = y0; y < y0 + h; ++y)
        for (int x = x0; x < x0 + w; ++x) sum += s.pixels()[y * s.width() + x] & 0xFFFFFF;
    return sum;
}

}  // namespace

// Interface | In-game menu: Ein Level beginnt auf dem Reiter Game; Pause hält das Spiel an ("Game Paused", Knopf
// "Resume Game") und lässt es weiterlaufen, Optionz und Help öffnen die Menüseiten über dem Level, Quit führt ins Menü.
// Die Leiste nimmt 160 Pixel, Klicks darauf gehen nicht ins Spielfeld.
GRUNTZ_TEST_DATA(ui_side_bar_game_tab) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    const SessionInput idle;
    for (int t = 0; t < 1000; t += 20) s.update(20, idle);
    LevelPlay& lp = *s.level();
    check(lp.play_w() == 480 && lp.side_bar() != nullptr, "Spielfeld 480 Pixel breit, Leiste rechts");
    check(lp.side_bar()->tab() == SideBar::Tab::Game, "Start auf dem Reiter Game");
    check(click_button(s, "TAB:GRUNTZTAB") && lp.side_bar()->tab() == SideBar::Tab::Gruntz,
          "Klick auf den Reiter Gruntz");
    check(!click_button(s, "PAUSE") || !s.paused(), "Pause wirkt nur im Reiter Game");
    check(click_button(s, "TAB:GAMETAB") && lp.side_bar()->tab() == SideBar::Tab::Game, "Klick auf den Reiter Game");

    // Gelbe Pixel der Meldung "Game Paused" mitten im Spielfeld.
    auto paused_text = [&] {
        Surface sh(640, 480);
        s.draw(sh);
        int n = 0;
        for (int y = 218; y < 262; ++y)
            for (int x = 150; x < 330; ++x) n += sh.pixels()[size_t(y) * 640 + size_t(x)] == rgb(255, 255, 0);
        return n;
    };
    const int running = paused_text();
    Surface pause_off(640, 480), pause_on(640, 480);
    s.draw(pause_off);
    check(click_button(s, "PAUSE") && s.paused(), "Pause angeklickt: angehalten");
    s.draw(pause_on);
    check(paused_text() > running + 800, "\"Game Paused\" gelb im Spielfeld (" + num(paused_text()) + " Pixel)");
    check(region_sum(pause_off, 480, 213, 160, 24) != region_sum(pause_on, 480, 213, 160, 24),
          "Knopf wird zu \"Resume Game\"");
    const uint32_t t0 = lp.game().time_ms();
    for (int t = 0; t < 1000; t += 20) s.update(20, idle);
    check(lp.game().time_ms() == t0, "in der Pause steht die Spielzeit");
    check(click_button(s, "PAUSE") && !s.paused(), "nochmal Pause: weiter");
    for (int t = 0; t < 1000; t += 20) s.update(20, idle);
    check(lp.game().time_ms() - t0 >= 980, "Spielzeit läuft wieder (" + num(lp.game().time_ms() - t0) + ")");

    // Optionz: die Optionsseite des Menüs über dem Level, das Spiel steht; "Back" führt zurück.
    check(click_button(s, "OPTIONZ") && s.frontend().over_level() && s.frontend().page() == Frontend::Page::Options &&
              !s.game_cursor(),
          "Optionz: Optionsseite über dem Level");
    const uint32_t t1 = lp.game().time_ms();
    for (int t = 0; t < 500; t += 20) s.update(20, idle);
    check(lp.game().time_ms() == t1, "solange steht das Spiel");
    const int sound = s.frontend().options().sound;
    check(click_button(s, "SOUND-") && s.frontend().options().sound == sound - 10, "Einstellung wirkt");
    check(click_button(s, "BACK") && !s.frontend().over_level() && s.mode() == Session::Mode::Level,
          "Back: zurück ins Level");
    // Help: die Hilfeseite, ein Klick schließt sie.
    for (int t = 0; t < 100; t += 20) s.update(20, idle);
    check(click_button(s, "HELP") && s.frontend().over_level() && s.frontend().state() == Frontend::State::Help,
          "Help: Hilfeseite über dem Level");
    for (int t = 0; t < 100; t += 20) s.update(20, idle);
    click(s, 100, 100);
    check(!s.frontend().over_level() && s.mode() == Session::Mode::Level && lp.game().selection().empty(),
          "Klick: zurück ins Level, ohne Befehl");
    SessionInput f1;
    f1.keys = {112};  // F1
    s.update(20, f1);
    check(s.frontend().over_level(), "F1 öffnet die Hilfe ebenso");
    for (int t = 0; t < 100; t += 20) s.update(20, idle);
    SessionInput esc;
    esc.escape = true;
    s.update(20, esc);
    s.update(20, idle);
    check(!s.frontend().over_level() && !lp.quit_dialog() && s.level(), "Esc schließt die Seite, ohne Rückfrage");
    for (int t = 0; t < 100; t += 20) s.update(20, idle);

    // Rahmen über die ganze Leiste: wählt nichts aus (die Maus über der Leiste geht nicht ans Spielfeld).
    lp.game().clear_selection();
    SessionInput drag;
    drag.pointer.x = 500;
    drag.pointer.y = 300;
    drag.pointer.left = true;
    s.update(20, drag);
    drag.pointer.x = 630;
    drag.pointer.y = 470;
    s.update(20, drag);
    drag.pointer.left = false;
    s.update(20, drag);
    check(lp.game().selection().empty(), "Ziehen auf der Leiste wählt keinen Grunt");

    check(click_button(s, "QUIT") && s.mode() == Session::Mode::Frontend, "Quit: zurück ins Menü");
}

// Interface | Sidebar: tool and toy icons: die Grunt-Maschine im Reiter Resource zeigt, was ein Megaphon gebracht hat.
GRUNTZ_TEST_DATA(ui_side_bar_machine_icons) {
    Mini m(game_dir, 16, 8);
    m.grunt(2, 2);
    m.set(13, 6, "ROCK");
    WwdObject& b = m.add("CoveredPowerup", 13, 6);
    b.powerup = pickup_index("MEGAPHONEZ");
    b.points = pickup_index("SHOVEL");
    b.score = 0;
    m.icon(5, 2, "GAME_INGAMEICONZ_MEGAPHONEZ");
    m.start();
    const int32_t g = m.ready(2, 2);
    SpriteCache sprites(m.data);
    SideBar bar(sprites);
    bar.set_tab(SideBar::Tab::Resource);
    Surface before(640, 480), after(640, 480);
    bar.draw(before, 480, m.game, 0);
    // Platz 0 (Reihe 0, Spalte 0): Mitte der Leiste (560, 240) + (-39, 188).
    const int cx = 560 - 39, cy = 240 + 188;
    m.order(g, 5, 2);
    check(m.run_until(5000, [&] { return !m.game.machine_slots()[0].empty(); }) >= 0, "Schaufel in der Maschine");
    m.run(1000);  // Chip fällt 1000 ms auf seinen Platz
    bar.draw(after, 480, m.game, 0);
    const long long a = region_sum(before, cx - 12, cy - 12, 24, 24), z = region_sum(after, cx - 12, cy - 12, 24, 24);
    check(a != z, "Chip der Schaufel auf Platz 0 gezeichnet (" + num(a) + " -> " + num(z) + ")");
    check(region_sum(after, 0, 0, 480, 480) == 0, "links der Leiste bleibt das Bild unberührt");
}

// Interface | Mauszeiger: Werkzeug des gewählten Grunts (GAME/IMAGEZ/CURSORZ/<WERKZEUG>Z), wo er damit etwas tun
// kann, sonst die Hand (mehr dazu in test_mouse.cpp).
GRUNTZ_TEST_DATA(ui_tool_cursor) {
    const GameData data(game_dir);
    LevelPlay lp(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr, kWithBar);
    check(lp.cursor_set() == "GAME/IMAGEZ/CURSORZ/POINTER", "ohne Auswahl: Zeiger");
    int32_t id = 0;
    for (const GruntInfo& g : lp.game().grunts())
        if (g.team == 0 && !id) id = g.id;
    check(lp.game().give_tool(id, "SHOVEL"), "Grunt bekommt eine Schaufel");
    lp.game().select(id);
    check(lp.cursor_set() == "GAME/IMAGEZ/CURSORZ/POINTER", "Schaufel gewählt, Zeiger unbekannt: Hand");
    LevelInput t;
    t.tool_key = true;
    lp.update(20, t);
    check(lp.cursor_set() == "GAME/IMAGEZ/CURSORZ/SHOVELZ", "vorgemerkt: " + lp.cursor_set());
    // Gezeichnet über Spielfeld und Leiste.
    Surface a(640, 480), b(640, 480);
    lp.draw(a);
    PointerInput p;
    p.x = 600;
    p.y = 400;
    lp.bar_input(p);
    lp.draw(b);
    SpriteCache sprites(data);
    const Sprite* ptr = sprites.frame("GAME/IMAGEZ/CURSORZ/SHOVELZ", 1);
    const Sprite* hand = sprites.frame("GAME/IMAGEZ/CURSORZ/POINTER", 1);
    check(ptr && hand, "Zeigerbilder da");
    if (!ptr || !hand) return;
    check(region_sum(a, 585, 385, 30, 30) != region_sum(b, 585, 385, 30, 30),
          "Zeiger über der Leiste gezeichnet (Schaufel " + num(ptr->width) + "x" + num(ptr->height) + " Versatz " +
              num(ptr->offset_x) + "," + num(ptr->offset_y) + ", Hand " + num(hand->width) + "x" + num(hand->height) +
              " Versatz " + num(hand->offset_x) + "," + num(hand->offset_y) + ")");
}

// Interface | Chip aus der Maschine ziehen: Drücken auf den Chip, Loslassen im Spielfeld meldet Platz und Stelle.
GRUNTZ_TEST_DATA(ui_side_bar_chip_drag) {
    Mini m(game_dir, 16, 8);
    m.grunt(2, 2);
    m.set(13, 6, "ROCK");
    WwdObject& b = m.add("CoveredPowerup", 13, 6);
    b.powerup = pickup_index("MEGAPHONEZ");
    b.points = pickup_index("SHOVEL");
    b.score = 0;
    m.icon(5, 2, "GAME_INGAMEICONZ_MEGAPHONEZ");
    m.start();
    const int32_t g = m.ready(2, 2);
    m.order(g, 5, 2);
    m.run_until(5000, [&] { return !m.game.machine_slots()[0].empty(); });
    SpriteCache sprites(m.data);
    SideBar bar(sprites);
    bar.set_tab(SideBar::Tab::Resource);
    PointerInput p;
    p.x = 560 - 39;
    p.y = 240 + 188;
    bar.update(p, 480, m.game);  // scharf machen (Taste los)
    p.left = true;
    bar.update(p, 480, m.game);
    check(bar.dragging() < 0, "fallender Chip lässt sich noch nicht greifen");
    m.run(1000);
    p.left = false;
    bar.update(p, 480, m.game);
    p.left = true;
    bar.update(p, 480, m.game);
    check(bar.dragging() == 0, "Chip auf Platz 0 gegriffen");
    p.x = 100;
    p.y = 120;
    bar.update(p, 480, m.game);
    p.left = false;
    bar.update(p, 480, m.game);
    int slot = -1, x = 0, y = 0;
    check(bar.take_drop(slot, x, y) && slot == 0 && x == 100 && y == 120 && bar.dragging() < 0,
          "abgelegt bei (100, 120)");
    check(!bar.take_drop(slot, x, y), "Ablage nur einmal gemeldet");
}

// Interface | Help books with in-game text: Text aus der Stringtabelle von Gruntz.exe (Nummer = smarts des
// InGameText), erscheint 1160 ms nach dem Aufheben, hält das Spiel an, ein Klick schließt ihn.
GRUNTZ_TEST_DATA(ui_help_book) {
    const std::vector<uint8_t> exe = read_file(path_join(game_dir, "Gruntz.exe"));
    check(exe_string(exe, 32771) == "Gruntz", "Stringtabelle: 32771 ist der Spielname");
    check(exe_string(exe, 1).empty() && exe_string(std::vector<uint8_t>(64, 0), 32771).empty(),
          "unbekannt oder kein PE: leer");

    const GameData data(game_dir);
    LevelPlay lp(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr, kWithBar);
    const WwdObject* book = nullptr;
    for (const WwdObject& o : lp.level().main_plane().objects)
        if (o.logic == "InGameText" && !book) book = &o;
    check(book != nullptr,
          "Level 1 hat ein Hilfebuch" +
              (book ? " (Kachel " + num(book->x / 32) + "," + num(book->y / 32) + ")" : std::string()));
    if (!book) return;
    check(!exe_string(exe, uint32_t(book->smarts)).empty(), "Text " + num(book->smarts) + " steht in der Exe");
    int32_t id = 0;
    for (const GruntInfo& g : lp.game().grunts())
        if (g.team == 0 && !id) id = g.id;
    const LevelInput idle;
    for (int t = 0; t < 3000; t += 20) lp.update(20, idle);  // Eintritt abwarten
    check(lp.game().place_grunt(id, tile_at(book->x, book->y), true), "Grunt aufs Hilfebuch gesetzt");
    int waited = 0;
    while (lp.help_text().empty() && waited < 3000) {
        lp.update(20, idle);
        waited += 20;
    }
    check(!lp.help_text().empty(), "Hilfetext erscheint nach " + num(waited) + " ms");
    check(waited >= 1140 && waited <= 1200, "nach rund 1160 ms (Dizgruntled HELP_DELAY)");
    const uint32_t t0 = lp.game().time_ms();
    for (int t = 0; t < 1000; t += 20) lp.update(20, idle);
    check(lp.game().time_ms() == t0, "Spiel steht, solange der Text offen ist");
    LevelInput click = idle;
    click.pointer.x = 200;
    click.pointer.y = 200;
    click.pointer.left = true;
    lp.update(20, click);
    check(lp.help_text().empty(), "Klick schließt den Text");
    click.pointer.left = false;
    lp.update(20, click);
    check(lp.game().time_ms() > t0, "Spiel läuft weiter");
}

// Interface | Minimap oben in der Leiste: auf allen Seiten außer Game; Teamfarben, Maßstab und Rahmen wie im Original
// (Level 1: 3 Pixel je Kachel ab (512, 17)), Klick setzt den Ausschnitt.
GRUNTZ_TEST_DATA(ui_minimap) {
    const GameData data(game_dir);
    LevelPlay lp(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr, kWithBar);
    PointerInput p;
    p.x = 600;
    p.y = 105;
    p.left = true;
    const int cx = lp.cam_x(), cy = lp.cam_y();
    LevelPlay::MinimapRect m;
    check(!lp.minimap_rect(m), "Reiter Game: keine Karte");
    lp.bar_input(p);
    check(lp.cam_x() == cx && lp.cam_y() == cy, "dort setzt ein Klick den Ausschnitt nicht");
    p.left = false;
    lp.bar_input(p);
    lp.side_bar()->set_tab(SideBar::Tab::Gruntz);
    check(lp.minimap_rect(m) && m.x == 512 && m.y == 17 && m.w == 96 && m.h == 96 && m.scale == 3, "Lage und Maßstab");
    Surface s(640, 480);
    lp.draw(s);
    auto at = [&](int tx, int ty) { return s.pixels()[size_t(17 + 3 * ty + 1) * 640 + size_t(512 + 3 * tx + 1)]; };
    // Farben aus der Aufnahme des Originals: Boden, Wasser, eigener Grunt (orange), Gegner (violett), Fläche des Forts.
    check((at(0, 0) >> 16 & 0xFF) > (at(0, 0) & 0xFF) && (at(31, 0) & 0xFF) > (at(31, 0) >> 16 & 0xFF),
          "Boden rötlich, Wasser bläulich");
    check(at(15, 14) == 0xC06000 && at(2, 4) == 0xC06000 && at(4, 23) == 0x600060,
          "Gruntz als Kachel in der Teamfarbe");
    check(at(29, 27) == 0, "Fort: schwarze Fläche");
    // Kamera (220, 220): Kacheln 6 bis 21 sind angeschnitten, der Rahmen liegt bei x 530 und 577, y 35 und 82.
    const uint32_t white = rgb(255, 255, 255);
    check(s.pixels()[50 * 640 + 530] == white && s.pixels()[50 * 640 + 577] == white &&
              s.pixels()[35 * 640 + 550] == white && s.pixels()[82 * 640 + 550] == white,
          "Rahmen um die sichtbaren Kacheln");
    p.left = true;
    lp.bar_input(p);
    check(lp.cam_x() > cx && lp.cam_y() > cy, "Klick unten rechts in die Minimap: Ausschnitt nach unten rechts (" +
                                                  num(cx) + "," + num(cy) + " -> " + num(lp.cam_x()) + "," +
                                                  num(lp.cam_y()) + ")");
}

// Anim | Getragenes Spielzeug: nach dem Aufheben des Wasserballs (Aufhebe-Animation PICKUPS/BEACHBALL vollständig)
// steht das kleine Symbol über dem Grunt (Dizgruntled GruntView.drawToy). Anlass: ein Ball war nicht zu sehen.
GRUNTZ_TEST_DATA(anim_held_toy_icon) {
    Mini m(game_dir, 16, 8);
    m.grunt(2, 2);
    m.icon(4, 2, "GAME_INGAMEICONZ_TOYZ_BEACHBALLZ");
    m.start();
    const int32_t g = m.ready(2, 2);
    m.game.take_events();
    m.walk(g, 4, 2);
    std::string anim;
    m.run_until(3000, [&] {
        for (const GameEvent& e : m.game.take_events())
            if (e.kind == GameEventKind::Pickup) anim = e.animation;
        return !anim.empty();
    });
    SpriteCache sprites(m.data);
    const SpriteClip* clip = sprites.clip("GRUNTZ/IMAGEZ/PICKUPS", anim + ".ANI");
    check(anim == "GRUNTZ/ANIZ/PICKUPS/BEACHBALL" && clip && clip->complete(),
          "Aufhebe-Animation " + anim + " vollständig");
    m.run_until(3000, [&] { return m.idle(g); });
    std::string held;
    for (const GruntPose& p : m.game.poses())
        if (p.id == g) held = p.held_toy;
    check(held == "BEACHBALL", "Grunt trägt den Ball (" + held + ")");
    check(sprites.image("GAME/IMAGEZ/STATUSBAR/TABZ/STATZTAB/SMALLICONZ/FRAME" +
                        std::string(pickup_index(held) < 100 ? "0" : "") + std::to_string(pickup_index(held)) +
                        ".PID") != nullptr,
          "Symbol SMALLICONZ/FRAME" + num(pickup_index(held)) + " vorhanden");
}

namespace {
void level_click(LevelPlay& lp, int x, int y, bool right) {
    LevelInput in;
    in.pointer.x = x;
    in.pointer.y = y;
    lp.update(20, in);
    (right ? in.pointer.right : in.pointer.left) = true;
    lp.update(20, in);
    in.pointer.right = in.pointer.left = false;
    lp.update(20, in);
}
}  // namespace

// Interface | Action Optionz und Spielzeug benutzen (Karte 3258, nach den Hilfetexten in Gruntz.exe): Rechtsklick auf
// den eigenen Grunt öffnet den Kasten, Linksklick auf das Spielzeug merkt es vor (Spielzeugzeiger), der nächste
// Linksklick gibt den Spielzeugbefehl. T merkt das Werkzeug vor und hebt es wieder auf.
GRUNTZ_TEST_DATA(ui_action_optionz) {
    const GameData data(game_dir);
    LevelPlay lp(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr, kWithBar);
    const LevelInput idle;
    for (int t = 0; t < 4000; t += 20) lp.update(20, idle);
    int32_t id = 0;
    for (const GruntInfo& g : lp.game().grunts())
        if (g.team == 0 && !id) id = g.id;
    check(lp.game().give_toy(id, "BEACHBALL") && lp.game().give_tool(id, "SHOVEL"),
          "Grunt hat Wasserball und Schaufel");
    for (int t = 0; t < 1000; t += 20) lp.update(20, idle);
    int gx = 0, gy = 0;
    check(lp.own_grunt_screen(1, gx, gy), "Grunt im Bild");
    level_click(lp, gx, gy, true);
    check(lp.action_grunt() == id, "Rechtsklick auf den Grunt: Action Optionz offen");
    Surface s(640, 480);
    lp.draw(s);
    int bx = 0, by = 0;
    lp.action_box(bx, by);
    level_click(lp, bx + 40 + 12, by + 14 + 12, false);
    check(lp.action_grunt() == 0 && lp.armed() == LevelPlay::Armed::Toy, "Klick aufs Spielzeug: vorgemerkt, Kasten zu");
    check(lp.cursor_set() == "GAME/IMAGEZ/CURSORZ/BEACHBALLZ", "Zeiger ist der Wasserball (" + lp.cursor_set() + ")");
    const size_t before = lp.game().commands().size();
    level_click(lp, gx + 64, gy, false);
    const std::vector<GameCommand>& cmds = lp.game().commands();
    check(lp.armed() == LevelPlay::Armed::None && cmds.size() > before && cmds.back().kind == GameCommand::Kind::Toy,
          "nächster Linksklick: Spielzeugbefehl");
    // Karte 3685: der Grunt geht hin und die Kiste steht wirklich da.
    for (int t = 0; t < 8000; t += 20) lp.update(20, idle);
    int boxes = 0;
    for (const Game::Item& i : lp.game().items()) boxes += i.item == "TOYBOX";
    GruntInfo after;
    check(boxes > 0 && lp.game().grunt(id, after) && after.toy.empty(),
          "Spielzeugkiste liegt, der Grunt ist sie los (" + num(boxes) + ", " + after.toy + ")");
    LevelInput t = idle;
    t.tool_key = true;
    lp.update(20, t);
    check(lp.armed() == LevelPlay::Armed::Tool, "T: Werkzeug vorgemerkt");
    lp.update(20, idle);
    lp.update(20, t);
    check(lp.armed() == LevelPlay::Armed::None, "nochmal T: aufgehoben");
}

// Interface | Sidebar: grunt portraits, health and stamina (Karte 3441): Reiter Statz zeigt je eigenem Grunt eine Zeile
// mit Kopf (grün, gelb, rot nach Schaden), ein Klick auf die Zeile zentriert den Hauptschirm auf den Grunt.
GRUNTZ_TEST_DATA(ui_side_bar_statz_page) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    const SessionInput idle;
    for (int t = 0; t < 3000; t += 20) s.update(20, idle);  // die Gruntz kommen an
    LevelPlay& lp = *s.level();
    std::vector<GruntInfo> own;
    for (const GruntInfo& g : lp.game().grunts())
        if (g.team == 0 && g.alive) own.push_back(g);
    check(!own.empty(), "Level 1 hat eigene Gruntz");
    check(click_button(s, "TAB:STATZTAB") && lp.side_bar()->tab() == SideBar::Tab::Statz, "Klick auf den Reiter Statz");
    // Wie im Original: der Grunt mit der Keule steht in der ersten Zeile, darunter der andere; 15 Zeilen, auch leere.
    GruntInfo top;
    check(lp.game().grunt(lp.side_bar()->statz_grunt(0), top) && top.tool == "CLUB" &&
              lp.side_bar()->statz_grunt(1) != 0 && lp.side_bar()->statz_grunt(2) == 0,
          "Zeilen: erst der Grunt mit der Keule, dann der andere");
    std::reverse(own.begin(), own.end());
    {
        Surface sh(640, 480);
        lp.draw(sh);
        // Leere Zeilen 3 bis 15 sehen aus wie die dritte (Pfeil links und vier dunkle Plätze).
        check(region_sum(sh, 490, 200 + 14 * 18, 24, 18) > 0 &&
                  sh.pixels()[size_t(209 + 14 * 18) * 640 + 550] == sh.pixels()[size_t(209 + 2 * 18) * 640 + 550],
              "15 Zeilen gezeichnet");
    }
    // Kopf der ersten Zeile: bei voller Gesundheit grün, bei wenig Schaden gelb, bei viel rot.
    auto& bar = *lp.side_bar();
    auto head_rgb = [&](int row) {
        Surface sh(640, 480);
        lp.draw(sh);
        int x = 0, y = 0;
        ScriptStep st;
        st.kind = ScriptStep::Kind::Button;
        st.text = "BAR:" + std::to_string(row);
        bar.button_center(st.text, lp.play_w(), x, y);
        const uint32_t c = sh.pixels()[size_t(y) * 640 + size_t(x - 38)];  // Rand des Kopfplatzes (Grundfarbe)
        return std::array<int, 3>{int((c >> 16) & 255), int((c >> 8) & 255), int(c & 255)};
    };
    const int32_t first = own.front().id;
    lp.game().set_health(first, 20);
    s.update(20, idle);
    const auto green = head_rgb(0);
    lp.game().set_health(first, 10);
    s.update(20, idle);
    const auto yellow = head_rgb(0);
    lp.game().set_health(first, 3);
    s.update(20, idle);
    const auto red = head_rgb(0);
    check(green[1] > green[0] && green[1] > green[2],
          "voll: grüner Kopf (" + num(green[0]) + "," + num(green[1]) + "," + num(green[2]) + ")");
    check(yellow[0] > 150 && yellow[1] > 120 && yellow[2] < 100,
          "halb: gelber Kopf (" + num(yellow[0]) + "," + num(yellow[1]) + "," + num(yellow[2]) + ")");
    check(red[0] > red[1] + 60 && red[0] > red[2] + 60,
          "fast tot: roter Kopf (" + num(red[0]) + "," + num(red[1]) + "," + num(red[2]) + ")");
    // Klick auf die Zeile zentriert die Kamera auf den Grunt.
    lp.set_camera(0, 0);
    check(click_button(s, "BAR:0"), "Zeile 0 angeklickt");
    s.update(20, idle);
    int px = 0, py = 0;
    for (const GruntPose& p : lp.poses())
        if (p.id == first) {
            px = p.x;
            py = p.y;
        }
    const WwdPlane& plane = lp.level().main_plane();
    const int ex = std::max(0, std::min(plane.tiles_x * 32 - lp.play_w(), px - lp.play_w() / 2));
    const int ey = std::max(0, std::min(plane.tiles_y * 32 - 480, py - 240));
    check(std::abs(lp.cam_x() - ex) <= 40 && std::abs(lp.cam_y() - ey) <= 40,
          "Hauptschirm zentriert auf den Grunt (Kamera " + num(lp.cam_x()) + "," + num(lp.cam_y()) + " erwartet " +
              num(ex) + "," + num(ey) + ")");
}

// Lage der Reiter wie im Original (Karte 3521, docs/original-vergleich.md): die Bilder stehen ab y 130.
GRUNTZ_TEST_DATA(ui_side_bar_tab_position) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    s.update(16, SessionInput{});
    Surface screen(640, 480);
    s.draw(screen);
    SpriteCache sprites(data);
    const Sprite* tab = sprites.frame("GAME/IMAGEZ/STATUSBAR/TABZ/GRUNTZTAB", 1);
    check(tab && tab->width == 32 && tab->height == 43, "Reiterbild Gruntz 32 x 43");
    if (!tab) return;
    int wrong = 0;
    for (int y = 0; y < tab->height; ++y)
        for (int x = 0; x < tab->width; ++x) {
            const size_t p = size_t(y) * size_t(tab->width) + size_t(x);
            if (tab->opaque[p]) wrong += screen.pixels()[size_t(130 + y) * 640 + size_t(484 + x)] != tab->pixels[p];
        }
    check(wrong == 0, "Reiter Gruntz ab (484, 130), " + std::to_string(wrong) + " Pixel ungleich");
}

// Warpstein-Teile im Reiter Game wie im Original (Karte 3521): in Stage 4 liegen die Teile 1 bis 3 an den gemessenen
// Stellen, im Training ebenso. Dieselben Bilder dort noch einmal darüber gezeichnet ändern nichts.
GRUNTZ_TEST_DATA(ui_side_bar_warpstone_position) {
    const GameData data(game_dir);
    SpriteCache sprites(data);
    const char* dir = "GAME/IMAGEZ/STATUSBAR/TABZ/GAMETAB/WARPSTONE";
    const int at[3][2] = {{503, 14}, {556, 15}, {507, 59}};
    for (const char* path : {"AREA1/WORLDZ/LEVEL4.WWD", "AREA1/WORLDZ/TRAINING4.WWD"}) {
        Session s(data, 640, 480, nullptr);
        s.start_level(path);
        s.update(16, SessionInput{});
        Surface screen(640, 480);
        s.draw(screen);
        Surface again = screen;
        for (int i = 0; i < 3; ++i) {
            const Sprite* sp = sprites.frame(dir, 2 + i);
            check(sp != nullptr, "Warpstein-Teil " + std::to_string(i + 1));
            if (sp) again.blit(*sp, at[i][0], at[i][1]);
        }
        int changed = 0;
        for (int p = 0; p < 640 * 480; ++p) changed += again.pixels()[p] != screen.pixels()[p];
        check(changed == 0, std::string(path) + ": Teile 1 bis 3 an den Stellen des Originals, " +
                                std::to_string(changed) + " Pixel anders");
    }
}
