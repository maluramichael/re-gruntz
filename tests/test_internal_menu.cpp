// Internes Menü (Karte 3797, Handbuch 37): Taste, Navigation, Einstellungen in gruntz.ini, Speichern und Laden, kein
// Öffnen im Hintergrund. Tasten kommen als Codes über SessionInput::keys, nie über echte Tasten.

#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "core/game_options.h"
#include "flow/internal_menu.h"
#include "flow/keys.h"
#include "flow/level_play.h"
#include "flow/session.h"
#include "gfx/surface.h"
#include "os_compat.h"
#include "re/menu_standard.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

constexpr int kF10 = key::kFKeyBase + 10;

InternalMenu::Result press(InternalMenu& m, GameOptions& o, const std::vector<int>& keys) {
    return m.update(keys, o);
}

std::string temp_dir(const char* name) {
    const char* t = std::getenv("TEMP");
    const std::string dir = path_join(t ? t : ".", name);
    _mkdir(dir.c_str());
    return dir;
}

int differing_pixels(const Surface& a, const Surface& b) {
    int n = 0;
    for (int i = 0; i < a.width() * a.height(); ++i) n += a.pixels()[i] != b.pixels()[i];
    return n;
}

}  // namespace

// Ohne Spieldaten: F10 öffnet und schließt, Pfeile ändern Werte und melden sie, Tab wechselt den Reiter, Esc schließt,
// die Menütaste ist einstellbar, im Hintergrundmodus öffnet nichts, Save Game und Load Game melden ihre Wahl.
GRUNTZ_TEST(menu_keys_values_and_actions) {
    InternalMenu m;
    GameOptions o;
    check(!press(m, o, {kF10 + 1}).open, "eine andere F-Taste öffnet nicht");
    check(press(m, o, {kF10}).open, "F10 öffnet");
    check(!press(m, o, {kF10}).open, "F10 schließt");
    press(m, o, {kF10});
    InternalMenu::Result r = press(m, o, {key::Tab, key::Tab, key::kArrowLeft});
    check(r.options_changed && o.sound == 95, "Pfeil links senkt die Geräuschlautstärke auf 95");
    r = press(m, o, {key::Down, key::kArrowLeft});
    check(r.options_changed && o.voice == 95 && o.sound == 95, "Pfeil runter, links: Stimmen 95");
    r = press(m, o, {key::kArrowRight});
    check(o.voice == 100, "rechts hebt wieder");
    r = press(m, o, {key::kArrowRight});
    check(!r.options_changed && o.voice == 100, "über dem Höchstwert bleibt es, nichts zu speichern");
    check(!press(m, o, {key::Esc}).open, "Esc schließt");

    // Menütaste ändern: Reiter Controls (Tab nach Sound), zweite Zeile (menu_key), Enter wartet auf die neue Taste:
    // dann öffnet F9, nicht F10. Nur F-Tasten gelten, Esc lässt alles, wie es ist.
    press(m, o, {kF10});
    r = press(m, o, {key::Tab, key::Down, key::Enter, 'A', key::Esc});
    check(r.open && !r.options_changed && o.menu_key == 10, "Esc bricht ab");
    r = press(m, o, {key::Enter, 'A', key::kFKeyBase + 9});
    check(r.open && r.options_changed, "die neue Taste wird gemeldet, das Menü bleibt offen");
    check(o.menu_key == 9, "Menütaste auf F9 gestellt");
    press(m, o, {key::Esc});
    check(!press(m, o, {kF10}).open, "F10 öffnet jetzt nicht mehr");
    check(press(m, o, {key::kFKeyBase + 9}).open, "F9 öffnet");
    press(m, o, {key::Esc});

    // Spielstände: Reiter Saves folgt auf Controls, erste Zeile Save Game. Das Menü merkt sich den Reiter (hier
    // Controls).
    o.menu_key = 10;
    press(m, o, {kF10});
    r = press(m, o, {key::Tab, key::Enter});
    check(r.action == InternalMenu::Action::Save && !r.open, "Save Game wird gemeldet, das Menü schließt");
    press(m, o, {kF10});
    r = press(m, o, {key::Down, key::Space});
    check(r.action == InternalMenu::Action::Load && !r.open, "Load Game wird gemeldet");

    // Hintergrundmodus und Autopilot: set_allowed(false).
    m.set_allowed(false);
    check(!press(m, o, {kF10}).open && !m.is_open(), "nicht erlaubt: öffnet nie");
}

