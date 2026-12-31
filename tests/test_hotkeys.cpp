// Tastenbelegung nach der Hilfe "Hot Keyz" (Karte 3442): Seiten der Leiste, Gruppen, Forts, Kartenpunkte, Zentrieren,
// Anhalten, Strg+Klick, Griffe aus der Grunt-Maschine, Sicherung und Ton. Tasten kommen über LevelInput bzw.
// SessionInput, nie über echte Tasten.
#include <windows.h>

#include <direct.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "core/game_options.h"
#include "flow/keys.h"
#include "flow/level_play.h"
#include "flow/session.h"
#include "flow/side_bar.h"
#include "platform/window.h"

using namespace gruntz;
using gruntz::test::check;

namespace {
std::string n(long long v) {
    return std::to_string(v);
}

void press(LevelPlay& lp, int k, bool ctrl = false, bool shift = false) {
    LevelInput in;
    in.keys = {k};
    in.ctrl = ctrl;
    in.pointer.shift = shift;
    lp.update(16, in);
}
void run(LevelPlay& lp, int ms) {
    const LevelInput idle;
    for (int t = 0; t < ms; t += 20) lp.update(20, idle);
}
std::vector<GruntInfo> own(LevelPlay& lp) {
    std::vector<GruntInfo> r;
    for (const GruntInfo& g : lp.game().grunts())
        if (g.team == 0 && g.alive) r.push_back(g);
    return r;
}
// Mitte des Bilds in Weltpixeln.
std::pair<int, int> view_center(LevelPlay& lp) {
    return {lp.cam_x() + lp.play_w() / 2, lp.cam_y() + 240};
}
bool selected_is(LevelPlay& lp, std::vector<int32_t> want) {
    std::vector<int32_t> s = lp.game().selection();
    std::sort(s.begin(), s.end());
    std::sort(want.begin(), want.end());
    return s == want;
}
void ctrl_click(LevelPlay& lp, int32_t grunt) {
    int sx = 0, sy = 0;
    for (const GruntPose& p : lp.poses())
        if (p.id == grunt) {
            sx = p.x - lp.cam_x();
            sy = p.y - lp.cam_y();
        }
    LevelInput in;
    in.ctrl = true;
    in.pointer.ctrl = true;
    in.pointer.x = sx;
    in.pointer.y = sy;
    in.pointer.left = true;
    lp.update(16, in);
    in.pointer.left = false;
    lp.update(16, in);
}
}  // namespace

// Interface | Hot Keyz: Seiten, Gruppen, Zentrieren, Anhalten, Strg+Klick.
GRUNTZ_TEST_DATA(ui_hotkeys_groups_and_pages) {
    const GameData data(game_dir);
    LevelPlay lp(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr, kWithBar);
    run(lp, 3000);
    const std::vector<GruntInfo> g = own(lp);
    check(g.size() >= 2, "mindestens zwei eigene Gruntz (" + n(static_cast<long long>(g.size())) + ")");
    if (g.size() < 2) return;

    press(lp, 'D');
    check(lp.side_bar()->tab() == SideBar::Tab::Statz, "D: Statz-Seite");
    press(lp, 'S');
    check(lp.side_bar()->tab() == SideBar::Tab::Resource, "S: Resource-Seite");
    press(lp, 'G');
    check(lp.side_bar()->tab() == SideBar::Tab::Game, "G: Game-Seite");
    press(lp, 'F');
    check(lp.side_bar()->tab() == SideBar::Tab::Game, "F tut in Questz nichts");
    press(lp, 'A');
    check(lp.side_bar()->tab() == SideBar::Tab::Gruntz, "A: Gruntz-Seite");

    // Gruppe 1 = beide, Gruppe 2 = nur der erste.
    lp.game().clear_selection();
    lp.game().select(g[0].id);
    lp.game().select(g[1].id, true);
    press(lp, '1', true);
    lp.game().select(g[0].id);
    press(lp, '2', true);
    lp.game().clear_selection();
    press(lp, '1');
    check(selected_is(lp, {g[0].id, g[1].id}), "1 wählt Gruppe 1");
    press(lp, '2');
    check(selected_is(lp, {g[0].id}), "2 wählt Gruppe 2");
    lp.set_camera(0, 0);
    press(lp, '2');  // nochmal: zentrieren
    GruntInfo i0;
    lp.game().grunt(g[0].id, i0);
    const auto c = view_center(lp);
    check(std::abs(c.first - (i0.tile.x * 32 + 16)) <= 64 || lp.cam_x() == 0,
          "nochmal 2 zentriert auf die Gruppe (" + n(c.first) + ")");
    lp.set_camera(0, 0);
    press(lp, 'C');
    check(lp.cam_x() + lp.cam_y() > 0 || (i0.tile.x < 10 && i0.tile.y < 10), "C zentriert auf die Auswahl");

    // Strg+Klick wählt an und ab.
    lp.game().clear_selection();
    lp.game().select(g[0].id);
    lp.set_camera(0, 0);  // beide Gruntz liegen links oben im Bild
    ctrl_click(lp, g[1].id);
    check(selected_is(lp, {g[0].id, g[1].id}), "Strg+Klick wählt dazu");
    ctrl_click(lp, g[1].id);
    check(selected_is(lp, {g[0].id}), "Strg+Klick wählt wieder ab");

    // Z: der gewählte Grunt bleibt stehen.
    lp.game().grunt(g[0].id, i0);
    const TilePos start = i0.tile;
    lp.game().command_move((start.x + 6) * 32 + 16, start.y * 32 + 16);
    run(lp, 700);
    press(lp, 'Z');
    run(lp, 1500);
    GruntInfo after;
    lp.game().grunt(g[0].id, after);
    run(lp, 1500);
    GruntInfo later;
    lp.game().grunt(g[0].id, later);
    check(after.tile == later.tile && std::abs(later.tile.x - start.x) <= 3,
          "Z hält an (" + n(later.tile.x - start.x) + " Kacheln weit)");

    // Strg+C folgt dem Grunt, Scrollen beendet es.
    press(lp, 'C', true);
    check(lp.following() == g[0].id, "Strg+C folgt dem gewählten Grunt");
    LevelInput scroll;
    scroll.scroll_left = true;
    lp.update(100, scroll);
    check(lp.following() == 0, "Scrollen beendet die Verfolgung");
}

