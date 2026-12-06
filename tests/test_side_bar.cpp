// Seitenleiste und Mauszeiger im Level (Karte 3263, engine/flow/side_bar.h). Lage der Bilder nach Dizgruntled
// draw/SideBar.ts; geprüft wird die Bedienung über Session und LevelPlay und dass die Leiste den Spielstand zeigt.
#include <string>

#include "check.h"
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

// Interface | In-game menu: Reiter Game der Seitenleiste, Pause hält das Spiel an und lässt es weiterlaufen, Quit
// führt ins Menü. Die Leiste nimmt 160 Pixel, Klicks darauf gehen nicht ins Spielfeld.
GRUNTZ_TEST_DATA(ui_side_bar_game_tab) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    SessionInput idle;
    for (int t = 0; t < 1000; t += 20) s.update(20, idle);
    LevelPlay& lp = *s.level();
    check(lp.play_w() == 480 && lp.side_bar() != nullptr, "Spielfeld 480 Pixel breit, Leiste rechts");
    check(lp.side_bar()->tab() == SideBar::Tab::Gruntz, "erst Reiter Gruntz");
    check(!click_button(s, "PAUSE") || !s.paused(), "Pause wirkt nur im Reiter Game");
    check(click_button(s, "TAB:GAMETAB") && lp.side_bar()->tab() == SideBar::Tab::Game, "Klick auf den Reiter Game");

    check(click_button(s, "PAUSE") && s.paused(), "Pause angeklickt: angehalten");
    const uint32_t t0 = lp.game().time_ms();
    for (int t = 0; t < 1000; t += 20) s.update(20, idle);
    check(lp.game().time_ms() == t0, "in der Pause steht die Spielzeit");
    check(click_button(s, "PAUSE") && !s.paused(), "nochmal Pause: weiter");
    for (int t = 0; t < 1000; t += 20) s.update(20, idle);
    check(lp.game().time_ms() - t0 >= 980, "Spielzeit läuft wieder (" + num(lp.game().time_ms() - t0) + ")");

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
    b.powerup = pickup_index("COIN");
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
    bar.draw(after, 480, m.game, 0);
    const long long a = region_sum(before, cx - 12, cy - 12, 24, 24), z = region_sum(after, cx - 12, cy - 12, 24, 24);
    check(a != z, "Chip der Schaufel auf Platz 0 gezeichnet (" + num(a) + " -> " + num(z) + ")");
    check(region_sum(after, 0, 0, 480, 480) == 0, "links der Leiste bleibt das Bild unberührt");
}

// Interface | Mauszeiger: Werkzeug des gewählten Grunts (GAME/IMAGEZ/CURSORZ/<WERKZEUG>Z), sonst der Zeiger.
GRUNTZ_TEST_DATA(ui_tool_cursor) {
    const GameData data(game_dir);
    LevelPlay lp(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr, true);
    check(lp.cursor_set() == "GAME/IMAGEZ/CURSORZ/POINTER", "ohne Auswahl: Zeiger");
    int32_t id = 0;
    for (const GruntInfo& g : lp.game().grunts())
        if (g.team == 0 && !id) id = g.id;
    check(lp.game().give_tool(id, "SHOVEL"), "Grunt bekommt eine Schaufel");
    lp.game().select_rect(0, 0, lp.view().width(), lp.view().height());
    check(lp.cursor_set() == "GAME/IMAGEZ/CURSORZ/SHOVELZ", "Schaufel gewählt: " + lp.cursor_set());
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
    check(region_sum(a, 585, 385, 30, 30) != region_sum(b, 585, 385, 30, 30),
          "Zeiger über der Leiste gezeichnet (Schaufel " + num(ptr->width) + "x" + num(ptr->height) + " Versatz " +
              num(ptr->offset_x) + "," + num(ptr->offset_y) + ", Hand " + num(hand->width) + "x" + num(hand->height) +
              " Versatz " + num(hand->offset_x) + "," + num(hand->offset_y) + ")");
}
