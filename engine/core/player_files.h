#pragma once
// The files of a player: settings, progress, save game and log. They lie beside the program; where its folder cannot be
// written, in the user folder of anvil (re/user_dir.h), which launcher and game reach through the same id.
#include <string>

namespace gruntz {

// The id of this game: the launcher's Info::id, so the name of the user folder.
inline constexpr const char* kAppId = "re-gruntz";

struct StoredFile {
    std::string path;  // written here, and read from here once it exists
    std::string seed;  // the file beside a program folder that cannot be written, read until path exists; else empty
};

// path if it exists or there is no seed, else seed.
std::string read_path(const std::string& path, const std::string& seed);

struct PlayerFiles {
    StoredFile settings;     // gruntz.ini
    StoredFile old_options;  // options.ini of versions up to 0.11.0 (core/old_settings.h)
    StoredFile launcher;     // launcher.ini
    StoredFile progress;     // progress.ini
    StoredFile save;         // savegame.txt
    StoredFile log;          // gruntz.log
};

// The rule, for tests: write_dir is the folder re::data_dir chose. A file that is already in user_folder keeps winning,
// as for the launcher (re::data_file).
PlayerFiles player_files(const std::string& program_dir, const std::string& user_folder, const std::string& write_dir);
// The same for this program; creates the user folder if the program folder cannot be written.
PlayerFiles player_files();

}  // namespace gruntz
