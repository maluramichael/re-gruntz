// Launcher (launcher/gruntz.h on anvil::launcher, HANDBUCH.md Abschnitt 11, docs/launcher.md): a control for every
// ini key, developer switches only on the command line, the ini files as the engine reads them, and the command line as
// the engine reads it. The model runs without a window, in a folder of its own.
#ifdef _WIN32
#include <windows.h>

#include <shellapi.h>
#endif

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "app.h"
#include "check.h"
#include "core/background.h"
#include "core/display_ini.h"
#include "core/file.h"
#include "core/game_options.h"
#include "flow/showcase.h"
#include "gruntz.h"
#include "launcher_rig.h"
#include "mods/mod_set.h"
#include "mods_fixture.h"
#include "re/launcher/command.h"
#include "re/launcher/standard.h"
#include "re/launcher/system.h"

using namespace re::launcher;
namespace ui = re::launcher::ui;
using gruntz::test::check;
using gruntz::test::content;
using gruntz::test::fresh_folder;
using gruntz::test::kFiles;
using gruntz::test::kFolders;
using gruntz::test::Rig;

namespace {

constexpr bool kTicked = true;

// The sources lie beside the test while it is built.
std::string repo_dir() {
    std::string p = __FILE__;
    p = p.substr(0, p.find_last_of("\\/"));
    return p.substr(0, p.find_last_of("\\/"));
}

// What the first group of `pattern` matches.
std::set<std::string> matches(const std::string& code, const char* pattern) {
    const std::regex re(pattern);
    std::set<std::string> out;
    for (std::sregex_iterator it(code.begin(), code.end(), re), end; it != end; ++it) out.insert((*it)[1].str());
    return out;
}

// Switches without a control on purpose: tools for developers, testers and mod authors (docs/launcher.md).
std::set<std::string> command_line_only() {
    return {"-autopilot-from",
            "-autopilot-to",
            "-background",
            "-borders",
            "-cam",
            "-editor",
            "-grunt-gallery",
            "-grunts",
            "-headless",
            "-integer",
            "-intro",
            "-level",
            "-lobby",
            "-menu",
            "-mode",
            "-mods",
            "-music",
            "-quit",
            "-record",
            "-replay",
            "-script",
            "-shot",
            "-shot-at",
            "-showcase",
            "-showcase-hold",
            "-showcase-nomusic",
            "-showcase-record",
            "-showcase-sound",
            "-showcase-speed",
            "-showcase-window",
            "-skipintro",
            "-solve",
            "-sound",
            "-speed"};
}

const char* const kSwitchPattern = "a == \"(-[a-z0-9-]+)\"";
const char* const kKeyPattern = "(?:key == |ini, )\"([a-z0-9_]+)\"";

std::string listed(const std::vector<std::string>& names) {
    std::string out;
    for (const std::string& name : names) out += " " + name;
    return out;
}

// What the engine gets as argv: Windows passes one line and splits it, elsewhere the arguments arrive as they are.
std::vector<std::string> as_received(const std::vector<std::string>& args) {
#ifdef _WIN32
    const std::string line = "gruntz.exe " + join_command_line(args);  // test values are ASCII
    int argc = 0;
    wchar_t** wide = CommandLineToArgvW(std::wstring(line.begin(), line.end()).c_str(), &argc);
    std::vector<std::string> parts;
    for (int i = 0; i < argc; ++i) {
        parts.emplace_back();
        for (const wchar_t* c = wide[i]; *c; ++c) parts.back() += static_cast<char>(*c);
    }
    LocalFree(wide);  // NOLINT(bugprone-multi-level-implicit-pointer-conversion): LocalFree takes void*
#else
    std::vector<std::string> parts = {"gruntz"};
    parts.insert(parts.end(), args.begin(), args.end());
#endif
    return parts;
}

// Read with the parser of the engine. In background mode, so that no ini takes part.
gruntz::Options parse_command_line(const std::vector<std::string>& args) {
    std::vector<std::string> parts = as_received(args);
    std::vector<char*> argv;
    argv.reserve(parts.size());
    for (std::string& p : parts) argv.push_back(&p[0]);
    const std::string before = env_value("GRUNTZ_BACKGROUND");
    gruntz::set_background_mode();
    const gruntz::Options o = gruntz::parse_options(int(argv.size()), argv.data());
    set_env("GRUNTZ_BACKGROUND", before);
    return o;
}

void source_files(const std::string& dir, std::vector<std::string>& out) {
    for (const std::string& name : list_dir(dir, kFolders)) source_files(dir + "/" + name, out);
    for (const std::string& name : list_dir(dir, kFiles))
        if (std::regex_search(name, std::regex("\\.(cpp|h|inc)$"))) out.push_back(dir + "/" + name);
}

}  // namespace

