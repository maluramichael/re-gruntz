// Automatische Tests für Anzeige und Steuerung, unsichtbar und ohne Spieldaten (re-playbook HANDBUCH.md Abschnitt 22,
// nach templates/tests/test_display.cpp). Fenster unsichtbar, Eingaben per SendMessage an genau dieses Fenster, nie
// ClipCursor, SendInput oder exklusives Vollbild. Nicht übernommen, weil re-gruntz das nicht hat: Kamera-Drehung (8)
// und D3D9-Geräteverlust (9, Ausgabe über GDI).
#include <windows.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <tuple>
#include <vector>

#include <re/perf.h>

#include "check.h"
#include "core/background.h"
#include "flow/pointer.h"
#include "gfx/surface.h"
#include "platform/gdi_blit_win32.h"
#include "platform/window.h"

using namespace gruntz;
using gruntz::test::check;

namespace {
constexpr bool kVisible = true;  // Window: sichtbar angefordert (im Hintergrundmodus außerhalb der Bildschirme)
constexpr bool kHidden = false;  // Window: nie sichtbar, nur für Tests am Fenster
std::string n(long long v) {
    return std::to_string(v);
}
}  // namespace

// 1. Skalierung (HANDBUCH.md Abschnitt 5 und 22): 10-%-Regel und 25-%-Grenze, Tabelle für 640x480.
GRUNTZ_TEST(display_scale_table) {
    struct Case {
        int w, h, scale;  // 0 = gebrochen
        const char* why;
    };
    const Case cases[] = {
        {800, 600, 1, "roh 1,25: abrunden auf 1"},
        {1280, 720, 0, "roh 1,5: aufrunden ragte über, abrunden verlöre 33 %, also gebrochen"},
        {1366, 768, 0, "roh 1,6: gebrochen"},
        {1600, 900, 2, "roh 1,875: aufrunden, 960 Zeilen ragen 6,7 % über 900"},
        {1920, 1080, 2, "roh 2,25: abrunden auf 2"},
        {2000, 855, 0, "roh 1,78: gebrochen"},
        {2560, 1080, 2, "roh 2,25: 2"},
        {2560, 1440, 3, "roh 3: genau"},
        {3440, 1440, 3, "roh 3: 3"},
        {3840, 2160, 4, "roh 4,5: abrunden auf 4 (5 ragte 11 % über)"},
    };
    for (const Case& c : cases) {
        const ViewFit f = fit_view(c.w, c.h, 640, 480, kIntegerScale);
        check(f.scale == c.scale, n(c.w) + "x" + n(c.h) + ": Faktor " + n(f.scale) + ", " + c.why);
    }
}

// 2. Maus zurück: die Mitte eines Bildpixels im Fenster landet wieder auf genau diesem Bildpixel.
GRUNTZ_TEST(display_mouse_roundtrip) {
    const int sizes[][2] = {{1600, 900}, {1280, 720}, {3840, 2160}};
    for (const auto& wh : sizes) {
        const ViewFit f = fit_view(wh[0], wh[1], 640, 480, kIntegerScale);
        bool ok = true;
        for (int sx : {0, 100, f.view_w - 1})
            for (int sy : {0, 50, f.view_h - 1}) {
                const int wx = f.dest_x + (2 * sx + 1) * f.dest_w / (2 * f.view_w);
                const int wy = f.dest_y + (2 * sy + 1) * f.dest_h / (2 * f.view_h);
                int x = -1, y = -1;
                window_to_surface(wx, wy, f, x, y);
                ok = ok && x == sx && y == sy;
            }
        check(ok, n(wh[0]) + "x" + n(wh[1]) + ": Fensterpunkt -> Bildpixel trifft die Ecken und die Mitte");
    }
}

