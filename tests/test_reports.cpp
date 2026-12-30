// One case for every kind of report a player wrote about one of the game rebuilds. A report about one game counts for
// all of them, so the names start with report_ everywhere. Made-up files only: no game data, no window, no sound
// device.
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "app.h"
#include "assets/rez_archive.h"
#include "audio/clip_cache.h"
#include "audio/mixer_config.h"
#include "check.h"
#include "core/file.h"
#include "core/game_options.h"
#include "core/log.h"
#include "core/player_files.h"
#include "flow/movie_play.h"
#include "flow/pointer.h"
#include "flow/save_game.h"
#include "flow/session.h"
#include "flow/start_log.h"
#include "gruntz.h"
#include "made_up_files.h"
#include "re/user_dir.h"

using namespace gruntz;
using gruntz::test::check;
using gruntz::test::made_up_archive;
using gruntz::test::made_up_film;

namespace {

// An empty spot below the temp folder of the run for one case.
std::string report_folder(const char* name) {
    const char* temp = std::getenv("TEMP");
    const std::string folder = path_join(temp ? temp : ".", name);
    make_directory(folder);
    return folder;
}

// A game folder with a GRUNTZ.REZ and nothing else.
std::string folder_with_archive(const char* name) {
    const std::string folder = report_folder(name);
    write_file(path_join(folder, "GRUNTZ.REZ"), made_up_archive());
    return folder;
}

size_t count_in(const std::string& text, const std::string& word) {
    size_t count = 0;
    for (size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + word.size())) ++count;
    return count;
}

Options parse(std::vector<std::string> args) {
    args.insert(args.begin(), "gruntz");
    std::vector<char*> argv;
    argv.reserve(args.size());
    for (std::string& a : args) argv.push_back(&a[0]);
    return parse_options(int(argv.size()), argv.data());
}

// A GRUNTZ.REZ beside the test program, taken away again. One that is there already stays.
class ArchiveBesideProgram {
public:
    ArchiveBesideProgram() {
        if (own_) write_file(path_, made_up_archive());
    }
    ~ArchiveBesideProgram() {
        if (own_) std::remove(path_.c_str());
    }
    ArchiveBesideProgram(const ArchiveBesideProgram&) = delete;
    ArchiveBesideProgram& operator=(const ArchiveBesideProgram&) = delete;
    ArchiveBesideProgram(ArchiveBesideProgram&&) = delete;
    ArchiveBesideProgram& operator=(ArchiveBesideProgram&&) = delete;

private:
    const std::string path_ = path_join(program_directory(), "GRUNTZ.REZ");
    const bool own_ = !file_exists(path_);
};

void check_wide_screen(int width, int height) {
    for (const bool integer : {kIntegerScale, kFractionalScale}) {
        const ViewFit f = fit_view(width, height, 640, 480, integer);
        const std::string what =
            std::to_string(width) + "x" + std::to_string(height) + (integer ? ", whole factor: " : ", free factor: ");
        check(f.view_w >= 640 && f.view_h >= 480 && f.view_w * 480 > f.view_h * 640,
              what + "at least 640x480 and more of the world to the sides");
        // A whole factor may stand out by less than one picture pixel on each side, a free one fits exactly.
        const int over = integer ? f.scale : 1;
        check((f.scale > 0) == integer && f.dest_x <= 0 && f.dest_x > -over && f.dest_x + f.dest_w >= width &&
                  f.dest_x + f.dest_w < width + over && f.dest_y <= 0 && f.dest_y > -over &&
                  f.dest_y + f.dest_h >= height && f.dest_y + f.dest_h < height + over,
              what + "covers the window");
        for (const int right : {0, 1})
            for (const int bottom : {0, 1}) {
                int x = -1, y = -1;
                window_to_surface(right * (width - 1), bottom * (height - 1), f, x, y);
                check(x == right * (f.view_w - 1) && y == bottom * (f.view_h - 1),
                      what + "the mouse reaches the corner " + std::to_string(right) + "," + std::to_string(bottom));
            }
    }
}

