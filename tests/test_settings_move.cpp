// The three settings files of versions up to 0.11.0 become one gruntz.ini, once and without losing a value (GRU-7642).
#include <map>
#include <string>

#include "check.h"
#include "core/display_ini.h"
#include "core/file.h"
#include "core/game_options.h"
#include "core/old_settings.h"
#include "core/player_files.h"
#include "launcher_rig.h"

using namespace gruntz;
using gruntz::test::check;
using gruntz::test::content;
using gruntz::test::fresh_folder;
using gruntz::test::Rig;

namespace {

// As release 0.9.0 wrote them, with no value at its default, and the keys that came until 0.11.0.
const std::string old_display =
    "# re-gruntz, Anzeige (Alt+Enter und der Launcher speichern hier)\r\n"
    "window = borderless\r\nfullscreen = exclusive\r\ninteger_scale = 0\r\nborders = black\r\n";
const std::string old_options_text =
    "# re-gruntz, Optionen aus dem Men\u00fc (0 bis 10, Scrollgeschwindigkeit 1 bis 5)\r\n"
    "sound_volume = 7\r\nvoice_volume = 2\r\nmusic_volume = 3\r\nscroll_speed = 5\r\n"
    "# Battlez Setup: Gegner 1 bis 3 (0 none, 1 easy, 2 normal, 3 difficult), MaxGruntz 1 bis 15\r\n"
    "battle_opponent1 = 0\r\nbattle_opponent2 = 1\r\nbattle_opponent3 = 3\r\nbattle_max_gruntz = 15\r\n"
    "# Logo und Intro beim Start ueberspringen (1) oder wie im Original zeigen (0)\r\nskip_intro = 0\r\n"
    "# Taste des internen Men\u00fcs im Spiel: Nummer der F-Taste, 1 bis 12\r\nmenu_key = 11\r\neasy_mode = 1\r\n"
    "# Teleporter for testers in the in-game menu (1)\r\ncheats = 1\r\n";
const std::string newer_options_text =
    "lobby_server = example.org:4000\r\nplayer_name = Ann\r\nmatch_report = 1\r\nload_mods = 0\r\n"
    "performance_display = detailed\r\nperformance_corner = bottom_right\r\n";
const std::string old_launcher = "[launcher]\r\nres=800x600\r\nscale=2x\r\nport=28801\r\n";

GameOptions options_in(const std::string& path) {
    GameOptions o;
    read_game_options(path, o);
    return o;
}

DisplaySettings display_in(const std::string& path) {
    DisplaySettings s;
    read_display_ini(path, s);
    return s;
}

GameOptions expected_options() {
    GameOptions o;
    o.sound = 70;
    o.voice = 20;
    o.music = 30;
    o.scroll = 5;
    o.battle_opponent[0] = 0;
    o.battle_opponent[1] = 1;
    o.battle_opponent[2] = 3;
    o.battle_max_gruntz = 15;
    o.skip_intro = false;
    o.menu_key = 11;
    o.easy_mode = true;
    o.cheats = true;
    o.lobby_server = "example.org:4000";
    o.player_name = "Ann";
    o.match_report = true;
    o.load_mods = false;
    o.performance_display = re::perf::Level::Detailed;
    o.performance_corner = re::perf::corner_from("bottom_right");
    return o;
}

void check_display(const std::string& path) {
    const DisplaySettings s = display_in(path);
    check(s.mode == "borderless" && s.fullscreen_mode == "fullscreen" && !s.integer_scale && !s.blur_borders,
          "the display settings are the same");
}

void put(const std::string& path, const std::string& text) {
    check(re::write_file(path, text), "write " + path);
}

}  // namespace

// The launcher starts first.
GRUNTZ_TEST(settings_moves_in) {
    const Rig rig("moves-in", {{"gruntz.ini", old_display},
                               {"options.ini", old_options_text + newer_options_text},
                               {"launcher.ini", old_launcher}});
    const std::map<std::string, std::string> expected = {{"window", "borderless"},
                                                         {"fullscreen", "exclusive"},
                                                         {"integer_scale", "0"},
                                                         {"borders", "black"},
                                                         {"sfx_volume", "70"},
                                                         {"voice_volume", "20"},
                                                         {"music_volume", "30"},
                                                         {"scroll_speed", "5"},
                                                         {"battle_opponent1", "0"},
                                                         {"battle_opponent2", "1"},
                                                         {"battle_opponent3", "3"},
                                                         {"battle_max_gruntz", "15"},
                                                         {"skip_intro", "0"},
                                                         {"menu_key", "F11"},
                                                         {"easy_mode", "1"},
                                                         {"cheats", "1"},
                                                         {"lobby_server", "example.org:4000"},
                                                         {"name", "Ann"},
                                                         {"match_report", "1"},
                                                         {"load_mods", "0"},
                                                         {"performance_display", "detailed"},
                                                         {"performance_corner", "bottom_right"},
                                                         {"window_size", "800x600"},
                                                         {"window_scale", "2"},
                                                         {"port", "28801"}};
    for (const auto& [id, value] : expected)
        check(rig.value(id.c_str()) == value, "launcher, " + id + ": " + rig.value(id.c_str()));

    const std::string settings = path_join(rig.dir, "gruntz.ini");
    check(options_in(settings) == expected_options(), "the engine reads the same options");
    check_display(settings);
    const DisplaySettings screen = display_in(settings);
    check(screen.width == 800 && screen.height == 600 && screen.window_scale == 2, "and picture size and scale");
    check(rig.ini("gruntz.ini").find(old_display) == 0, "the lines of gruntz.ini stay: " + rig.ini("gruntz.ini"));
    check(rig.ini("launcher.ini") == "[launcher]\r\nport=28801\r\n", "launcher.ini: " + rig.ini("launcher.ini"));
    check(!file_exists(path_join(rig.dir, "options.ini")) &&
              rig.ini("options.ini.old") == old_options_text + newer_options_text,
          "options.ini is options.ini.old");

    const std::string once = rig.ini("gruntz.ini");
    Rig again(gruntz::test::SameFolder{rig.dir});
    check(again.ini("gruntz.ini") == once && again.ini("launcher.ini") == rig.ini("launcher.ini"),
          "a second start changes nothing");
    check(again.launcher.save() && again.ini("gruntz.ini") == once, "nor does Save");

    // Alt+Enter in the game writes its four keys only.
    check(write_display_ini(settings, DisplaySettings()) && options_in(settings) == expected_options() &&
              display_in(settings).width == 800,
          "Alt+Enter loses no option");
}

