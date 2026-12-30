// The teleporter in the tab Cheats of the F10 menu (GRU-6371, handbook 37): only with cheats on, the level list comes
// from the game data, a jump works from the main menu and from a level and leaves the player's progress alone.
#ifdef _WIN32
#include <windows.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "core/game_options.h"
#include "flow/autopilot.h"
#include "flow/internal_menu.h"
#include "flow/keys.h"
#include "flow/session.h"
#include "gfx/surface.h"
#include "os_compat.h"
#ifdef _WIN32
#include "platform/window.h"
#endif

using namespace gruntz;
using gruntz::test::check;

namespace {

constexpr int kF10 = key::kFKeyBase + 10;
// Game (where the menu opens), Picture, Sound, Controls, Saves, then Cheats.
const std::vector<int> to_teleporter = {key::Tab, key::Tab, key::Tab, key::Tab, key::Tab};

std::string temp_dir(const char* name) {
    const char* t = std::getenv("TEMP");
    const std::string dir = path_join(t ? t : ".", name);
    _mkdir(dir.c_str());
    return dir;
}

std::string open_and(InternalMenu& m, GameOptions& o, std::vector<int> keys) {
    m.close();
    std::vector<int> all = {kF10};
    all.insert(all.end(), keys.begin(), keys.end());
    const InternalMenu::Result r = m.update(all, o);
    return r.action == InternalMenu::Action::Teleport ? r.level : std::string();
}

void tap(Session& s, std::vector<int> keys) {
    SessionInput in;
    in.keys = std::move(keys);
    s.update(20, in);
}

void run(Session& s, int ms) {
    const SessionInput idle;
    for (int t = 0; t < ms; t += 20) s.update(20, idle);
}

void cheats_on(Session& s) {
    GameOptions o = s.frontend().options();
    o.cheats = true;
    s.frontend().set_options(o);
}

std::string level_of(Session& s) {
    return s.level() ? s.level()->path() : std::string("(menu)");
}

}  // namespace

GRUNTZ_TEST(teleport_tab_only_with_cheats) {
    InternalMenu m;
    m.set_levels({{"AREA1/WORLDZ/LEVEL1.WWD", "Area 1", "Level 1", ""},
                  {"AREA1/WORLDZ/LEVEL2.WWD", "Area 1", "Level 2", ""},
                  {"AREA2/WORLDZ/LEVEL5.WWD", "Area 2", "Level 5", ""}});
    GameOptions o;
    std::vector<int> go = to_teleporter;
    go.insert(go.end(), {key::Down, key::Down, key::Enter});
    check(open_and(m, o, go).empty(), "cheats off: there is no tab Cheats");
    o = GameOptions();
    o.cheats = true;
    check(open_and(m, o, go) == "AREA1/WORLDZ/LEVEL1.WWD", "cheats on: jumps to the first level");
    // The menu remembers tab and row (Go).
    check(open_and(m, o, {key::Up, key::Up, key::kArrowRight, key::Down, key::Down, key::Enter}) ==
              "AREA2/WORLDZ/LEVEL5.WWD",
          "a new area selects its first level");
    check(open_and(m, o, {key::Up, key::kArrowLeft, key::Down, key::Enter}) == "AREA1/WORLDZ/LEVEL2.WWD",
          "one level back crosses into the area before");
    check(open_and(m, o, {key::Up, key::Up, key::kArrowRight, key::Down, key::Down, key::Enter}) ==
              "AREA2/WORLDZ/LEVEL5.WWD",
          "and the area row had followed the level");
    check(o.cheats, "the menu keeps the switch");
}

GRUNTZ_TEST(teleport_cheats_option_roundtrip) {
    const std::string file = path_join(temp_dir("re-gruntz-test-teleport"), "options.ini");
    std::remove(file.c_str());
    GameOptions o;
    check(!o.cheats, "off by default");
    o.cheats = true;
    check(write_game_options(file, o), "written");
    GameOptions back;
    read_game_options(file, back);
    check(back.cheats && back == o, "read back");
    std::remove(file.c_str());
}