// A game folder with a film file of these bytes.
std::string folder_with_film(const char* name, const std::vector<uint8_t>& film, const char* file = "GRUNTZ.FEC") {
    const std::string folder = folder_with_archive(name);
    make_directory(path_join(folder, "MOVIEZ"));
    write_file(path_join(path_join(folder, "MOVIEZ"), file), film);
    return folder;
}

// Lets the films run out, then a click leads from the title pictures to the main menu.
bool reaches_main_menu(Session& s) {
    const SessionInput idle;
    for (int i = 0; i < 100 && s.movie(); ++i) s.update(50, idle);
    SessionInput click;
    click.pointer.x = click.pointer.y = 10;
    click.pointer.left = true;
    s.update(50, idle);
    s.update(50, click);
    s.update(50, idle);
    return !s.movie() && s.mode() == Session::Mode::Frontend && s.frontend().state() == Frontend::State::Menu &&
           s.frontend().page() == Frontend::Page::Main;
}

std::string text_of(const std::string& path) {
    const std::vector<uint8_t> bytes = read_file(path);
    return std::string(bytes.begin(), bytes.end());
}

// The folder of the sources, two levels above this file.
std::string source_root() {
    const std::string here = __FILE__;
    const std::string tests = here.substr(0, here.find_last_of("\\/"));
    return tests.substr(0, tests.find_last_of("\\/"));
}

// Words of hand written machine code. Put together at run time, so that this file does not count itself.
std::vector<std::string> machine_code_words() {
    const std::string one = "_", two = "__";
    return {two + "asm", one + "asm", one + "emit", two + "asm__"};
}

// Files with more table entries than the limit, each for a reason.
constexpr const char* kAllowedTables[] = {
    // Colour table of the minimap: file positions and tile numbers in the player's own Gruntz.exe 1.01, from which the
    // engine reads the colours at run time. No colour and no byte of the program is in it, as its header says.
    "engine/assets/exe_minimap_table.inc",
    // Compressed text made with zlib by Python, the input of the unpacker test.
    "tests/test_assets.cpp",
    // Check sums of the frames and the sound of the three films, no picture and no sound of them.
    "tests/data/movie_video_ref.txt",
    "tests/data/movie_audio_ref.txt",
};
constexpr size_t kTableLimit = 256;

bool is_word_character(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

bool has_word(const std::string& text, const std::string& word) {
    for (size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + 1)) {
        const bool starts = at == 0 || !is_word_character(text[at - 1]);
        const size_t end = at + word.size();
        if (starts && (end == text.size() || !is_word_character(text[end]))) return true;
    }
    return false;
}

// Which words count as numbers: C++ ones, or every hex word as in the files with check sums.
enum class Digits { Cpp, PlainHex };

bool is_number(const std::string& word, Digits digits) {
    if (digits == Digits::Cpp) return std::isdigit(static_cast<unsigned char>(word[0])) != 0;
    return std::all_of(word.begin(), word.end(),
                       [](char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; });
}

// Numbers that stand in tables: runs of at least 8 with nothing but blanks, commas, signs and braces between them,
// line comments left out.
size_t table_entries(const std::string& text, Digits digits) {
    const std::string separators = " \t\r\n,-{}";
    size_t total = 0, run = 0;
    const auto end_run = [&] {
        if (run >= 8) total += run;
        run = 0;
    };
    for (size_t i = 0; i < text.size();) {
        size_t stop = i;
        while (stop < text.size() && (is_word_character(text[stop]) || (stop > i && text[stop] == '.'))) ++stop;
        if (stop > i) {
            if (is_number(text.substr(i, stop - i), digits))
                ++run;
            else
                end_run();
            i = stop;
        } else if (text.compare(i, 2, "//") == 0) {
            i = (std::min)(text.find('\n', i), text.size());
        } else {
            if (separators.find(text[i]) == std::string::npos) end_run();
            ++i;
        }
    }
    end_run();
    return total;
}

bool ends_with(const std::string& name, const std::string& end) {
    return name.size() >= end.size() && name.compare(name.size() - end.size(), end.size(), end) == 0;
}

