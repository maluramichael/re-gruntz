// Paths are UTF-8 inside the engine on every system, also where Windows has another code page (GRU-7643). Made-up files
// only: no game data, no window, no sound device.
#include <cstdlib>
#include <string>
#include <vector>

#include "app.h"
#include "assets/custom_levels.h"
#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "core/game_options.h"
#include "flow/save_game.h"
#include "flow/session.h"
#include "frontend/font.h"
#include "made_up_files.h"
#include "made_up_level.h"
#include "re/file.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

// A space, a letter of the Western code page and one outside of it.
constexpr char kName[] = "re-gruntz gr\u00fcn \u0416";

std::string game_folder() {
    const char* const temp = std::getenv("TEMP");
    const std::string folder = path_join(re::from_ansi(temp ? temp : "."), kName);
    make_directory(folder);
    write_file(path_join(folder, "GRUNTZ.REZ"), test::made_up_archive());
    return folder;
}

std::string custom_level(const std::string& folder, const std::string& name) {
    const std::string custom = path_join(folder, "Custom");
    make_directory(custom);
    const std::string path = path_join(custom, name + ".wwd");
    write_file(path, test::made_up_level());
    return path;
}

}  // namespace

GRUNTZ_TEST(core_utf8_paths) {
    const std::string folder = game_folder();
    check(directory_exists(folder) && file_exists(path_join(folder, "GRUNTZ.REZ")), "the folder is there: " + folder);
    bool listed = false;
    for (const DirEntry& e : list_directory(path_join(folder, ".."))) listed |= e.is_directory && e.name == kName;
    check(listed, "and listed under its name");
    const GameData data(folder);
    check(data.find("AREA1/001.PID") != nullptr, "the archive opens");

    const std::string options_path = path_join(folder, "options.ini");
    GameOptions written, read;
    written.cheats = true;
    check(write_game_options(options_path, written), "the settings are written");
    read_game_options(options_path, read);
    check(read.cheats, "and read back");
    remove_file(options_path);
    check(!file_exists(options_path), "and removed");

    const std::string level = custom_level(folder, kName);
    Session session(data, 640, 480, nullptr);
    session.jump_to("custom");
    const std::vector<std::string>& levels = session.frontend().custom_levels();
    check(levels.size() == 1 && levels[0] == level, "the custom level is listed");
    check(read_custom_level(level).has_value(), "and can be read");
}

GRUNTZ_TEST(core_utf8_command_line) {
    const std::string folder = game_folder();
    std::vector<std::string> args = {"gruntz", "-background", "-data", folder, "-record", path_join(folder, "run.sav")};
    std::vector<char*> argv;
    argv.reserve(args.size());
    for (std::string& arg : args) argv.push_back(&arg[0]);
    const Options options = parse_options(int(argv.size()), argv.data());
    check(options.data_dir == folder && options.record == args.back(), "the paths arrive as they are");
    check(GameData(options.data_dir).find("AREA1/001.PID") != nullptr, "and open the archive");
}

GRUNTZ_TEST(core_utf8_font_text) {
    const std::vector<uint8_t> bytes = test::made_up_font();  // has the codes below 128
    const BitmapFont font = BitmapFont::decode(ByteView(bytes.data(), bytes.size()));
    check(font.drawable("My level") == "My level", "ASCII stays");
    check(font.drawable("gr\u00fcn \u0416") == "gr?n ?", "one ? for each character the font does not have");
}

// Save games up to 0.11.0 have the path of a custom level in the ANSI code page of Windows.
GRUNTZ_TEST(core_utf8_old_save_game) {
    const std::string folder = game_folder();
    const char* const temp = std::getenv("TEMP");
    const std::string level = path_join(re::from_ansi(temp ? temp : "."), "re-gruntz-gr\u00fcn.wwd");
    write_file(level, test::made_up_level());
    SaveGame saved, loaded;
    if (!re::to_ansi(level, &saved.level_path)) return;  // this code page has no such letter
    const std::string file = path_join(folder, "savegame.txt");
    check(write_save_game(file, saved) && read_save_game(file, loaded), "the save game is read");
    check(loaded.level_path == level, "its level is found: " + loaded.level_path);
    remove_file(level);
}