// Every level file of the archives is in the list, and every entry loads through the menu.
GRUNTZ_TEST_DATA(teleport_loads_every_level) {
    const GameData data(game_dir);
    std::set<std::string> in_archives;
    for (const RezArchive* a : {&data.rez(), data.patch()})
        if (a)
            for (const RezEntry& e : a->entries())
                if (e.path.size() > 4 && e.path.compare(e.path.size() - 4, 4, ".WWD") == 0) in_archives.insert(e.path);
    const std::vector<TeleportLevel> levels = teleport_levels(data);
    std::set<std::string> listed;
    for (const TeleportLevel& l : levels) listed.insert(l.path);
    check(listed == in_archives && listed.size() == levels.size(), "the list is every level file, once");
    check(levels.size() >= 36 && levels.front().path == "AREA1/WORLDZ/LEVEL1.WWD" && levels.front().area == "Area 1" &&
              levels.front().name == "Level 1",
          "4 training levels and 32 levels at least, starting with level 1");

    Session s(data, 640, 480, nullptr);
    cheats_on(s);
    Surface screen(640, 480);
    std::vector<int> first = {kF10};
    first.insert(first.end(), to_teleporter.begin(), to_teleporter.end());
    first.insert(first.end(), {key::Down, key::Down, key::Enter});
    int loaded = 0;
    for (std::size_t i = 0; i < levels.size(); ++i) {
        if (i == 0)
            tap(s, first);
        else
            tap(s, {kF10, key::Up, key::kArrowRight, key::Down, key::Enter});
        run(s, 200);
        const bool ok = level_of(s) == levels[i].path;
        check(ok, "loads " + levels[i].path + ", got " + level_of(s));
        if (ok) {
            s.draw(screen);
            ++loaded;
        }
    }
    std::printf("teleporter: %d of %d levels loaded\n", loaded, int(levels.size()));
}

// A jump from the main menu and from a level; winning a level reached that way leaves progress.ini alone.
GRUNTZ_TEST_DATA(teleport_leaves_progress_alone) {
    const GameData data(game_dir);
    const std::string dir = temp_dir("re-gruntz-test-teleport-progress");
    const std::string progress = path_join(dir, "progress.ini"), save = path_join(dir, "savegame.txt");
    std::remove(progress.c_str());
    std::remove(save.c_str());
    Session s(data, 640, 480, nullptr);
    s.set_progress_file(progress);
    s.set_save_file(save);
    cheats_on(s);
    s.jump_to("main");
    run(s, 100);
    tap(s, {kF10});
    check(s.menu_open(), "F10 opens in the main menu");
    tap(s, to_teleporter);
    tap(s, {key::Down, key::Down, key::Enter});
    check(!s.menu_open() && level_of(s) == "AREA1/WORLDZ/LEVEL1.WWD", "jump from the main menu: " + level_of(s));
    run(s, 500);
    tap(s, {kF10, key::Up, key::kArrowRight, key::Down, key::Enter});
    check(level_of(s) == "AREA1/WORLDZ/LEVEL2.WWD", "jump from a level: " + level_of(s));
    check(!file_exists(save), "a jump writes no saved game");

    auto win = [&] {
        check(s.level() && solve_level(*s.level()).won, "autopilot wins");
        run(s, 200);
        check(!s.level(), "back in the menu");
    };
    check(s.restart_level(), "restart");
    win();
    check(!file_exists(progress) && s.frontend().unlocked() == 1, "a level reached by teleport unlocks nothing");
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    win();
    check(file_exists(progress) && s.frontend().unlocked() == 2, "control: a level started normally does");
}