// Every text file below dir, as paths below root. Pictures and icons of our own are left out.
void source_files(const std::string& root, const std::string& dir, std::vector<std::string>& out) {
    for (const DirEntry& e : list_directory(path_join(root, dir))) {
        const std::string path = dir + "/" + e.name;
        if (e.is_directory) {
            if (e.name != "__pycache__") source_files(root, path, out);
        } else if (!ends_with(e.name, ".png") && !ends_with(e.name, ".ico") && !ends_with(e.name, ".icns")) {
            out.push_back(path);
        }
    }
}

}  // namespace

// Some editions come without the patch 1.01 and without the voices.
GRUNTZ_TEST(report_other_edition_no_patch_no_voices) {
    const std::string folder = folder_with_archive("report-no-patch");
    const std::string log_path = path_join(folder, "gruntz.log");
    log_open(log_path);
    const GameData data(folder);
    check(data.find("AREA1/001.PID") != nullptr && !data.patch() && !data.voices(), "GRUNTZ.REZ alone opens");

    ClipCache clips(data);
    re::Mixer mixer(mixer_config());
    for (int i = 0; i < 2; ++i)
        check(mixer.play(clips.get("VOICES/ACKNOWLEDGE/SELECTGRUNT1A")) == 0,
              "a voice that is not there is not played");

    const std::string log = text_of(log_path);
    for (const char* missing : {"GRUNTZ.ZZZ", "GRUNTZ.VRZ", "VOICES/ACKNOWLEDGE/SELECTGRUNT1A.WAV"})
        check(count_in(log, missing) == 1, std::string("the log names ") + missing + " once");
}

GRUNTZ_TEST(report_other_edition_missing_archive) {
    const std::string folder = report_folder("report-no-archive");
    std::string error;
    try {
        const GameData data(folder);
    } catch (const std::exception& ex) {
        error = ex.what();
    }
    check(count_in(error, "GRUNTZ.REZ") == 1 && count_in(error, folder) == 1, "the error names the file: " + error);
    check(count_in(error, "launcher") == 1 && count_in(error, "-data") == 1, "and says what to do: " + error);
}

// Portable: the original can lie anywhere, and the program can lie inside its folder. No launcher needed.
GRUNTZ_TEST(report_portable_data_switch) {
    const std::string folder = folder_with_archive("report-data-switch");
    const Options o = parse({"-data", folder});
    check(o.data_dir == folder, "-data names the folder of the original: " + o.data_dir);
}

GRUNTZ_TEST(report_portable_inside_game_folder) {
    const ArchiveBesideProgram archive;
    const Options o = parse({});
    check(o.data_dir == program_directory(), "without -data the folder of the program: " + o.data_dir);
}

GRUNTZ_TEST(report_folder_names_no_write_rights) {
    const std::string program = report_folder("report-no-rights"), user = report_folder("report-no-rights-user");
    check(re::choose_data_dir(program, re::user_dir(kAppId), false) == re::user_dir(kAppId),
          "a program folder that cannot be written: the user folder of this game");
    check(re::choose_data_dir(program, re::user_dir(kAppId), true) == program, "else the program folder");

    for (const std::string& write : {program, user}) {
        const PlayerFiles files = player_files(program, user, write);
        for (const StoredFile* f :
             {&files.display, &files.options, &files.launcher, &files.progress, &files.save, &files.log}) {
            const std::string name = f->path.substr(write.size() + 1);
            check(f->path == path_join(write, name), "in the chosen folder: " + f->path);
            check(f->seed == (write == program ? std::string() : path_join(program, name)),
                  "read beside the program only while the user folder lacks it: " + f->seed);
        }
    }

    // A file that once had to go to the user folder keeps winning, as for the launcher.
    const std::string kept = path_join(user, "options.ini"), beside = path_join(program, "options.ini");
    write_file(beside, {'a'});
    check(read_path(kept, beside) == beside, "the settings beside the program are read at first");
    write_file(kept, {'b'});
    check(read_path(kept, beside) == kept && player_files(program, user, program).options.path == kept,
          "and the ones in the user folder from then on");
    // The session reads the settings beside the program while the user folder has none.
    write_game_options(beside, [] {
        GameOptions o;
        o.sound = 3;
        return o;
    }());
    remove_file(kept);
    const GameData data(folder_with_archive("report-no-rights-data"));
    Session session(data, 640, 480, nullptr);
    session.set_options_file(kept, beside);
    check(session.frontend().options().sound == 3, "the session reads them");
    check(!file_exists(kept), "and copies nothing");
    remove_file(beside);
}