// The rows follow the tabs of the family, with and without the teleporter.
GRUNTZ_TEST(menu_standard_tabs) {
    InternalMenu m;
    for (const bool teleporter : {false, true}) {
        if (teleporter) m.set_levels({{"AREA1/WORLDZ/LEVEL1.WWD", "Area 1", "Level 1", ""}});
        const std::vector<re::menu::Entry> rows = m.entries();
        for (const std::string& problem : re::menu::standard_problems(rows.data(), rows.size())) check(false, problem);
    }
}

// Menütaste und die übrigen Einträge überleben die Datei gruntz.ini; ungültige Werte gelten nicht.
GRUNTZ_TEST(menu_key_option_roundtrip) {
    const std::string file = path_join(temp_dir("re-gruntz-test-menu"), "gruntz.ini");
    GameOptions o;
    check(o.menu_key == 10, "Vorgabe F10");
    o.menu_key = 7;
    o.scroll = 5;
    check(write_game_options(file, o), "geschrieben");
    GameOptions back;
    read_game_options(file, back);
    check(back.menu_key == 7 && back.scroll == 5 && back == o, "gelesen: dieselben Werte");
    o.menu_key = 99;
    write_game_options(file, o);
    back.menu_key = 10;
    read_game_options(file, back);
    check(back.menu_key == 10, "F99 gibt es nicht: die Vorgabe bleibt");
    std::remove(file.c_str());
}

// Ohne Spieldaten: der Reiter Picture ändert Darstellung (Fenster, Skalierung, Ränder) und meldet sie, ohne die
// Spieloptionen anzufassen; der Stand der App gilt beim nächsten Öffnen.
GRUNTZ_TEST(menu_picture_tab) {
    InternalMenu m;
    GameOptions o;
    check(m.display() == DisplayChoice{}, "Vorgabe: Fenster, ganze Pixel, unscharfe Ränder");
    press(m, o, {kF10});
    InternalMenu::Result r = press(m, o, {key::Tab});
    check(!r.display_changed, "Reiterwechsel ändert nichts");
    r = press(m, o, {key::kArrowRight});
    check(r.display_changed && !r.options_changed && m.display().mode == 1, "rechts: Display mode randlos");
    r = press(m, o, {key::kArrowRight});
    check(r.display_changed && m.display().mode == 2, "noch einmal: Vollbild");
    r = press(m, o, {key::kArrowRight});
    check(m.display().mode == 0, "ringsum zurück auf Fenster");
    r = press(m, o, {key::Down, key::Enter});
    check(r.display_changed && !m.display().integer_scale, "Scaling: stufenlos einpassen");
    r = press(m, o, {key::Down, key::Enter});
    check(r.display_changed && !m.display().blur_borders, "Borders: schwarz");
    check(!press(m, o, {kF10}).open, "F10 schließt");
    DisplayChoice shown;
    shown.mode = 2;
    m.set_display(shown);  // die App meldet den Stand (z. B. nach Alt+Enter)
    press(m, o, {kF10});
    r = press(m, o, {key::Up, key::Up, key::kArrowLeft});  // das Menü öffnet dort, wo es geschlossen wurde
    check(r.display_changed && m.display().mode == 1 && m.display().integer_scale && m.display().blur_borders,
          "beim Öffnen gilt der Stand der App: Vollbild, links ergibt randlos");
}