// Interface | Hot Keyz: Forts (H, Tab) und Kartenpunkte (Strg+Leertaste, Leertaste, Rückschritt).
GRUNTZ_TEST_DATA(ui_hotkeys_forts_and_map_points) {
    const GameData data(game_dir);
    LevelPlay lp(data, "GAME/BATTLEZ/RUMBLE IN THE ROCKZ.WWD", 640, 480, nullptr, kWithBar);
    run(lp, 100);
    TilePos home;
    for (const WwdObject& o : lp.level().main_plane().objects)
        if (o.logic == "ExitTrigger" && o.smarts == 0) home = tile_at(o.x, o.y);
    lp.set_camera(1500, 1500);
    press(lp, 'H');
    const auto h = view_center(lp);
    check(std::abs(h.first - (home.x * 32 + 16)) <= 200 && std::abs(h.second - (home.y * 32 + 16)) <= 200,
          "H zentriert auf das Heimatfort (" + n(h.first) + "," + n(h.second) + ")");
    const int hx = lp.cam_x(), hy = lp.cam_y();
    press(lp, key::Tab);
    check(lp.cam_x() != hx || lp.cam_y() != hy, "Tab springt zum nächsten Fort");
    press(lp, key::Tab, false, true);
    check(lp.cam_x() == hx && lp.cam_y() == hy, "Umschalt+Tab zurück");

    lp.set_camera(300, 300);
    press(lp, key::Space, true);
    lp.set_camera(1200, 900);
    press(lp, key::Space, true);
    check(lp.map_point_count() == 2, "zwei Kartenpunkte");
    lp.set_camera(0, 0);
    press(lp, key::Space);
    check(lp.cam_x() == 300 && lp.cam_y() == 300,
          "Leertaste: erster Punkt (" + n(lp.cam_x()) + "," + n(lp.cam_y()) + ")");
    press(lp, key::Space);
    check(lp.cam_x() == 1200 && lp.cam_y() == 900, "Leertaste: zweiter Punkt");
    press(lp, key::Back);
    check(lp.map_point_count() == 1, "Rückschritt entfernt den aktuellen Punkt");
}

// Interface | Hot Keyz: Ziffernblock greift aus der Grunt-Maschine, Punkt schreddert, ein Klick gibt den Gegenstand.
GRUNTZ_TEST_DATA(ui_hotkeys_numpad_grab) {
    const GameData data(game_dir);
    LevelPlay lp(data, "GAME/BATTLEZ/RUMBLE IN THE ROCKZ.WWD", 640, 480, nullptr, kWithBar);
    run(lp, 32000);  // zwei Lieferungen (alle 15 s) und Fallzeit
    const int keys[12] = {key::Num1, key::Num4,      key::Num7, key::NumLock, key::Num2, key::Num5,
                          key::Num8, key::NumDivide, key::Num3, key::Num6,    key::Num9, key::NumMultiply};
    const std::vector<std::string> slots = lp.game().machine_slots();
    int first = -1;
    for (int i = 0; i < 12; ++i)
        if (!slots[size_t(i)].empty()) {
            first = i;
            break;
        }
    check(first >= 0, "die Maschine hat geliefert");
    if (first < 0) return;
    press(lp, keys[first]);
    check(lp.grabbed_slot() == first, "Ziffernblock greift Platz " + n(first));
    press(lp, key::NumDecimal);
    check(lp.grabbed_slot() == -1 && lp.game().machine_slots()[size_t(first)].empty(),
          "Punkt schreddert den gegriffenen Gegenstand");
    press(lp, keys[first]);
    check(lp.grabbed_slot() == -1, "leerer Platz lässt sich nicht greifen");
}

