#include "core/player_files.h"

#include "core/file.h"
#include "re/user_dir.h"

namespace gruntz {

std::string read_path(const std::string& path, const std::string& seed) {
    return seed.empty() || file_exists(path) ? path : seed;
}

PlayerFiles player_files(const std::string& program_dir, const std::string& user_folder, const std::string& write_dir) {
    const auto stored = [&](const char* name) {
        const std::string user = path_join(user_folder, name);
        if (file_exists(user)) return StoredFile{user, {}};
        return StoredFile{path_join(write_dir, name),
                          write_dir == program_dir ? std::string() : path_join(program_dir, name)};
    };
    return {stored("gruntz.ini"),   stored("options.ini"),  stored("launcher.ini"),
            stored("progress.ini"), stored("savegame.txt"), stored("gruntz.log")};
}

PlayerFiles player_files() {
    const std::string dir = program_directory();
    return player_files(dir, re::user_dir(kAppId), re::data_dir(kAppId, dir));
}

}  // namespace gruntz