// The game starts first, with the files beside the program and with those of a user folder.
GRUNTZ_TEST(settings_moves_in_with_the_game) {
    const std::string program = fresh_folder("moves-program"), user = fresh_folder("moves-user");
    for (const std::string& write : {program, user}) {
        for (const std::string& dir : {program, user}) {
            for (const char* name : {"gruntz.ini", "options.ini", "options.ini.old"}) remove_file(path_join(dir, name));
        }
        put(path_join(program, "gruntz.ini"), old_display);
        put(path_join(program, "options.ini"), old_options_text + newer_options_text);
        const PlayerFiles files = player_files(program, user, write);
        check(move_in_options(files), "moved in");
        const std::string settings = path_join(write, "gruntz.ini");
        check(options_in(settings) == expected_options(), "every option is there: " + content(settings));
        check_display(settings);
        check(file_exists(path_join(program, "options.ini")) == (write == user),
              "a program folder that cannot be written is left alone");

        GameOptions changed = expected_options();
        changed.music = 55;
        check(write_game_options(settings, changed), "the player changes something");
        check(move_in_options(player_files(program, user, write)) && options_in(settings) == changed,
              "the next start takes nothing over again");
    }
}

GRUNTZ_TEST(settings_moves_in_only_what_is_missing) {
    const std::string dir = fresh_folder("moves-missing");
    const PlayerFiles files = player_files(dir, path_join(dir, "nobody"), dir);
    put(files.settings.path, "music_volume = 9\nwidth = 1024\nheight = 768\n");
    put(files.old_options.path, "music_volume = 5\nvoice_volume = 5\n");
    put(files.launcher.path, "[launcher]\nres=800x600\nscale=3x\n");
    check(move_in_options(files) && move_in_picture_size(files), "moved in");
    const GameOptions options = options_in(files.settings.path);
    check(options.music == 9 && options.voice == 50 && options.sound == 100,
          "gruntz.ini goes first and is never scaled, a missing key has its default");
    const DisplaySettings screen = display_in(files.settings.path);
    check(screen.width == 1024 && screen.height == 768 && screen.window_scale == 3, "so for the picture size");

    // Broken values of old files, as those versions read them.
    remove_file(files.settings.path);
    put(files.old_options.path, "sound_volume = 99\nmusic_volume = loud\nmenu_key = 99\ncheats = 2\neasy_mode = x\n");
    put(files.launcher.path, "[launcher]\nres=\nscale=big\n");
    check(move_in_options(files) && move_in_picture_size(files), "moved in again");
    const GameOptions odd = options_in(files.settings.path);
    check(odd.sound == 100 && odd.music == 0 && odd.menu_key == 12 && odd.cheats && !odd.easy_mode, "odd values");
    check(display_in(files.settings.path).width == 640 && content(files.launcher.path) == "[launcher]\n",
          "no size: the original one, and the lines are gone");
}

GRUNTZ_TEST(settings_stay_if_they_cannot_move) {
    const std::string dir = fresh_folder("moves-not");
    const PlayerFiles files = player_files(dir, path_join(dir, "nobody"), dir);
    make_directory(files.settings.path);  // no file can be written there
    put(files.old_options.path, old_options_text);
    put(files.launcher.path, old_launcher);
    check(!move_in_options(files) && !move_in_picture_size(files), "reported");
    check(content(files.old_options.path) == old_options_text && content(files.launcher.path) == old_launcher,
          "the old files are untouched");
    re::remove_dir(files.settings.path);
    check(move_in_options(files) && options_in(files.settings.path).sound == 70, "the next start tries again");
}

// Every word of a shared check box, in the engine and in the launcher.
GRUNTZ_TEST(settings_switch_words) {
    const std::string keys[] = {"skip_intro", "cheats", "easy_mode", "match_report", "load_mods", "integer_scale"};
    const auto states = [](const std::string& path) {
        const GameOptions o = options_in(path);
        return std::string() + (o.skip_intro ? "1" : "0") + (o.cheats ? "1" : "0") + (o.easy_mode ? "1" : "0") +
               (o.match_report ? "1" : "0") + (o.load_mods ? "1" : "0") + (display_in(path).integer_scale ? "1" : "0");
    };
    const std::pair<const char*, const char*> words[] = {{"1", "1"}, {"yes", "1"}, {"On", "1"},  {"TRUE", "1"},
                                                         {"0", "0"}, {"no", "0"},  {"OFF", "0"}, {"false", "0"}};
    for (const auto& [word, meaning] : words) {
        std::string text;
        for (const std::string& key : keys) text += key + " = " + word + "\n";
        const Rig rig("words", {{"gruntz.ini", text}});
        std::string all;
        for (const std::string& key : keys) {
            check(rig.value(key.c_str()) == meaning, "launcher, " + key + " = " + word);
            all += meaning;
        }
        check(states(path_join(rig.dir, "gruntz.ini")) == all, std::string("engine: ") + word);
    }
}