// Mit Spieldaten (TINY.FNT): die Maus wählt Zeilen und Reiter, ändert Werte und schließt das Menü.
GRUNTZ_TEST_DATA(menu_mouse) {
    InternalMenu m;
    check(m.load_font(game_dir), "Schrift geladen");
    GameOptions o;
    constexpr int kW = 640, kH = 480;
    auto mouse = [&](int x, int y, bool left, bool right) {
        PointerInput p;
        p.x = x, p.y = y, p.left = left, p.right = right;
        const InternalMenu::Result r = m.update({}, {p, {0, 0, kW, kH}}, o);
        p.left = p.right = false;  // loslassen, damit der nächste Klick eine frische Flanke ist
        m.update({}, {p, {0, 0, kW, kH}}, o);
        return r;
    };
    check(press(m, o, {kF10}).open, "F10 öffnet");
    re::menu::Layout l = m.layout({0, 0, kW, kH});
    check(l.tabs.size() == 5, "without cheats: five tabs");
    press(m, o, {key::Tab, key::Tab});
    l = m.layout({0, 0, kW, kH});
    check(l.rows.size() == 3, "Sound tab: three rows");
    auto center = [](const re::menu::Rect& r) { return std::pair<int, int>(r.x + r.w / 2, r.y + r.h / 2); };
    auto left_of = [](const re::menu::Rect& r) { return std::pair<int, int>(r.x + r.w / 4, r.y + r.h / 2); };
    auto at = [&](std::pair<int, int> p, bool left, bool right) { return mouse(p.first, p.second, left, right); };
    InternalMenu::Result r = at(left_of(l.rows[0]), true, false);
    check(r.options_changed && o.sound == 95, "Linksklick links in der Zeile senkt Sound auf 95");
    r = at(center(l.rows[0]), true, false);
    check(r.options_changed && o.sound == 100, "Linksklick rechts hebt wieder auf 100");
    r = at(center(l.rows[1]), false, true);
    check(r.options_changed && o.voice == 95 && o.sound == 100, "Rechtsklick senkt die gewählte Zeile (Voices)");
    r = at(center(l.tabs[3]), true, false);
    check(!r.options_changed && r.open, "Klick auf den Reiter Controls ändert nichts");
    const re::menu::Layout controls = m.layout({0, 0, kW, kH});
    check(controls.rows.size() == 2, "Controls hat zwei Zeilen");
    r = at(center(controls.rows[0]), true, false);
    check(r.options_changed && o.scroll == 4, "Linksklick rechts in Scroll Speed hebt auf 4");
    const bool left_button = true, right_button = false;
    r = at({l.window.x - 5, l.window.y + 5}, left_button, right_button);
    check(!r.open, "Klick neben das Fenster schließt");
    r = at(center(l.rows[0]), true, false);
    check(!r.open && !r.options_changed, "geschlossen reagiert die Maus nicht");
}

// With game data: in a level the window stays on the playfield, with the side bar on either side. The clicks sit at the
// edges of the rows, so a window anywhere else would miss them.
GRUNTZ_TEST_DATA(menu_beside_side_bar) {
    const GameData data(game_dir);
    const std::string options = path_join(temp_dir("re-gruntz-test-menu-bar"), "gruntz.ini");
    std::remove(options.c_str());
    Session s(data, 640, 480, nullptr);
    s.set_options_file(options);
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    InternalMenu reference;
    check(reference.load_font(game_dir), "font loaded");
    GameOptions unused;
    press(reference, unused, {kF10, key::Tab, key::Tab});  // Sound
    s.update(20, SessionInput{});
    for (const SideBar::Pos pos : {SideBar::Pos::Right, SideBar::Pos::Left}) {
        s.level()->set_bar_pos(pos);
        const re::menu::Rect field{s.level()->play_x(), 0, s.level()->play_w(), 480};
        check(field.w == 640 - SideBar::kWidth, "the bar takes its width off the playfield");
        const re::menu::Layout l = reference.layout(field);
        check(l.window.x >= field.x && l.window.x + l.window.w <= field.x + field.w, "window inside the playfield");

        Surface closed(640, 480), open(640, 480);
        s.draw(closed);
        SessionInput key;
        key.keys = {kF10};
        s.update(20, key);
        if (pos == SideBar::Pos::Right) {  // the menu remembers the tab
            SessionInput tabs;
            tabs.keys = {key::Tab, key::Tab};
            s.update(20, tabs);
        }
        s.draw(open);
        int on_bar = 0;
        for (int y = 0; y < 480; ++y)
            for (int x = s.level()->bar_x(); x < s.level()->bar_x() + SideBar::kWidth; ++x)
                on_bar += closed.pixels()[y * 640 + x] != open.pixels()[y * 640 + x];
        check(on_bar == 0, "nothing drawn over the side bar");
        if (const char* shots = std::getenv("GRUNTZ_TEST_SHOTS"))
            open.save_bmp(path_join(shots, pos == SideBar::Pos::Left ? "menu-bar-left.bmp" : "menu-bar-right.bmp"));

        auto click = [&](int x) {
            SessionInput in;
            in.pointer.x = x, in.pointer.y = l.rows[0].y + l.rows[0].h / 2, in.pointer.left = true;
            s.update(20, in);
            in.pointer.left = false;
            s.update(20, in);
            GameOptions saved;
            read_game_options(options, saved);
            return saved.sound;
        };
        check(click(l.rows[0].x + 5) == 95, "click at the left end of the first row lowers the sound");
        check(click(l.rows[0].x + l.rows[0].w - 5) == 100, "click at the right end raises it");
        s.update(20, key);
        check(!s.menu_open(), "closed again");
    }
}