GRUNTZ_TEST(report_start_failure) {
    const re::launcher::Info info = launcher::info();
    check(info.id == kAppId, "launcher and game share the user folder: " + info.id);
    check(
        !info.log_file.empty() && re::data_file(info.id, program_directory(), info.log_file) == player_files().log.path,
        "the launcher names the log the engine opens: " + info.log_file);
}

GRUNTZ_TEST(report_wide_screen_3440) {
    check_wide_screen(3440, 1440);
}

GRUNTZ_TEST(report_wide_screen_5120) {
    check_wide_screen(5120, 1440);
}

GRUNTZ_TEST(report_long_uptime_28_days) {
    // 10 MHz (the usual rate of QueryPerformanceCounter) and nanoseconds (steady_clock).
    for (const int64_t rate : {int64_t(10000000), int64_t(1000000000)}) {
        const int64_t before = rate * 60 * 60 * 24 * 28;
        check(elapsed_ms(before + rate / 100, before, rate) == 10.0,
              "a frame of 10 ms stays 10 ms after 28 days at " + std::to_string(rate) + " steps per second");
    }
}

GRUNTZ_TEST(report_long_uptime_tick_wrap) {
    // A counter of milliseconds with 32 bit starts over after 49.7 days, the difference must not notice.
    const int64_t wrap = int64_t(1) << 32;
    check(elapsed_ms(wrap + 5, wrap - 5, 1000) == 10.0, "a frame of 10 ms across 49.7 days stays 10 ms");
}

GRUNTZ_TEST(report_movies_unreadable_is_skipped) {
    const std::vector<uint8_t> film = made_up_film(4, 0);
    const std::vector<std::string> both = {"LOGO", "INTRO"};
    {
        const GameData data(folder_with_film("report-film-headless", {film.begin(), film.begin() + 60}));
        Session s(data, 640, 480, nullptr);
        check(!s.play_movies(both), "a film cut inside its header is not played");
        check(reaches_main_menu(s), "and the menu comes");
    }
    {
        const GameData data(folder_with_film("report-film-cut", {film.begin(), film.end() - 40}));
        Session s(data, 640, 480, nullptr);
        check(s.play_movies(both), "a film cut near its end starts");
        check(reaches_main_menu(s), "ends early, the missing second one is skipped and the menu comes");
    }
    {
        const std::string folder = folder_with_film("report-film-gone", film);
        const GameData data(folder);
        Session s(data, 640, 480, nullptr);
        std::remove(find_movie_file(folder).c_str());
        check(!s.play_movies(both), "a film file that went away is not played");
        check(reaches_main_menu(s), "and the menu comes");
    }
    {
        const GameData data(folder_with_archive("report-no-moviez"));
        Session s(data, 640, 480, nullptr);
        check(!s.play_movies(both), "without the folder MOVIEZ there is no film");
        check(reaches_main_menu(s), "and the menu comes");
    }
    const std::string low = folder_with_film("report-film-low", film, "GRUNTZLO.FEC");
    check(ends_with(find_movie_file(low), "GRUNTZLO.FEC"), "the films of the low resolution edition are found");
}