GRUNTZ_TEST(launcher_every_switch_has_a_control) {
    const std::set<std::string> read = matches(content(repo_dir() + "/app/options.cpp"), kSwitchPattern);
    check(read.size() >= 25, "switches of app/options.cpp found: " + std::to_string(read.size()));
    Rig rig("switches");
    const std::set<std::string> exceptions = command_line_only();
    std::vector<std::string> with_control;
    std::set_difference(read.begin(), read.end(), exceptions.begin(), exceptions.end(),
                        std::back_inserter(with_control));
    check(with_control.size() + exceptions.size() == read.size(), "every exception is a switch of the engine");
    const std::vector<std::string> missing = rig.launcher.model.uncovered_switches(with_control);
    check(missing.empty(), "no control for" + listed(missing));
    const std::vector<std::string> named(exceptions.begin(), exceptions.end());
    check(rig.launcher.model.uncovered_switches(named) == named, "no exception has a control");
    for (const Control& control : rig.launcher.model.controls()) {
        if (!control.has_arg) continue;
        for (const auto* words : {&control.arg.on, &control.arg.off})
            check(words->empty() || read.count(words->front()), "the engine does not know " + control.id);
        check(!control.arg.on.empty() || read.count(control.arg.name), "the engine does not know " + control.arg.name);
    }
    // Counter-check: a new switch without a control turns the run red.
    check(rig.launcher.model.uncovered_switches({"-neu"}) == std::vector<std::string>{"-neu"}, "counter-check");
}

GRUNTZ_TEST(launcher_leaves_the_editor_to_the_command_line) {
    const gruntz::Options named = parse_command_line({"-editor", "my-mod", "-mods", "folder", "-level", "3"});
    check(named.editor && named.editor_mod == "my-mod" && named.mods_dir == "folder" && named.level == "3", "both");
    const gruntz::Options plain = parse_command_line({"-editor", "-level", "3"});
    check(plain.editor && plain.editor_mod.empty() && plain.level == "3", "-editor without a name");
}

GRUNTZ_TEST(launcher_every_ini_key_has_a_control) {
    const std::string root = repo_dir();
    const std::set<std::string> display = matches(content(root + "/engine/core/display_ini.cpp"), kKeyPattern);
    const std::set<std::string> game = matches(content(root + "/engine/core/game_options.cpp"), kKeyPattern);
    check(display.size() >= 4 && game.size() >= 8, "keys found");
    Rig rig("keys");
    std::set<std::string> read = display, held;
    read.insert(game.begin(), game.end());
    read.erase("sound_volume");    // only in the options.ini of old versions
    read.insert("close_on_play");  // read by the launcher only
    for (const Control& control : rig.launcher.model.controls())
        for (const IniRef& ref : control.ini)
            if (ref.ini == "settings") held.insert(ref.key);
    check(read == held, "gruntz.ini: keys and controls match");

    // Every place that reads keys is known. Exceptions: the saved game (save_game.cpp) and progress.ini (session.cpp)
    // are game state, nobody sets them. launcher.ini is read by app/options.cpp only, for the game folder.
    // mod.ini belongs to the author of a mod, desktop.ini is a file of Windows that mods skip.
    const std::set<std::string> known_readers = {"engine/core/display_ini.cpp", "engine/core/game_options.cpp",
                                                 "engine/flow/save_game.cpp", "engine/flow/session.cpp"};
    const std::set<std::string> known_files = {"desktop", "gruntz", "launcher", "mod", "options", "progress"};
    std::vector<std::string> files;
    source_files(root + "/engine", files);
    source_files(root + "/app", files);
    check(files.size() > 50, "sources found: " + std::to_string(files.size()));
    std::string readers, ini_files;
    for (const std::string& path : files) {
        const std::string code = content(path), name = path.substr(root.size() + 1);
        if (!matches(code, kKeyPattern).empty() && !known_readers.count(name)) readers += " " + name;
        for (const std::string& ini : matches(code, "\"([A-Za-z0-9_-]+)\\.ini\""))
            if (!known_files.count(ini)) ini_files += " " + ini;
    }
    check(readers.empty(), "no unknown reader of keys" + readers);
    check(ini_files.empty(), "no unknown ini file" + ini_files);
}

