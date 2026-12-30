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
#include "core/game_options.h"
#include "flow/showcase.h"
#include "gruntz.h"
#include "mods/mod_set.h"
#include "mods_fixture.h"
#include "re/launcher/command.h"
#include "re/launcher/standard.h"
#include "re/launcher/system.h"

using namespace re::launcher;
namespace ui = re::launcher::ui;
using gruntz::test::check;

namespace {

// list_dir: names of files or of folders
constexpr bool kFiles = false, kFolders = true;
constexpr bool kTicked = true;

// The sources lie beside the test while it is built.
std::string repo_dir() {
    std::string p = __FILE__;
    p = p.substr(0, p.find_last_of("\\/"));
    return p.substr(0, p.find_last_of("\\/"));
}

std::string content(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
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

std::string test_folder() {
    return join_path(env_value("TEMP"), "re-gruntz-launcher-test");
}

// An empty folder of its own below the temporary folder.
std::string fresh_folder(const char* name) {
    const std::string dir = join_path(test_folder(), name);
    make_dirs(dir);
    for (const std::string& file : list_dir(dir, kFiles)) std::remove(join_path(dir, file).c_str());
    return dir;
}

// The launcher without a window: its program folder is a fresh one with a game folder that holds two dummy archives.
// The tests run in the background mode, in which the launcher touches no ini: switched off while it starts.
struct Rig {
    ui::BoxView view{gruntz::launcher::theme()};
    gruntz::launcher::Launcher launcher{gruntz::launcher::info(), view};
    std::string dir, game;

    explicit Rig(const char* name, const std::vector<std::pair<std::string, std::string>>& files = {})
        : Rig(name, files, {"-data", join_path(join_path(test_folder(), name), "game")}) {}

    Rig(const char* name, const std::vector<std::pair<std::string, std::string>>& files,
        const std::vector<std::string>& args) {
        dir = fresh_folder(name);
        game = join_path(dir, "game");
        check(write_file(join_path(game, "GRUNTZ.REZ"), "x") && write_file(join_path(game, "GRUNTZ.VRZ"), "x"),
              "dummy game folder");
        for (const auto& file : files)
            check(write_file(join_path(dir, file.first), file.second), "write " + file.first);
        const std::string before = env_value("GRUNTZ_BACKGROUND");
        set_env("GRUNTZ_BACKGROUND", "0");
        view.attach(launcher);
        launcher.start(dir, args);
        set_env("GRUNTZ_BACKGROUND", before);
    }
    std::string value(const char* id) const { return launcher.model.value(id); }
    std::string ini(const char* name) const { return content(join_path(dir, name)); }
};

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
    std::set<std::string> held_display, held_game;
    for (const Control& control : rig.launcher.model.controls())
        for (const IniRef& ref : control.ini) {
            if (ref.ini == "display") held_display.insert(ref.key);
            if (ref.ini == "game") held_game.insert(ref.key);
        }
    check(display == held_display, "gruntz.ini: keys and controls match");
    check(game == held_game, "options.ini: keys and controls match");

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
        {"res", "1024x768"},   {"scale", "3x"}, {"name", "Zed Two"},           {"port", "28801"},
        {"match_report", "1"}, {"-host", "1"},  {"-join", "192.0.2.20:28801"},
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
}

GRUNTZ_TEST(launcher_drops_the_developer_switches_of_older_versions) {
    std::string old = "[launcher]\r\nres=800x600\r\npass_switches=1\r\n";
    for (const std::string& name : command_line_only()) old += name + "=1\r\n" + name.substr(1) + "=1\r\n";
    Rig rig("old-switches", {{"launcher.ini", old}});
    check(rig.value("res") == "800x600", "the file is read");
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

GRUNTZ_TEST(launcher_refuses_what_the_engine_would_misread) {
    Rig rig("refused");
    const std::pair<const char*, const char*> wrong[] = {
        {"res", "640"}, {"res", "100x100"}, {"port", "0"}, {"port", "70000"}, {"lobby_server", "a b"}};
    for (const auto& [id, value] : wrong) {
        rig.launcher.model.reset("*");
        rig.launcher.set(id, value);
        check(!rig.launcher.problems(false).empty(), std::string(id) + " = " + value);
    }
    check(!rig.launcher.save() && rig.ini("launcher.ini").empty(), "Save writes nothing while a value is wrong");
}

// The files of a player, written by the engine and by the launcher before 0.8: read, and only changed lines written.
GRUNTZ_TEST(launcher_keeps_ini_files_of_players) {
    const std::string tmp = fresh_folder("written-by-engine");
    gruntz::DisplaySettings screen;
    screen.mode = "borderless";
    gruntz::GameOptions options;
    options.music = 4;
    options.menu_key = 7;
    check(write_display_ini(join_path(tmp, "gruntz.ini"), screen) &&
              write_game_options(join_path(tmp, "options.ini"), options),
          "the engine writes its files");
    const std::string display = content(join_path(tmp, "gruntz.ini")) + "# mine\r\nforeign = 1\r\n";
    const std::string game = content(join_path(tmp, "options.ini"));
    const std::string own = "[launcher]\r\nres=800x600\r\nscale=2x\r\nname=Zed\r\nport=28801\r\n";
    Rig rig("player", {{"gruntz.ini", display}, {"options.ini", game}, {"launcher.ini", own}});
    check(rig.value("window") == "borderless" && rig.value("music_volume") == "4" && rig.value("menu_key") == "7",
          "what the engine wrote: " + rig.value("window") + " " + rig.value("music_volume"));
    check(rig.value("res") == "800x600" && rig.value("scale") == "2x" && rig.value("name") == "Zed" &&
              rig.value("port") == "28801",
          "what the old launcher wrote");
    // -data is for this start only: the folder is not remembered.
    // The name moves from launcher.ini to options.ini with the first save (GRU-7627), nothing else is written.
    check(rig.launcher.save() && rig.ini("gruntz.ini") == display, "save without a change of the player");
    gruntz::GameOptions taken;
    read_game_options(join_path(rig.dir, "options.ini"), taken);
    check(taken.player_name == "Zed", "the name is in options.ini: " + taken.player_name);
    const std::string kept = content(join_path(rig.dir, "options.ini"));
    check(write_game_options(join_path(tmp, "again.ini"), taken) && kept == content(join_path(tmp, "again.ini")),
          "only the name changed in options.ini");
    check(rig.ini("launcher.ini") == "[launcher]\r\nres=800x600\r\nscale=2x\r\nname=\r\nport=28801\r\n",
          "the old name is gone: " + rig.ini("launcher.ini"));

    rig.launcher.set("window", "fullscreen");
    rig.launcher.set("music_volume", "9");
    rig.launcher.set("res", "");
    check(rig.launcher.save(), "save");
    gruntz::DisplaySettings read_screen;
    gruntz::GameOptions read_options;
    read_display_ini(join_path(rig.dir, "gruntz.ini"), read_screen);
    read_game_options(join_path(rig.dir, "options.ini"), read_options);
    check(read_screen.mode == "fullscreen" && read_options.music == 9 && read_options.menu_key == 7,
          "the engine reads what the launcher wrote");
    check(rig.ini("gruntz.ini").find("# mine") != std::string::npos &&
              rig.ini("gruntz.ini").find("foreign = 1") != std::string::npos,
          "comments and foreign keys stay: " + rig.ini("gruntz.ini"));

    Rig beyond("beyond", {{"options.ini", "sound_volume = 20\r\n"}});
    check(beyond.value("sound_volume") == "10" && beyond.launcher.problems(false).empty(),
          "a number out of range is clamped like in the engine: " + beyond.value("sound_volume"));
}

// Launchers before GRU-7627 stored the name in launcher.ini: taken over once, never over a name of the game.
GRUNTZ_TEST(launcher_takes_over_the_old_player_name) {
    const std::string own = "[launcher]\r\nname=Zed\r\n";
    Rig newer("name-newer", {{"options.ini", "player_name = Ann\r\n"}, {"launcher.ini", own}});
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

// The three files as release 0.9.0 wrote them, with no value at its default.
GRUNTZ_TEST(launcher_and_engine_keep_the_settings_of_0_9_0) {
    const std::string display =
        "# re-gruntz, Anzeige (Alt+Enter und der Launcher speichern hier)\r\n"
        "window = borderless\r\nfullscreen = exclusive\r\ninteger_scale = 0\r\nborders = black\r\n";
    const std::string game =
        "# re-gruntz, Optionen aus dem Men\u00fc (0 bis 10, Scrollgeschwindigkeit 1 bis 5)\r\n"
        "sound_volume = 1\r\nvoice_volume = 2\r\nmusic_volume = 3\r\nscroll_speed = 5\r\n"
        "# Battlez Setup: Gegner 1 bis 3 (0 none, 1 easy, 2 normal, 3 difficult), MaxGruntz 1 bis 15\r\n"
        "battle_opponent1 = 0\r\nbattle_opponent2 = 1\r\nbattle_opponent3 = 3\r\nbattle_max_gruntz = 15\r\n"
        "# Logo und Intro beim Start ueberspringen (1) oder wie im Original zeigen (0)\r\nskip_intro = 0\r\n"
        "# Taste des internen Men\u00fcs im Spiel: Nummer der F-Taste, 1 bis 12\r\nmenu_key = 5\r\neasy_mode = 1\r\n"
        "# Teleporter for testers in the in-game menu (1)\r\ncheats = 1\r\n";
    const std::string own = "[launcher]\r\nres=800x600\r\nscale=2x\r\nname=Zed\r\nport=28801\r\n";
    const Rig rig("from-0.9.0", {{"gruntz.ini", display}, {"options.ini", game}, {"launcher.ini", own}});
    const std::map<std::string, std::string> expected = {{"window", "borderless"},  {"fullscreen", "exclusive"},
                                                         {"integer_scale", "0"},    {"sound_volume", "1"},
                                                         {"voice_volume", "2"},     {"music_volume", "3"},
                                                         {"scroll_speed", "5"},     {"battle_opponent1", "0"},
                                                         {"battle_opponent2", "1"}, {"battle_opponent3", "3"},
                                                         {"skip_intro", "0"},       {"battle_max_gruntz", "15"},
                                                         {"menu_key", "5"},         {"easy_mode", "1"},
                                                         {"cheats", "1"},           {"res", "800x600"},
                                                         {"scale", "2x"},           {"name", "Zed"},
                                                         {"port", "28801"}};
    for (const auto& [id, value] : expected)
        check(rig.value(id.c_str()) == value, "launcher, " + id + ": " + rig.value(id.c_str()));

    gruntz::DisplaySettings screen;
    gruntz::GameOptions options;
    const std::string display_file = join_path(rig.dir, "gruntz.ini"), game_file = join_path(rig.dir, "options.ini");
    read_display_ini(display_file, screen);
    read_game_options(game_file, options);
    check(screen.mode == "borderless" && screen.fullscreen_mode == "fullscreen" && !screen.integer_scale &&
              !screen.blur_borders,
          "the engine reads gruntz.ini");
    check(options.sound == 1 && options.voice == 2 && options.music == 3 && options.scroll == 5 &&
              options.battle_opponent[0] == 0 && options.battle_opponent[1] == 1 && options.battle_opponent[2] == 3 &&
              options.battle_max_gruntz == 15 && !options.skip_intro && options.menu_key == 5 && options.easy_mode &&
              options.cheats,
          "the engine reads options.ini");
    check(write_display_ini(display_file, screen) && rig.ini("gruntz.ini") == display, "gruntz.ini stays the same");
    check(write_game_options(game_file, options) && rig.ini("options.ini").find(game) == 0,
          "options.ini only gets the new keys at its end: " + rig.ini("options.ini"));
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
    read_game_options(join_path(rig.dir, "options.ini"), options);
    check(!options.load_mods, "and that mods are switched off");
}

// mods/ belongs to the player: the setup deletes the files it installed by name and the folder only when it is empty.
GRUNTZ_TEST(launcher_mods_folder_survives_the_setup) {
    const std::string setup = gruntz::test::read_source("setup/setup.cpp");
    const size_t from = setup.find("bool uninstall("), to = setup.find("\n}\n", from);
    check(from != std::string::npos && to != std::string::npos, "uninstall found");
    const std::string body = setup.substr(from, to - from);
    for (const char* const wide_delete : {"mods", "SHFileOperation", "FindFirstFile", "\\*", "rd /s"})
        check(body.find(wide_delete) == std::string::npos, std::string("uninstall has no ") + wide_delete);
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
