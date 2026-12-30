// Schaufenster (HANDBUCH.md Abschnitt 31, flow/showcase.h und das Zuschauerfenster platform/window.h): Tempostufen,
// Pausen, Einblendung, Schreibweise der Schalter und das Verhalten der Kachel (Lage, kein Fokus, kein Vollbild, keine
// Mausfalle, Tempotasten). Die Kachel liegt außerhalb aller Bildschirme, der Test bleibt unsichtbar.
#include <windows.h>

#include <optional>
#include <string>

#include <re/background.h>
#include "check.h"
#include "core/background.h"
#include "flow/showcase.h"
#include "platform/window.h"

using namespace gruntz;
using gruntz::test::check;

GRUNTZ_TEST(showcase_speed_steps_and_pacing) {
    check(parse_showcase_speed("1") == 1 && parse_showcase_speed("128") == 128 &&
              parse_showcase_speed("max") == kShowcaseUnlocked && parse_showcase_speed("0") == 1 &&
              parse_showcase_speed("129") == 1 && parse_showcase_speed("schnell") == 1,
          "-showcase-speed: 1 bis 128 oder max, sonst 1");
    int speed = 1;
    std::string path;
    for (int i = 0; i < 9; ++i) {
        speed = showcase_speed_step(speed, 1);
        path += showcase_speed_caption(speed) + " ";
    }
    check(path == "2x 4x 8x 16x 32x 64x 128x max max ", "+ verdoppelt bis 128x, darüber max: " + path);
    check(showcase_speed_step(kShowcaseUnlocked, -1) == 128 && showcase_speed_step(2, -1) == 1 &&
              showcase_speed_step(1, -1) == 1,
          "- halbiert, max fällt auf 128x, nie unter 1x");
    check(showcase_draws_every_step(2) && !showcase_draws_every_step(4), "bis 2x wird jedes Bild gezeichnet");
    check(showcase_present_gap(0.0) == 0.007 && showcase_present_gap(0.01) == 0.02 && showcase_present_gap(1.0) == 0.25,
          "Pause: mindestens 7 ms, doppelt so lang wie das Zeichnen, höchstens 0,25 s");
    check(showcase_step_seconds(50, 1, Scene::Game, Sound::Off) == 0.05 &&
              showcase_step_seconds(50, 5, Scene::Game, Sound::Off) == 0.01 &&
              showcase_step_seconds(50, kShowcaseUnlocked, Scene::Game, Sound::Off) == 0.0,
          "Schrittdauer: 50 ms bei 1x, ein Fünftel bei 5x, bei max keine");
    check(showcase_step_seconds(50, 1, Scene::Movie, Sound::Off) == 0.05 / 16 &&
              showcase_step_seconds(50, 64, Scene::Movie, Sound::Off) == 0.05 / 64 &&
              showcase_step_seconds(50, 1, Scene::Movie, Sound::On) == 0.05,
          "Filme ohne Ton mindestens 16x, mit Ton Originaltempo");
}

GRUNTZ_TEST(showcase_switch_values_and_captions) {
    const std::optional<ShowcaseTile> t = parse_showcase_tile("10,-20,640,480");
    check(t && t->x == 10 && t->y == -20 && t->w == 640 && t->h == 480, "-showcase-window x,y,b,h");
    check(!parse_showcase_tile("10,20,640") && !parse_showcase_tile("1,2,0,480") && !parse_showcase_tile("1,2,3,4,5") &&
              !parse_showcase_tile("a,b,c,d"),
          "-showcase-window: Schreibfehler und leere Fläche gehen nicht");
    check(showcase_caption("Level 5 (9/36)", 0, 4) == "Level 5 (9/36), helps: 0, 4x", "Einblendung im Lauf");
    check(showcase_end_caption(36, 36, 0) == "done, helps: 0", "Schluss, alle Level");
    check(showcase_end_caption(24, 36, 3) == "end, 24 of 36 levels, helps: 3", "Schluss, nicht alle Level");
}

GRUNTZ_TEST(showcase_window_is_a_quiet_tile) {
    // Kachel außerhalb aller Bildschirme: nicht in der Taskleiste, nichts blitzt auf.
    const int left = re::kBackgroundPos, top = re::kBackgroundPos, w = 400, h_tile = 300;
    const re::Rect tile = {left, top, left + w, top + h_tile};
    Window window("showcase", 320, 240, tile);
    const HWND h = window.handle();
    RECT rc;
    GetWindowRect(h, &rc);
    check(rc.left == tile.left && rc.top == tile.top && rc.right == tile.right && rc.bottom == tile.bottom,
          "das Fenster liegt genau auf der Kachel");
    const LONG ex = GetWindowLongA(h, GWL_EXSTYLE);
    check((ex & WS_EX_NOACTIVATE) != 0 && (ex & WS_EX_TOPMOST) == 0 && (ex & WS_EX_APPWINDOW) == 0,
          "ohne Fokus, nicht oben, außerhalb des Bildschirms nicht in der Taskleiste");
    check(window.width() > 0 && window.width() < w && window.height() > 0 && window.height() < h_tile,
          "die Bildfläche ist das Innenmaß der Kachel: " + std::to_string(window.width()) + "x" +
              std::to_string(window.height()));

    // Alt+Enter schaltet nicht um, ein Klick fängt die Maus nicht.
    SendMessageA(h, WM_SYSKEYDOWN, VK_RETURN, (1 << 29));
    window.pump_messages();
    check(window.mode() == re::WindowMode::Windowed, "Alt+Enter ist wirkungslos");
    SendMessageA(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(10, 10));
    SendMessageA(h, WM_LBUTTONUP, 0, MAKELPARAM(10, 10));
    check(!window.capture_target(true), "die Maus wird nie gefangen");

    // Tempotasten: nur beim Drücken (Wiederholung zählt nicht), + und - auch auf dem Ziffernblock.
    SendMessageA(h, WM_KEYDOWN, VK_OEM_PLUS, 0);
    SendMessageA(h, WM_KEYDOWN, VK_OEM_PLUS, (1 << 30));  // gehalten
    SendMessageA(h, WM_KEYDOWN, VK_SUBTRACT, 0);
    SendMessageA(h, WM_KEYDOWN, VK_ADD, 0);
    SendMessageA(h, WM_KEYDOWN, VK_OEM_MINUS, 0);
    SendMessageA(h, WM_KEYDOWN, 'A', 0);
    const std::vector<int> steps = window.take_speed_steps();
    check(steps == std::vector<int>({1, -1, 1, -1}), "Tempotasten: +, -, + und - des Ziffernblocks");
    check(window.take_speed_steps().empty(), "jeder Druck zählt einmal");
}