// Nothing of the original program is in the sources: no machine code and no unexplained table of numbers.
GRUNTZ_TEST(report_no_original_content) {
    const std::string root = source_root();
    std::vector<std::string> files;
    for (const char* dir : {"engine", "app", "launcher", "setup", "tools", "tests"}) source_files(root, dir, files);
    check(files.size() > 200, "the sources are found: " + std::to_string(files.size()) + " files below " + root);
    const std::vector<std::string> words = machine_code_words();
    std::string bad;
    for (const std::string& file : files) {
        const std::vector<uint8_t> bytes = read_file(path_join(root, file));
        const std::string text(bytes.begin(), bytes.end());
        for (const std::string& word : words)
            if (has_word(text, word)) bad += " " + file + " (" + word + ")";
        const size_t entries = table_entries(text, ends_with(file, ".txt") ? Digits::PlainHex : Digits::Cpp);
        const bool allowed =
            std::find(std::begin(kAllowedTables), std::end(kAllowedTables), file) != std::end(kAllowedTables);
        if (entries > kTableLimit && !allowed) bad += " " + file + " (" + std::to_string(entries) + " table entries)";
    }
    check(bad.empty(), "no machine code and no table outside the list:" + bad);
    for (const char* file : kAllowedTables)
        check(std::find(files.begin(), files.end(), file) != files.end(), std::string(file) + " on the list exists");
    // The search does strike.
    std::string table = "const int t[] = {";
    for (int i = 0; i < 300; ++i) table += std::to_string(i) + ", ";
    check(table_entries(table + "};", Digits::Cpp) == 300 && has_word(words[0] + " { nop }", words[0]),
          "a table of 300 numbers and machine code are recognised");
}

// The first lines of the log are all a helper gets from a player whose game does not start.
GRUNTZ_TEST(report_start_failure_log) {
    const std::string folder = report_folder("report-start-failure");
    const std::string log_path = path_join(folder, "gruntz.log");
    log_open(log_path);
    log_start(folder);
    std::string error;
    try {
        open_archives(folder, {});
    } catch (const std::exception& ex) {
        error = ex.what();
    }
    check(count_in(error, "GRUNTZ.REZ") == 1, "the error names the file: " + error);

    std::string log = text_of(log_path);
    log.erase(std::remove(log.begin(), log.end(), '\r'), log.end());  // Windows writes CR LF
    for (const char* head : {"version: ", "system: ", "game folder: ", "edition: "})
        check(count_in(log, head) == 1, std::string("the log has the line ") + head + "\n" + log);
    check(count_in(log, "GRUNTZ.REZ no, GRUNTZ.ZZZ no, GRUNTZ.VRZ no, MOVIEZ no") == 1, "what is there\n" + log);
    const std::string last = "step: open archives\n";
    check(ends_with(log, last), "the last line names where it stopped\n" + log);

    const std::string patched = folder_with_archive("report-start-edition");
    std::remove(path_join(patched, "GRUNTZ.ZZZ").c_str());  // left by the run before
    check(count_in(start_log_lines(patched).back(), "(1.00)") == 1, "the archive alone is 1.00");
    write_file(path_join(patched, "GRUNTZ.ZZZ"), made_up_archive());
    make_directory(path_join(patched, "MOVIEZ"));
    const std::string edition = start_log_lines(patched).back();
    check(edition == "edition: GRUNTZ.REZ yes, GRUNTZ.ZZZ yes, GRUNTZ.VRZ no, MOVIEZ yes (1.01)", edition);
}

// Player names bring such letters into the paths of the game.
GRUNTZ_TEST(report_folder_names_umlaut_cyrillic_space) {
    const std::string folder = folder_with_archive("report gr\u00fcn \u0416");
    const GameData data(folder);
    check(data.find("AREA1/001.PID") != nullptr, "the archive opens in " + folder);

    const std::string options_path = path_join(folder, "options.ini");
    GameOptions written;
    written.cheats = true;
    check(write_game_options(options_path, written), "the settings are written");
    GameOptions read;
    read_game_options(options_path, read);
    check(read.cheats, "and read back");

    const std::string save_path = path_join(folder, "savegame.txt");
    SaveGame saved;
    saved.level_path = "AREA1/WORLDZ/LEVEL1";
    saved.time_ms = 1234;
    check(write_save_game(save_path, saved), "the save game is written");
    SaveGame loaded;
    check(read_save_game(save_path, loaded) && loaded.level_path == saved.level_path && loaded.time_ms == 1234,
          "and read back");
}

GRUNTZ_TEST(report_readme) {
    const std::string readme = text_of(path_join(source_root(), "README.md"));
    for (const char* word : {"Windows 10", "Windows 11", "64 bit", "Linux", "macOS", "1.01", "gruntz.log"})
        check(readme.find(word) != std::string::npos, std::string("README.md says ") + word);
}