GRUNTZ_TEST(launcher_command_line_reaches_the_engine) {
    Rig rig("command");
    const std::vector<std::string> plain = rig.launcher.arguments();
    check(plain == std::vector<std::string>{"-data", rig.game}, "nothing changed: only -data:" + listed(plain));

    const std::pair<const char*, const char*> values[] = {
        {"window_size", "1024x768"}, {"window_scale", "3"}, {"name", "Zed Two"},           {"port", "28801"},
        {"match_report", "1"},       {"-host", "1"},        {"-join", "192.0.2.20:28801"},
    };
    for (const auto& [id, value] : values) check(rig.launcher.set(id, value), std::string("set ") + id);
    check(rig.launcher.problems(false).empty(), "every value is good");
    const gruntz::Options o = parse_command_line(rig.launcher.arguments());
    check(o.data_dir == rig.game, "-data: " + o.data_dir);
    check(o.width == 1024 && o.height == 768 && o.scale == 3, "-res, -scale");
    check(o.name == "Zed Two" && o.port == 28801 && o.host && o.join == "192.0.2.20:28801",
          "-name, -port, -host, -join");
    check(o.match_report, "-matchreport");

    // These are stored in an ini file the engine reads itself.
    rig.launcher.model.reset("*");
    const std::pair<const char*, const char*> stored[] = {{"skip_intro", "0"},
                                                          {"window", "borderless"},
                                                          {"integer_scale", "0"},
                                                          {"borders", "black"},
                                                          {"lobby_server", "example.org:4000"}};
    for (const auto& [id, value] : stored) check(rig.launcher.set(id, value), std::string("set ") + id);
    check(rig.launcher.arguments() == plain, "no switch for a stored setting:" + listed(rig.launcher.arguments()));
    check(rig.launcher.set("window_size", "0x0") && rig.launcher.arguments() == plain,
          "automatic is the size of the original:" + listed(rig.launcher.arguments()));
}

GRUNTZ_TEST(launcher_drops_the_developer_switches_of_older_versions) {
    std::string old = "[launcher]\r\nres=800x600\r\npass_switches=1\r\n";
    for (const std::string& name : command_line_only()) old += name + "=1\r\n" + name.substr(1) + "=1\r\n";
    Rig rig("old-switches", {{"launcher.ini", old}});
    check(rig.value("window_size") == "800x600", "the file is read");
    const std::vector<std::string> line = rig.launcher.arguments();
    check(line == std::vector<std::string>{"-data", rig.game, "-res", "800x600"},
          "no developer switch from an old file:" + listed(line));
}

GRUNTZ_TEST(launcher_follows_the_standard_pages) {
    Rig rig("standard");
    const std::vector<std::string> problems = standard_problems(rig.launcher.model);
    check(problems.empty(), "findings:" + listed(problems));
    std::string last;
    for (const Control& control : rig.launcher.model.controls())
        if (control.page == "game") last = control.id;
    check(last == "cheats", "Cheats is the last control of the page Game: " + last);
}

// No own_keys: every shared setting is spelled as in the other games.
GRUNTZ_TEST(launcher_follows_the_shared_setting_names) {
    Rig rig("setting-names");
    const std::vector<std::string> problems = setting_problems(rig.launcher.model);
    check(problems.empty(), "findings:" + listed(problems));
    for (const char* id : {"window", "integer_scale", "borders", "sfx_volume", "voice_volume", "music_volume",
                           "skip_intro", "cheats", "menu_key", "close_on_play"})
        check(rig.launcher.model.find(id) != nullptr, std::string("the shared control ") + id);
}

GRUNTZ_TEST(launcher_refuses_what_the_engine_would_misread) {
    Rig rig("refused");
    const std::pair<const char*, const char*> wrong[] = {{"window_size", "640"}, {"window_size", "100x100"},
                                                         {"menu_key", "A"},      {"port", "0"},
                                                         {"port", "70000"},      {"lobby_server", "a b"}};
    for (const auto& [id, value] : wrong) {
        rig.launcher.model.reset("*");
        rig.launcher.set(id, value);
        check(!rig.launcher.problems(false).empty(), std::string(id) + " = " + value);
    }
    check(!rig.launcher.save() && rig.ini("launcher.ini").empty(), "Save writes nothing while a value is wrong");
}

