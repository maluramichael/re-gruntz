// How gruntz.ini, options.ini and progress.ini are read and written, without game data (GRU-7620). Characterisation:
// the cases record what the readers and writers do today, so that a change of them shows up here.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

#include "assets/rez_archive.h"
#include "check.h"
#include "core/display_ini.h"
#include "core/file.h"
#include "core/game_options.h"
#include "flow/session.h"
#include "made_up_files.h"
#include "os_compat.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

std::string settings_dir() {
    const char* t = std::getenv("TEMP");
    const std::string dir = path_join(t ? t : ".", "re-gruntz-test-settings");
    _mkdir(dir.c_str());
    return dir;
}

void put_file(const std::string& path, const std::string& bytes) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << bytes;
}

std::string text_of(const std::string& path) {
    std::ifstream in(path);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

DisplaySettings display_from(const std::string& path, const std::string& bytes) {
    put_file(path, bytes);
    DisplaySettings s;
    read_display_ini(path, s);
    return s;
}

bool same(const DisplaySettings& a, const DisplaySettings& b) {
    return a.mode == b.mode && a.fullscreen_mode == b.fullscreen_mode && a.integer_scale == b.integer_scale &&
           a.blur_borders == b.blur_borders;
}

GameOptions options_from(const std::string& path, const std::string& bytes) {
    put_file(path, bytes);
    GameOptions o;
    read_game_options(path, o);
    return o;
}

void read_progress(Session& s, const std::string& path, const std::string& bytes) {
    put_file(path, bytes);
    s.set_progress_file(path);
}

}  // namespace

GRUNTZ_TEST(settings_display_ini) {
    const std::string file = path_join(settings_dir(), "gruntz.ini");
    const DisplaySettings defaults;

    std::remove(file.c_str());
    DisplaySettings missing;
    read_display_ini(file, missing);
    check(same(missing, defaults), "a missing file leaves the defaults");

    DisplaySettings changed;
    changed.mode = "fullscreen";
    changed.fullscreen_mode = "fullscreen";
    changed.integer_scale = false;
    changed.blur_borders = false;
    check(write_display_ini(file, changed), "written");
    DisplaySettings back;
    read_display_ini(file, back);
    check(same(back, changed), "all four keys survive a round trip");

    // In the file the window is "windowed" and the exclusive fullscreen "exclusive".
    check(write_display_ini(file, defaults), "defaults written");
    check(text_of(file).find("window = windowed\n") != std::string::npos, "mode window is written as windowed");
    check(text_of(file).find("window = fullscreen") == std::string::npos, "not as fullscreen");
    check(display_from(file, "fullscreen = exclusive\n").fullscreen_mode == "fullscreen", "exclusive is fullscreen");

    // today's behaviour, pinned before GRU-6558
    check(display_from(file, "window = borderless\nwindow = fullscreen\n").mode == "fullscreen",
          "of one key twice the last wins");
    check(display_from(file, "window = fullscreen\nwindow = nonsense\n").mode == defaults.mode,
          "a last value that is invalid gives the default");

    const DisplaySettings spaced = display_from(file, "  window\t=  borderless  \n\tborders=black\n");
    check(spaced.mode == "borderless" && !spaced.blur_borders, "blanks around key and value are dropped");

    const DisplaySettings upper = display_from(file, "Window = fullscreen\nBORDERS = BLACK\n");
    check(upper.mode == "fullscreen" && upper.blur_borders, "upper case is read in keys, not in values");
    // today's behaviour, pinned before GRU-6558
    check(same(display_from(file, "integer_scale = 0x\nborders = black please\nfullscreen = fullscreen\n"), defaults),
          "a value with trailing text is ignored, and so is fullscreen = fullscreen");

    check(same(display_from(file, "window fullscreen\n# borders = black\n; integer_scale = 0\n"), defaults),
          "a line without = and comments are skipped");

    const DisplaySettings crlf = display_from(file, "window = fullscreen\r\nborders = black\r\n\r\n");
    check(crlf.mode == "fullscreen" && !crlf.blur_borders, "Windows line ends are read");

    const DisplaySettings unknown = display_from(file, "my_key = 7\nwindow = borderless\n");
    check(unknown.mode == "borderless", "an unknown key does no harm");
    check(write_display_ini(file, unknown), "written again");
    check(text_of(file).find("my_key = 7\nwindow = borderless\n") == 0, "an unknown key stays on write");
    check(write_display_ini(file, unknown) &&
              text_of(file).find("window", text_of(file).find("window") + 1) == std::string::npos,
          "and no key is written twice");

    std::remove(file.c_str());
}