// The key that closes the menu does nothing in the game, also while it stays down.
GRUNTZ_TEST_DATA(teleport_menu_key_stays_in_the_menu) {
    const GameData data(game_dir);
    const std::string dir = temp_dir("re-gruntz-test-teleport-keys");
    const std::string save = path_join(dir, "savegame.txt");
    std::remove(save.c_str());
    Session s(data, 640, 480, nullptr);
    s.set_save_file(save);
    GameOptions o;
    o.menu_key = 5;  // F5 saves in a level
    s.frontend().set_options(o);
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    run(s, 500);
    tap(s, {key::F5});
    tap(s, {key::F5});
    check(!s.menu_open() && !file_exists(save), "F5 as menu key does not save when it closes the menu");

    o.menu_key = 9;  // F9 goes back to the checkpoint
    s.frontend().set_options(o);
    s.level()->save_checkpoint();
    run(s, 1000);
    const uint32_t before = s.level()->game().time_ms();
    tap(s, {key::F9});
    SessionInput held;
    held.keys = {key::F9};
    held.checkpoint = true;
    s.update(20, held);
    held.keys.clear();
    for (int i = 0; i < 5; ++i) s.update(20, held);
    check(!s.menu_open() && s.level()->game().time_ms() >= before, "held F9 does not load the checkpoint");
}

#ifdef _WIN32
namespace {

// What the hook below counted; a hook has no parameter of its own for state.
int& key_menus() {
    static int count = 0;
    return count;
}

LRESULT CALLBACK count_key_menus(int code, WPARAM wp, LPARAM lp) {
    const auto* m = reinterpret_cast<const CWPSTRUCT*>(lp);
    if (code == HC_ACTION && m->message == WM_SYSCOMMAND && (m->wParam & 0xFFF0) == SC_KEYMENU) ++key_menus();
    if (code == HC_ACTION && m->message == WM_ENTERMENULOOP) EndMenu();  // never leave a run in a menu loop
    return CallNextHookEx(nullptr, code, wp, lp);
}

}  // namespace

// Real key messages to the engine's window, F10 as the system key Windows makes it: from the main menu and from a
// level, and it never reaches the system menu.
GRUNTZ_TEST_DATA(teleport_by_window_messages) {
    const GameData data(game_dir);
    const bool hidden = false;  // never shown
    Window window("teleport_by_window_messages", 320, 240, hidden);
    HWND h = window.handle();
    const HHOOK hook = SetWindowsHookExA(WH_CALLWNDPROC, count_key_menus, nullptr, GetCurrentThreadId());
    key_menus() = 0;
    Session s(data, 640, 480, nullptr);
    cheats_on(s);
    s.jump_to("main");
    auto stroke = [&](int vk) {
        const bool system = vk == VK_F10;
        SendMessageA(h, system ? WM_SYSKEYDOWN : WM_KEYDOWN, WPARAM(vk), 1);
        tap(s, window.take_keys());
        SendMessageA(h, system ? WM_SYSKEYUP : WM_KEYUP, WPARAM(vk), LPARAM(0xC0000001));
        tap(s, window.take_keys());
    };
    stroke(VK_F10);
    check(s.menu_open(), "F10 opens in the main menu");
    for (int i = 0; i < 5; ++i) stroke(VK_TAB);
    stroke(VK_DOWN);
    stroke(VK_DOWN);
    stroke(VK_RETURN);
    check(level_of(s) == "AREA1/WORLDZ/LEVEL1.WWD", "jump from the main menu: " + level_of(s));
    run(s, 500);
    stroke(VK_F10);
    check(s.menu_open(), "F10 opens in a level");
    const uint32_t stands = s.level()->game().time_ms();
    run(s, 500);
    check(s.level()->game().time_ms() == stands, "the game stands still");
    stroke(VK_UP);
    stroke(VK_RIGHT);
    stroke(VK_DOWN);
    stroke(VK_RETURN);
    check(level_of(s) == "AREA1/WORLDZ/LEVEL2.WWD", "jump from a level: " + level_of(s));

    // Held: Windows repeats the key, only the first press counts.
    SendMessageA(h, WM_SYSKEYDOWN, VK_F10, 1);
    tap(s, window.take_keys());
    for (int i = 0; i < 3; ++i) {
        SendMessageA(h, WM_SYSKEYDOWN, VK_F10, LPARAM(0x40000001));
        tap(s, window.take_keys());
    }
    check(s.menu_open(), "held F10 opens once and stays open");
    SendMessageA(h, WM_SYSKEYUP, VK_F10, LPARAM(0xC0000001));
    tap(s, window.take_keys());
    check(key_menus() == 0, "F10 never calls the system menu: " + std::to_string(key_menus()));
    UnhookWindowsHookEx(hook);
}
#endif