// Mit Spieldaten: das Menü hält das Spiel an, ändert Einstellungen mit Datei, speichert, schließt ohne Esc-Rückfrage,
// ist im Hintergrundmodus zu und zeichnet über das Spiel.
GRUNTZ_TEST_DATA(menu_in_session) {
    const GameData data(game_dir);
    const std::string dir = temp_dir("re-gruntz-test-menu-session");
    const std::string options = path_join(dir, "gruntz.ini"), save = path_join(dir, "savegame.txt");
    std::remove(options.c_str());
    std::remove(save.c_str());
    Session s(data, 640, 480, nullptr);
    s.set_options_file(options);
    s.set_save_file(save);
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    SessionInput idle;
    auto run = [&](int ms) {
        for (int t = 0; t < ms; t += 20) s.update(20, idle);
    };
    auto tap = [&](std::vector<int> keys) {
        SessionInput in;
        in.keys = std::move(keys);
        s.update(20, in);
    };
    run(1000);
    Surface before(640, 480);
    s.draw(before);
    tap({kF10});
    check(s.menu_open(), "F10 öffnet im Level");
    check(!s.game_cursor(), "offenes Menü: der Mauszeiger des Systems ist sichtbar");
    const uint32_t t0 = s.level()->game().time_ms();
    run(1000);
    check(s.level()->game().time_ms() == t0, "das Spiel steht, solange das Menü offen ist");
    Surface with_menu(640, 480);
    s.draw(with_menu);
    check(differing_pixels(before, with_menu) > 5000, "das Menü ist über dem Spiel gezeichnet");
    if (const char* shots = std::getenv("GRUNTZ_TEST_SHOTS")) with_menu.save_bmp(path_join(shots, "internal-menu.bmp"));

    tap({key::Tab, key::Tab, key::kArrowLeft});
    GameOptions saved;
    read_game_options(options, saved);
    check(saved.sound == 95, "Geräuschlautstärke 95 steht in gruntz.ini");
    tap({key::Tab, key::Tab, key::Enter});
    check(!s.menu_open() && file_exists(save), "Save Game schreibt den Spielstand und schließt das Menü");

    // Esc schließt das Menü und öffnet nicht gleich die Rückfrage zum Verlassen, auch wenn Esc gehalten wird.
    tap({kF10});
    SessionInput esc;
    esc.keys = {key::Esc};
    esc.escape = true;
    s.update(20, esc);
    esc.keys.clear();
    for (int i = 0; i < 5; ++i) s.update(20, esc);
    check(!s.menu_open() && !s.level()->quit_dialog(), "Esc schließt nur das Menü");
    s.update(20, idle);
    run(200);
    check(s.level()->game().time_ms() > t0, "danach läuft das Spiel weiter");

    s.set_menu_allowed(false);
    tap({kF10});
    check(!s.menu_open(), "nicht erlaubt: öffnet nie");
}