GRUNTZ_TEST(settings_game_options) {
    const std::string file = path_join(settings_dir(), "options.ini");
    const GameOptions defaults;

    std::remove(file.c_str());
    GameOptions missing;
    read_game_options(file, missing);
    check(missing == defaults, "a missing file leaves the defaults");

    GameOptions changed;
    changed.sound = 1;
    changed.voice = 2;
    changed.music = 3;
    changed.scroll = 5;
    changed.battle_opponent[0] = 0;
    changed.battle_opponent[1] = 1;
    changed.battle_opponent[2] = 3;
    changed.battle_max_gruntz = 15;
    changed.skip_intro = false;
    changed.easy_mode = true;
    changed.menu_key = 5;
    changed.cheats = true;
    changed.lobby_server = "example.org:4000";
    changed.match_report = true;
    changed.load_mods = false;
    changed.performance_display = re::perf::level_from("detailed");
    changed.performance_corner = re::perf::corner_from("bottom_right");
    check(changed.performance_display != defaults.performance_display &&
              changed.performance_corner != defaults.performance_corner,
          "the performance values differ from the defaults");
    check(write_game_options(file, changed), "written");
    check(text_of(file).find("# Player name in network games\nplayer_name = ") != std::string::npos,
          "a new file has the comments above the keys");
    GameOptions back;
    read_game_options(file, back);
    check(back == changed, "every key survives a round trip");

    const GameOptions low = options_from(file,
                                         "sound_volume = -1\nvoice_volume = -1\nmusic_volume = -1\nscroll_speed = 0\n"
                                         "battle_opponent1 = -1\nbattle_opponent2 = -1\nbattle_opponent3 = -1\n"
                                         "battle_max_gruntz = 0\nmenu_key = 0\n");
    check(low.sound == 0 && low.voice == 0 && low.music == 0 && low.scroll == 1, "too small: volumes 0, scroll 1");
    check(low.battle_opponent[0] == 0 && low.battle_opponent[1] == 0 && low.battle_opponent[2] == 0 &&
              low.battle_max_gruntz == 1 && low.menu_key == 1,
          "too small: opponent 0, max gruntz 1, menu key 1");
    const GameOptions high = options_from(file,
                                          "sound_volume = 99\nvoice_volume = 99\nmusic_volume = 99\nscroll_speed = 99\n"
                                          "battle_opponent1 = 99\nbattle_opponent2 = 99\nbattle_opponent3 = 99\n"
                                          "battle_max_gruntz = 99\nmenu_key = 99\n");
    check(high.sound == 10 && high.voice == 10 && high.music == 10 && high.scroll == 5, "too big: 10 and scroll 5");
    check(high.battle_opponent[0] == 3 && high.battle_opponent[1] == 3 && high.battle_opponent[2] == 3 &&
              high.battle_max_gruntz == 15 && high.menu_key == 12,
          "too big: opponent 3, max gruntz 15, menu key 12");
    std::remove(file.c_str());
}

GRUNTZ_TEST(settings_game_options_lines) {
    const std::string file = path_join(settings_dir(), "options.ini");
    const GameOptions defaults;

    // today's behaviour, pinned before GRU-6558
    check(options_from(file, "sound_volume = 2\nsound_volume = 4\n").sound == 4, "of one key twice the last wins");

    std::remove(file.c_str());
}

GRUNTZ_TEST(settings_game_options_values) {
    const std::string file = path_join(settings_dir(), "options.ini");
    const GameOptions defaults;

    // today's behaviour, pinned before GRU-6558
    const GameOptions lenient = options_from(file, "sound_volume = 7 loud\nvoice_volume = loud\nmusic_volume = 4.9\n");
    check(lenient.sound == 7 && lenient.voice == 0 && lenient.music == 4,
          "numbers: leading digits count, no digits is 0");
    // today's behaviour, pinned before GRU-6558
    const GameOptions words = options_from(file, "skip_intro = yes\nmatch_report = yes\nload_mods = no\n");
    check(!words.skip_intro && !words.match_report && words.load_mods,
          "words: skip_intro and match_report are off, load_mods stays on");
    check(options_from(file, "cheats = 2\neasy_mode = -1\n").cheats, "any number but 0 switches cheats on");
    check(!options_from(file, "match_report = 2\n").match_report, "match_report wants exactly 1");

    const GameOptions spaced = options_from(file, "sound_volume\t=   3   \nlobby_server =  my host  \n");
    check(spaced.sound == 3 && spaced.lobby_server == "my host",
          "blanks after the key and around the value are dropped");
    check(options_from(file, "  sound_volume = 3\n").sound == 3, "a key with leading blanks is read");
    check(options_from(file, "Sound_Volume = 3\n").sound == 3, "a key in upper case is read, as in the launcher");
    // today's behaviour, pinned before GRU-6558
    check(options_from(file, "lobby_server =\n").lobby_server.empty(), "an empty server stays empty");

    check(options_from(file, "sound_volume 3\n# sound_volume = 3\n; sound_volume = 3\n") == defaults,
          "a line without = and comments are skipped");

    GameOptions named;
    named.player_name = "  Ann ";
    check(write_game_options(file, named), "a name with outer blanks is written");
    read_game_options(file, named);
    check(named.player_name == "Ann", "and read without them: " + named.player_name);

    const GameOptions crlf = options_from(file, "sound_volume = 3\r\nlobby_server = example.org\r\n\r\n");
    check(crlf.sound == 3 && crlf.lobby_server == "example.org", "Windows line ends are read");

    const GameOptions unknown = options_from(file, "my_key = 7\nsound_volume = 3\n");
    check(unknown.sound == 3, "an unknown key does no harm");
    check(write_game_options(file, unknown), "written again");
    check(text_of(file).find("my_key = 7\nsound_volume = 3\n") == 0, "an unknown key stays on write");

    std::remove(file.c_str());
}