// 3. Fenster und randlos am unsichtbaren Fenster: Stil und Lage, zurück mit alter Zeichenfläche. Nie exklusiv.
GRUNTZ_TEST(display_window_modes) {
    Window window("display_window_modes", 320, 240, kHidden);
    HWND h = window.handle();
    RECT before = {};
    GetClientRect(h, &before);
    window.set_mode(Window::Mode::Borderless);
    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoA(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi);
    RECT r = {};
    GetWindowRect(h, &r);
    check((GetWindowLongA(h, GWL_STYLE) & WS_POPUP) != 0 && (GetWindowLongA(h, GWL_STYLE) & WS_CAPTION) == 0,
          "randlos: WS_POPUP ohne Titelleiste");
    check(EqualRect(&r, &mi.rcMonitor) != 0, "randlos: Fenster deckt den Monitor");
    check(!IsWindowVisible(h), "Testfenster bleibt unsichtbar");
    window.set_mode(Window::Mode::Windowed);
    RECT c = {};
    GetClientRect(h, &c);
    check((GetWindowLongA(h, GWL_STYLE) & WS_CAPTION) != 0, "Fenster: mit Titelleiste");
    check(c.right == before.right && c.bottom == before.bottom, "Fenster: alte Zeichenfläche " + n(before.right) + "x" +
                                                                    n(before.bottom) + " (" + n(c.right) + "x" +
                                                                    n(c.bottom) + ")");
}

// 4. Alt+Enter (Abschnitt 7): einmal umschalten, gehalten nicht nochmal, hin und her statt im Kreis, Enter keine
//    Taste, WM_SYSCHAR verschluckt, Enter allein bleibt Taste.
GRUNTZ_TEST(display_alt_enter) {
    Window window("display_alt_enter", 160, 120, kHidden);
    HWND h = window.handle();
    const LPARAM alt = LPARAM(1) << 29, repeat = LPARAM(1) << 30;
    SendMessageA(h, WM_SYSKEYDOWN, VK_RETURN, alt);
    check(window.take_fullscreen_toggle(), "Alt+Enter schaltet um");
    check(window.mode() == Window::Mode::Borderless, "Fenster -> eingestellter Vollbildmodus (randlos)");
    check(!window.key_down(VK_RETURN), "Enter von Alt+Enter ist keine Taste");
    SendMessageA(h, WM_SYSKEYDOWN, VK_RETURN, alt | repeat);
    check(!window.take_fullscreen_toggle() && window.mode() == Window::Mode::Borderless,
          "gehalten: kein zweites Umschalten");
    SendMessageA(h, WM_SYSKEYDOWN, VK_RETURN, alt);
    check(window.take_fullscreen_toggle() && window.mode() == Window::Mode::Windowed,
          "zweiter Druck: zurück ins Fenster");
    check(SendMessageA(h, WM_SYSCHAR, VK_RETURN, alt) == 0, "WM_SYSCHAR mit Enter verschluckt (kein Warnton)");
    SendMessageA(h, WM_KEYDOWN, VK_RETURN, 0);
    check(window.key_down(VK_RETURN), "Enter allein bleibt eine Taste");
}