// The files of a player, written by the engine and by older launchers: read, and only changed lines written.
GRUNTZ_TEST(launcher_keeps_ini_files_of_players) {
    const std::string tmp = fresh_folder("written-by-engine");
    gruntz::DisplaySettings screen;
    screen.mode = "borderless";
    gruntz::GameOptions options;
    options.music = 40;
    options.menu_key = 7;
    const std::string written = join_path(tmp, "gruntz.ini");
    check(write_game_options(written, options) && write_display_ini(written, screen), "the engine writes its file");
    const std::string settings = content(written) + gruntz::native_line_ends("# mine\nforeign = 1\n");
    const std::string own = "[launcher]\r\nname=Zed\r\nport=28801\r\n";
    Rig rig("player", {{"gruntz.ini", settings}, {"launcher.ini", own}});
    check(rig.value("window") == "borderless" && rig.value("music_volume") == "40" && rig.value("menu_key") == "F7",
          "what the engine wrote: " + rig.value("window") + " " + rig.value("music_volume"));
    check(rig.value("name") == "Zed" && rig.value("port") == "28801", "what the old launcher wrote");
    // -data is for this start only: the folder is not remembered.
    // The name moves from launcher.ini to gruntz.ini with the first save (GRU-7627), nothing else is written.
    check(rig.launcher.save(), "save without a change of the player");
    std::string named = settings;
    named.replace(named.find("player_name = "), 14, "player_name = Zed");
    check(rig.ini("gruntz.ini") == named, "only the name changed: " + rig.ini("gruntz.ini"));
    check(rig.ini("launcher.ini") == "[launcher]\r\nname=\r\nport=28801\r\n",
          "the old name is gone: " + rig.ini("launcher.ini"));

    rig.launcher.set("window", "fullscreen");
    rig.launcher.set("music_volume", "95");
    rig.launcher.set("window_size", "1024x768");
    check(rig.launcher.save(), "save");
    gruntz::DisplaySettings read_screen;
    gruntz::GameOptions read_options;
    read_display_ini(join_path(rig.dir, "gruntz.ini"), read_screen);
    read_game_options(join_path(rig.dir, "gruntz.ini"), read_options);
    check(read_screen.mode == "fullscreen" && read_screen.width == 1024 && read_screen.height == 768 &&
              read_options.music == 95 && read_options.menu_key == 7,
          "the engine reads what the launcher wrote");
    check(rig.ini("gruntz.ini").find("# mine") != std::string::npos &&
              rig.ini("gruntz.ini").find("foreign = 1") != std::string::npos,
          "comments and foreign keys stay: " + rig.ini("gruntz.ini"));

    Rig beyond("beyond", {{"gruntz.ini", "sfx_volume = 200\r\n"}});
    check(beyond.value("sfx_volume") == "100" && beyond.launcher.problems(false).empty(),
          "a number out of range is clamped like in the engine: " + beyond.value("sfx_volume"));
}

// Launchers before GRU-7627 stored the name in launcher.ini: taken over once, never over a name of the game.
GRUNTZ_TEST(launcher_takes_over_the_old_player_name) {
    const std::string own = "[launcher]\r\nname=Zed\r\n";
    Rig newer("name-newer", {{"gruntz.ini", "player_name = Ann\r\n"}, {"launcher.ini", own}});
    check(newer.value("name") == "Ann", "the name of the game goes first: " + newer.value("name"));

    Rig rig("name-old", {{"launcher.ini", own}});
    check(rig.value("name") == "Zed", "taken over: " + rig.value("name"));
    check(rig.launcher.set("name", "") && rig.launcher.save(), "cleared and saved");
    rig.launcher.reload();
    check(rig.value("name").empty(), "a cleared name stays cleared: " + rig.value("name"));
}