// Session reads progress.ini. A made-up archive is enough to build one; the writer needs a level won.
GRUNTZ_TEST(settings_progress_ini) {
    const std::string dir = settings_dir();
    const std::string archive = path_join(dir, "GRUNTZ.REZ");
    const std::string file = path_join(dir, "progress.ini");
    const std::vector<uint8_t> rez = gruntz::test::made_up_archive();
    put_file(archive, std::string(rez.begin(), rez.end()));

    const GameData data(dir);
    Session s(data, 640, 480, nullptr);

    read_progress(s, file, "unlocked = 7\nwarp1 = 5\nwarp6 = 10\n");
    check(s.frontend().unlocked() == 7, "unlocked is read");
    check(s.warp_letters(1) == "WR" && s.warp_letters(2) == "AP", "warpN holds the letters as bits W A R P");

    std::remove(file.c_str());
    s.set_progress_file(file);
    check(s.frontend().unlocked() == 1 && s.warp_letters(1).empty(), "a missing file: level 1 only, nothing found");

    read_progress(s, file, "unlocked = 0\n");
    check(s.frontend().unlocked() == 1, "unlocked has a lower limit of 1");
    read_progress(s, file, "unlocked = 999\n");
    check(s.frontend().unlocked() == Frontend::kLevelCount, "and an upper limit of the level count");

    // today's behaviour, pinned before GRU-6558
    read_progress(s, file, "unlocked = 3\nunlocked = 9\n");
    check(s.frontend().unlocked() == 9, "of one key twice the last wins");
    // today's behaviour, pinned before GRU-6558
    read_progress(s, file, "unlocked = 4 levels\n");
    check(s.frontend().unlocked() == 4, "numbers: leading digits count");
    // today's behaviour, pinned before GRU-6558
    read_progress(s, file, "warp1 = 17\nwarp0 = 15\nwarp999 = 15\nwarpx = 15\n");
    check(s.warp_letters(1) == "W" && s.warp_letters(8).empty(),
          "only the low four bits count, a level out of range is ignored");
    // today's behaviour, pinned before GRU-6558
    read_progress(s, file, "  unlocked = 8\nUnlocked = 8\n# unlocked = 8\nunlocked 8\n");
    check(s.frontend().unlocked() == 1, "leading blanks, upper case, comments and lines without = are not read");

    read_progress(s, file, "unlocked\t= 6\r\n\r\n");
    check(s.frontend().unlocked() == 6, "Windows line ends are read");

    std::remove(file.c_str());
    std::remove(archive.c_str());
}

// "completed" shows only as the button FINAL of the Moviez page, which needs the pictures of the game.
GRUNTZ_TEST_DATA(settings_progress_ini_completed) {
    const std::string file = path_join(settings_dir(), "progress.ini");
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.frontend().set_movies_available(true);
    const auto final_open = [&](const std::string& bytes) {
        read_progress(s, file, bytes);
        s.jump_to("moviez");
        for (const Frontend::ButtonInfo& b : s.frontend().buttons())
            if (b.id == "FINAL") return b.enabled;
        check(false, "the Moviez page has no FINAL button");
        return false;
    };

    check(final_open("completed = 1\n"), "completed opens the final movie");
    check(!final_open("unlocked = 2\n"), "without the key it stays closed");
    // today's behaviour, pinned before GRU-6558
    check(!final_open("completed = yes\n"), "a word is 0");
    check(final_open("completed = 2\r\n"), "any number but 0 counts, also with Windows line ends");
    std::remove(file.c_str());
}