// 5. Mausfang als Entscheidung (Abschnitt 8): erst nach Klick scharf, frei bei Alt+Tab, Fokusverlust, Fenster ziehen,
//    im Menü kein Rechteck, Rechteck in der Zeichenfläche. Das unsichtbare Fenster ist nie vorne, ClipCursor fällt aus.
GRUNTZ_TEST(display_mouse_capture) {
    Window window("display_mouse_capture", 320, 240, kHidden);
    HWND h = window.handle();
    window.set_mouse_capture(true);  // Level: fangen erlaubt
    check(!window.capture_armed(), "vor dem ersten Klick nicht gefangen (Titelleiste bleibt greifbar)");
    SendMessageA(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(10, 10));
    check(window.capture_armed(), "Klick in die Zeichenfläche: gefangen");
    SendMessageA(h, WM_ACTIVATE, WA_INACTIVE, 0);
    check(!window.capture_armed(), "WA_INACTIVE (Alt+Tab): frei");
    SendMessageA(h, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(10, 10));
    check(window.capture_armed(), "Rechtsklick macht auch scharf");
    SendMessageA(h, WM_KILLFOCUS, 0, 0);
    check(!window.capture_armed(), "WM_KILLFOCUS: frei");
    SendMessageA(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(10, 10));
    SendMessageA(h, WM_ENTERSIZEMOVE, 0, 0);
    check(!window.capture_armed(), "WM_ENTERSIZEMOVE (Fenster ziehen): frei");
    SendMessageA(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(10, 10));
    check(!window.capture_target(false).has_value(), "nicht vorne: kein ClipCursor");
    window.set_mouse_capture(false);  // Menü
    check(!window.capture_target(true).has_value(), "Menü: kein Rechteck");
    window.set_mouse_capture(true);
    POINT o = {0, 0};
    ClientToScreen(h, &o);
    RECT c = {};
    GetClientRect(h, &c);
    const std::optional<RECT> t = window.capture_target(true);
    check(t && t->left == o.x && t->top == o.y && t->right == o.x + c.right && t->bottom == o.y + c.bottom,
          "Rechteck ist genau die Zeichenfläche in Bildschirmkoordinaten");
}

// 6. Ränder als Pixelproben (Abschnitt 6): 640x480-Menü in einem 1280x720-Fenster. Das Bild ist 853x480 (gebrochen,
//    Faktor 1,5), das Menü steht ab x = 106. Rand unscharf: getönt und dunkler als der Inhalt; schwarz: 0.
GRUNTZ_TEST(display_borders) {
    const ViewFit f = fit_view(1280, 720, 640, 480, kIntegerScale);
    check(f.view_w == 853 && f.view_h == 480 && f.dest_w == 1280 && f.dest_h == 720,
          "1280x720: Bild 853x480 auf das ganze Fenster");
    const int x0 = (f.view_w - 640) / 2;
    const uint32_t red = rgb(192, 0, 0);
    for (bool blur : {true, false}) {
        Surface s(f.view_w, f.view_h);
        s.clear(rgb(0, 0, 0));
        s.fill_rect(x0, 0, 640, 480, red);
        if (blur) s.fill_backdrop(x0, 0, 640, 480);
        const uint32_t edge = s.pixels()[size_t(240) * size_t(f.view_w) + 20];
        const uint32_t inside = s.pixels()[size_t(240) * size_t(f.view_w) + size_t(f.view_w / 2)];
        check(inside == red, std::string(blur ? "unscharf" : "schwarz") + ": Bildmitte unverändert");
        if (blur)
            check(edge != 0 && ((edge >> 16) & 0xff) > 0 && ((edge >> 16) & 0xff) < 192,
                  "unscharfer Rand: getönt und dunkler als der Inhalt");
        else
            check(edge == 0, "schwarzer Rand: schwarz");
        check(s.pixels()[size_t(240) * size_t(f.view_w) + size_t(x0)] == red &&
                  s.pixels()[size_t(240) * size_t(f.view_w) + size_t(x0 - 1)] != red,
              "Bildkante genau bei x = " + n(x0));
    }
}