// Up to 0.11.0 launcher.ini was in the ANSI code page of Windows, now it is UTF-8: a remembered folder stays known.
GRUNTZ_TEST(launcher_reads_the_folder_of_an_ansi_file) {
    const std::string game = join_path(fresh_folder("ansi-game"), "Gr\u00fcn");
    std::string ansi;
    if (!re::to_ansi(game, &ansi)) return;  // this code page has no such letter
    check(gruntz::utf8_or_ansi(ansi) == game && gruntz::utf8_or_ansi(game) == game, "both encodings are read");
    check(write_file(join_path(game, "GRUNTZ.REZ"), "x") && write_file(join_path(game, "GRUNTZ.VRZ"), "x"), "folder");
    Rig rig("ansi-folder", {{"launcher.ini", "[launcher]\r\ngame=" + ansi + "\r\nport=28801\r\n"}}, {});
    check(rig.value("game_dir") == game && rig.launcher.folder_state().ok, "known: " + rig.value("game_dir"));
    check(rig.launcher.save(), "saved");
    check(rig.ini("launcher.ini") == "[launcher]\r\ngame=" + game + "\r\nport=28801\r\n",
          "in UTF-8, the rest stays: " + rig.ini("launcher.ini"));
}

// The list, the order and the conflicts of the Mods page are those of the engine (docs/modding.md).
GRUNTZ_TEST(launcher_lists_mods_and_the_conflicts_of_the_engine) {
    const std::string dir = fresh_folder("mods-page"), mods = join_path(dir, "mods");
    gruntz::test::remove_files(dir);
    const std::string coin = "data/GAME/IMAGEZ/COIN.", ini = "[mod]\nname = ";
    gruntz::test::write_mod(mods, "a", {{coin + "PID", "a"}, {"readme.txt", "a"}, {"mod.ini", ini + "Mod A\n"}});
    gruntz::test::write_mod(mods, "b", {{coin + "PNG", "b"}, {"readme.txt", "b"}});
    gruntz::test::write_mod(mods, "new", {{"mod.ini", ini + "New\ndescription = Just copied here.\n"}});
    write_file(join_path(mods, "load_order.txt"), "b\na\n");

    Rig rig("mods-page");
    const std::vector<Mod>& list = rig.launcher.mods.list();
    check(list.size() == 3 && list[0].folder == "b" && list[0].enabled && list[1].info.name == "Mod A",
          "order and ticks of load_order.txt");
    if (list.size() != 3) return;
    check(!list[2].enabled && list[2].info.description == "Just copied here.", "a new folder is in the list, off");
    const std::vector<ModConflict> conflicts = rig.launcher.conflicts();
    check(conflicts.size() == 1 && conflicts[0].what == "GAME/IMAGEZ/COIN.PID" && conflicts[0].winner == "b" &&
              conflicts[0].loser == "Mod A",
          "the readme is no conflict, the picture in two formats is one");

    rig.launcher.mods.move(1, -1);
    rig.launcher.mods.enable(2, kTicked);
    rig.launcher.set("load_mods", "0");
    check(rig.launcher.save(), "save");
    check(gruntz::ModSet::load(mods).label() == "Mod A, b, New",
          "the engine reads the new order: " + gruntz::ModSet::load(mods).label());
    gruntz::GameOptions options;
    read_game_options(join_path(rig.dir, "gruntz.ini"), options);
    check(!options.load_mods, "and that mods are switched off");
}

GRUNTZ_TEST(launcher_checks_the_game_folder) {
    Rig rig("folder");
    check(rig.launcher.folder_state().ok && rig.launcher.folder_state().severity == Severity::Warning,
          "two dummy archives: an unknown version, with a warning");
    rig.launcher.set("game_dir", "game");
    check(rig.launcher.folder_state().ok,
          "a relative folder counts from the launcher's: " + rig.launcher.folder_state().text);
    const std::string empty = join_path(rig.dir, "empty");
    make_dirs(empty);
    rig.launcher.set("game_dir", empty);
    check(!rig.launcher.folder_state().ok && rig.launcher.folder_state().text.find("GRUNTZ.REZ") != std::string::npos,
          "empty folder: " + rig.launcher.folder_state().text);
    write_file(join_path(empty, "GRUNTZ.REZ"), "x");
    rig.launcher.set("game_dir", "");
    rig.launcher.set("game_dir", empty);
    check(rig.launcher.folder_state().text.find("GRUNTZ.VRZ") != std::string::npos,
          "voices missing: " + rig.launcher.folder_state().text);
    std::remove(join_path(empty, "GRUNTZ.REZ").c_str());
    check(ui::theme_problems(gruntz::launcher::theme()).empty(), "colours that can be read");
}

GRUNTZ_TEST(launcher_has_its_art) {
    const ui::Theme theme = gruntz::launcher::theme();
    check(theme.title.width >= 900 && theme.title.height >= 1000, "title picture");
    check(!theme.lettering.empty() && !theme.spine.empty() && !theme.icon.empty(), "lettering, spine, icon");
}