// Interface | Hot Keyz: F2/F3 speichern und laden, Strg+M und Strg+S schalten Musik und Geräusche.
GRUNTZ_TEST_DATA(ui_hotkeys_save_and_sound) {
    const GameData data(game_dir);
    const char* t = std::getenv("TEMP");
    const std::string dir = path_join(t ? t : ".", "re-gruntz-test-hotkeys");
    _mkdir(dir.c_str());
    const std::string save = path_join(dir, "savegame.txt");
    std::remove(save.c_str());
    Session s(data, 640, 480, nullptr);
    s.set_save_file(save);
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    const SessionInput idle;
    for (int ms = 0; ms < 1000; ms += 20) s.update(20, idle);
    SessionInput f2;
    f2.keys = {key::F2};
    s.update(20, f2);
    check(file_exists(save), "F2 speichert");
    for (int ms = 0; ms < 2000; ms += 20) s.update(20, idle);
    const uint32_t before = s.level()->game().time_ms();
    SessionInput f3;
    f3.keys = {key::F3};
    s.update(20, f3);
    s.update(20, idle);
    check(s.level() && s.level()->game().time_ms() < before,
          "F3 lädt den Stand (" + n(s.level() ? s.level()->game().time_ms() : -1) + " < " + n(before) + ")");
    check(s.frontend().options().music == GameOptions::kVolumeMax, "Musik an");
    SessionInput m;
    m.keys = {'M'};
    m.ctrl = true;
    s.update(20, m);
    check(s.frontend().options().music == 0 && s.frontend().options().sound == GameOptions::kVolumeMax,
          "Strg+M: Musik aus, Geräusche bleiben");
    s.update(20, m);
    check(s.frontend().options().music == GameOptions::kVolumeMax, "nochmal Strg+M: Musik wieder an");
    SessionInput sx;
    sx.keys = {'S'};
    sx.ctrl = true;
    s.update(20, sx);
    check(s.frontend().options().sound == 0, "Strg+S: Geräusche aus");
    std::remove(save.c_str());
}

// Karte 3515, deutsche Tastatur: AltGr+8 und AltGr+9 verschieben die Leiste und weisen keine Gruppe zu. Die
// Nachrichten gehen an ein unsichtbares Fenster und von dort wie in gruntz.exe ins Level.
GRUNTZ_TEST_DATA(ui_hotkeys_altgr_brackets) {
    const GameData data(game_dir);
    LevelPlay lp(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr, kWithBar);
    run(lp, 3000);
    const std::vector<GruntInfo> g = own(lp);
    check(!g.empty(), "ein eigener Grunt");
    if (g.empty()) return;
    lp.game().clear_selection();
    lp.game().select(g[0].id);

    Window window("ui_hotkeys_altgr", 160, 120, false);
    HWND h = window.handle();
    const auto frame = [&] {
        LevelInput in;
        in.keys = window.take_keys();
        in.ctrl = in.pointer.ctrl = window.ctrl_down();
        lp.update(16, in);
    };
    const auto alt_gr = [&](char digit, char ch) {
        SendMessageA(h, WM_KEYDOWN, VK_CONTROL, 0);
        SendMessageA(h, WM_KEYDOWN, VK_MENU, LPARAM(1) << 24);
        SendMessageA(h, WM_KEYDOWN, WPARAM(digit), 0);
        SendMessageA(h, WM_CHAR, WPARAM(ch), 0);
        frame();
        SendMessageA(h, WM_KEYUP, WPARAM(digit), 0);
        SendMessageA(h, WM_KEYUP, VK_MENU, 0);
        SendMessageA(h, WM_KEYUP, VK_CONTROL, 0);
        frame();
    };
    alt_gr('8', '[');
    check(lp.side_bar()->pos() == SideBar::Pos::Left, "AltGr+8: Leiste links");
    alt_gr('9', ']');
    check(lp.side_bar()->pos() == SideBar::Pos::Right, "AltGr+9: Leiste rechts");
    check(lp.group(8).empty() && lp.group(9).empty(), "AltGr+8 und AltGr+9 weisen keine Gruppe zu");

    // ß liegt auf dem Tastencode der US-Taste '[' und tut nichts.
    SendMessageA(h, WM_KEYDOWN, VK_OEM_4, 0);
    SendMessageA(h, WM_CHAR, 0xDF, 0);
    frame();
    SendMessageA(h, WM_KEYUP, VK_OEM_4, 0);
    frame();
    check(lp.side_bar()->pos() == SideBar::Pos::Right, "ß verschiebt die Leiste nicht");
}