// 7. Eingaben: Taste, Mausrad, Fokusverlust löscht alle Tasten (auch Alt).
GRUNTZ_TEST(display_input) {
    Window window("display_input", 320, 240, kHidden);
    HWND h = window.handle();
    SendMessageA(h, WM_KEYDOWN, 'W', 0);
    check(window.key_down('W'), "W gedrückt");
    SendMessageA(h, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
    check(window.take_wheel() == 1 && window.take_wheel() == 0, "Mausrad eine Raste, danach keine");
    SendMessageA(h, WM_SYSKEYDOWN, VK_MENU, LPARAM(1) << 29);
    check(window.key_down(VK_MENU), "Alt gedrückt");
    SendMessageA(h, WM_KILLFOCUS, 0, 0);
    check(!window.key_down('W') && !window.key_down(VK_MENU), "Fokusverlust: alle Tasten los");
}

// Karte 3515: '[' ']' '-' '+' kommen als getipptes Zeichen (WM_CHAR), egal auf welcher Taste es liegt. Die
// Nachrichtenfolgen sind die, die Windows auf US- bzw. deutscher Tastatur schickt.
GRUNTZ_TEST(display_typed_bar_keys) {
    Window window("display_typed_bar_keys", 160, 120, kHidden);
    HWND h = window.handle();
    using Keys = std::vector<int>;
    const LPARAM repeat = LPARAM(1) << 30;
    const auto stroke = [&](WPARAM vk, int ch) {
        SendMessageA(h, WM_KEYDOWN, vk, 0);
        if (ch) SendMessageA(h, WM_CHAR, WPARAM(ch), 0);
        const Keys got = window.take_keys();
        SendMessageA(h, WM_KEYUP, vk, 0);
        window.take_keys();
        return got;
    };
    const auto has = [](const Keys& k, int code) { return std::find(k.begin(), k.end(), code) != k.end(); };

    // US: die Tasten rechts neben P und neben der 0.
    check(stroke(VK_OEM_4, '[') == Keys{VK_NONAME, VK_OEM_4}, "US '['");
    check(stroke(VK_OEM_6, ']') == Keys{VK_NONAME, VK_OEM_6}, "US ']'");
    check(stroke(VK_OEM_MINUS, '-') == Keys{VK_NONAME, VK_OEM_MINUS}, "US '-'");
    check(stroke(VK_OEM_PLUS, '=') == Keys{VK_NONAME, VK_OEM_PLUS}, "US '=' zählt wie '+'");
    // Deutsch: auf denselben Tastencodes liegen ß und ´ (tot, ohne Zeichen), '+' hat eine eigene Taste.
    check(stroke(VK_OEM_4, 0xDF) == Keys{VK_NONAME}, "deutsches ß ist kein '['");
    check(stroke(VK_OEM_6, 0) == Keys{VK_NONAME}, "deutsches ´ ist kein ']'");
    check(stroke(VK_OEM_PLUS, '+') == Keys{VK_NONAME, VK_OEM_PLUS}, "deutsches '+'");
    check(stroke(VK_OEM_PLUS, '*') == Keys{VK_NONAME}, "Umschalt+'+' ist '*', nichts für die Leiste");
    // Ziffernblock: ein Zeichen, nicht doppelt (sonst stünde in der Adresse beim Beitreten "--").
    check(stroke(VK_SUBTRACT, '-') == Keys{VK_NONAME, VK_OEM_MINUS}, "Ziffernblock -");
    check(stroke(VK_ADD, '+') == Keys{VK_NONAME, VK_OEM_PLUS}, "Ziffernblock +");
    check(stroke('A', 'a') == Keys{'A'}, "Buchstaben bleiben Tastencodes");
    SendMessageA(h, WM_CHAR, '[', repeat);
    check(window.take_keys().empty(), "gehalten (Wiederholung) zählt nicht nochmal");

    // Deutsch AltGr+8 und AltGr+9: Windows meldet Strg und Alt, die Ziffer und das Zeichen.
    for (const auto& [digit, ch, code] : {std::tuple<int, int, int>{'8', '[', VK_OEM_4}, {'9', ']', VK_OEM_6}}) {
        SendMessageA(h, WM_KEYDOWN, VK_CONTROL, 0);
        SendMessageA(h, WM_KEYDOWN, VK_MENU, LPARAM(1) << 24);
        SendMessageA(h, WM_KEYDOWN, WPARAM(digit), 0);
        SendMessageA(h, WM_CHAR, WPARAM(ch), 0);
        check(!window.ctrl_down(), "AltGr ist kein Strg");
        const Keys got = window.take_keys();
        check(got == Keys{code}, std::string("AltGr+") + char(digit) + ": nur das Zeichen " + char(ch));
        SendMessageA(h, WM_KEYUP, VK_CONTROL, 0);
        SendMessageA(h, WM_KEYUP, VK_MENU, 0);
        check(!has(window.take_keys(), digit), "AltGr zuerst losgelassen: die Ziffer kommt nicht nach");
        SendMessageA(h, WM_KEYUP, WPARAM(digit), 0);
        window.take_keys();
    }
    SendMessageA(h, WM_KEYDOWN, VK_CONTROL, 0);
    SendMessageA(h, WM_KEYDOWN, '8', 0);
    check(window.ctrl_down() && window.take_keys() == Keys{'8'}, "Strg+8 allein bleibt (Gruppe zuweisen)");
}

// Typed characters for the chat: only while wanted, by the character and not the key, repeats too.
GRUNTZ_TEST(display_typed_text) {
    Window window("display_typed_text", 160, 120, kHidden);
    HWND h = window.handle();
    const auto type = [&](const std::string& text) {
        for (const char c : text) SendMessageA(h, WM_CHAR, WPARAM(uint8_t(c)), 0);
    };
    type("before");
    check(window.take_text().empty(), "nothing while it is off");
    window.set_text_input(true);
    type("Hi [1]\r\b\x1b\xe4~");
    SendMessageA(h, WM_CHAR, 'o', LPARAM(1) << 30);
    window.set_text_input(true);
    const std::string got = window.take_text();
    check(got == "Hi [1]~o", "printable characters and repeats: " + got);
    check(window.take_text().empty(), "taken once");
    type("rest");
    window.set_text_input(false);
    check(window.take_text().empty(), "switched off: what was not read is gone");
}

// 10. Hintergrundmodus (Abschnitt 18): ein sichtbar angefordertes Fenster kommt nie nach vorne, wird nie Vollbild und
//     fängt die Maus nie.
GRUNTZ_TEST(display_background_never_foreground) {
    if (!background_mode()) {
        check(true, "nur im Hintergrundmodus geprüft (tools/build.py setzt GRUNTZ_BACKGROUND)");
        return;
    }
    HWND before = GetForegroundWindow();
    Window window("display_background", 320, 240, kVisible);
    for (int i = 0; i < 10; ++i) {
        window.pump_messages();
        Sleep(20);
    }
    check(!MonitorFromWindow(window.handle(), MONITOR_DEFAULTTONULL),
          "Fenster auf keinem Bildschirm (blitzt nicht auf)");
    check(GetForegroundWindow() != window.handle(), "Fenster nie im Vordergrund");
    check(GetForegroundWindow() == before, "Vordergrund unverändert");
    SendMessageA(window.handle(), WM_SYSKEYDOWN, VK_RETURN, LPARAM(1) << 29);
    check(window.mode() == Window::Mode::Windowed, "Alt+Enter wirkungslos");
    SendMessageA(window.handle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(10, 10));
    check(!window.capture_target(true).has_value(), "Maus nie fangen");
}

// 10b. Klick auf das Taskleistensymbol (WM_ACTIVATE) holt das Hintergrundfenster auf den Hauptbildschirm, Schließen
//      schickt es wieder weg und beendet den Lauf nicht (HANDBUCH.md Abschnitt 18).
GRUNTZ_TEST(display_background_reveal) {
    if (!background_mode()) {
        check(true, "nur im Hintergrundmodus geprüft (tools/build.py setzt GRUNTZ_BACKGROUND)");
        return;
    }
    Window window("display_background_reveal", 320, 240, kVisible);
    window.pump_messages();
    check(!MonitorFromWindow(window.handle(), MONITOR_DEFAULTTONULL), "vorher auf keinem Bildschirm");
    SendMessageA(window.handle(), WM_ACTIVATE, WA_ACTIVE, 0);
    check(MonitorFromWindow(window.handle(), MONITOR_DEFAULTTONULL) != nullptr, "nach dem Klick auf dem Bildschirm");
    SendMessageA(window.handle(), WM_CLOSE, 0, 0);
    check(window.pump_messages() && !MonitorFromWindow(window.handle(), MONITOR_DEFAULTTONULL),
          "Schließen schickt es weg, der Lauf geht weiter");
    SendMessageA(window.handle(), WM_CLOSE, 0, 0);
    check(!window.pump_messages(), "Schließen eines nicht aufgeholten Fensters beendet wie vorher");
}

// Harte Speichergrenze (HANDBUCH.md Abschnitt 18, Karte 3419): main() steckt das Testprogramm in ein Job Object mit
// JOB_OBJECT_LIMIT_PROCESS_MEMORY (Vorgabe 4096 MB, im 32-Bit-Build auf den Höchstwert von SIZE_T gekappt).
GRUNTZ_TEST(test_memory_limit_active) {
    char value[32];
    const DWORD n = GetEnvironmentVariableA("GRUNTZ_TEST_MEM_MB", value, sizeof(value));
    const unsigned long long mb = n > 0 && n < sizeof(value) ? std::strtoull(value, nullptr, 10) : 4096;
    if (mb == 0) {
        check(true, "GRUNTZ_TEST_MEM_MB=0: Grenze abgeschaltet");
        return;
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info = {};
    const bool ok =
        QueryInformationJobObject(nullptr, JobObjectExtendedLimitInformation, &info, sizeof(info), nullptr) != 0;
    const unsigned long long want =
        (std::min)(mb * 1024 * 1024, static_cast<unsigned long long>(static_cast<SIZE_T>(-1)));
    // Windows rundet auf ganze Seiten ab (CI, 32 Bit: 0xFFFFFFFF wird 0xFFFFF000).
    const unsigned long long got = info.ProcessMemoryLimit;
    check(ok && (info.BasicLimitInformation.LimitFlags & JOB_OBJECT_LIMIT_PROCESS_MEMORY) && got <= want &&
              want - got < 4096,
          "Job Object begrenzt den Prozess auf " + std::to_string(info.ProcessMemoryLimit / (1024 * 1024)) + " MB");
}

// The display is put on the presented picture only: inside its rectangle it shows, everywhere else and in the game's
// picture nothing changes.
GRUNTZ_TEST(display_performance_overlay) {
    Surface frame(320, 240);
    frame.clear(rgb(20, 120, 40));
    re::perf::Display perf;
    perf.set_level(re::perf::Level::Detailed);
    for (int i = 0; i < 40; ++i) perf.frame(i / 60.0);
    const re::perf::Image* image = perf.image(640, 480);
    check(image != nullptr, "detailed: a picture");
    if (!image) return;

    Surface plain(640, 480), shown(640, 480);
    const auto present = [&](Surface& out, const re::perf::Image* overlay) {
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
        bi.bmiHeader.biWidth = out.width();
        bi.bmiHeader.biHeight = -out.height();
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        HDC dc = CreateCompatibleDC(nullptr);
        HBITMAP bitmap = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        HGDIOBJ before = SelectObject(dc, bitmap);
        gdi_blit(dc, frame, RECT{0, 0, 640, 480}, overlay);
        GdiFlush();
        for (int i = 0; i < out.width() * out.height(); ++i)
            out.pixels()[i] = static_cast<uint32_t*>(bits)[i] & 0xFFFFFFu;
        SelectObject(dc, before);
        DeleteObject(bitmap);
        DeleteDC(dc);
    };
    present(plain, nullptr);
    present(shown, image);
    const RECT box = {image->x, image->y, image->x + image->width * image->scale,
                      image->y + image->height * image->scale};
    int inside = 0, outside = 0;
    for (int y = 0; y < 480; ++y)
        for (int x = 0; x < 640; ++x) {
            const bool differs = plain.pixels()[y * 640 + x] != shown.pixels()[y * 640 + x];
            const POINT p = {x, y};
            (PtInRect(&box, p) ? inside : outside) += differs ? 1 : 0;
        }
    check(inside > (box.right - box.left) * (box.bottom - box.top) / 2 && outside == 0,
          "only the display's rectangle differs: " + n(inside) + " inside, " + n(outside) + " outside");
}
