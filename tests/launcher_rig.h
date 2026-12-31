#pragma once
// The launcher without a window for tests: a program folder of its own with a game folder that holds two dummy
// archives.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "gruntz.h"
#include "re/launcher/system.h"

namespace gruntz::test {

// list_dir: names of files or of folders
constexpr bool kFiles = false, kFolders = true;

inline std::string content(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

inline std::string test_folder() {
    return re::launcher::join_path(re::launcher::env_value("TEMP"), "re-gruntz-launcher-test");
}

// An empty folder of its own below the temporary folder.
inline std::string fresh_folder(const char* name) {
    const std::string dir = re::launcher::join_path(test_folder(), name);
    re::launcher::make_dirs(dir);
    for (const std::string& file : re::launcher::list_dir(dir, kFiles))
        std::remove(re::launcher::join_path(dir, file).c_str());
    return dir;
}

// The user folder of the person at this computer (re::user_dir) takes no part: settings in it would go first.
class OwnHome {
public:
    OwnHome() {
        for (auto& [name, before] : before_) {
            before = re::launcher::env_value(name);
            re::launcher::set_env(name, re::launcher::join_path(test_folder(), "home"));
        }
    }
    ~OwnHome() {
        for (const auto& [name, before] : before_) re::launcher::set_env(name, before);
    }
    OwnHome(const OwnHome&) = delete;
    OwnHome& operator=(const OwnHome&) = delete;
    OwnHome(OwnHome&&) = delete;
    OwnHome& operator=(OwnHome&&) = delete;

private:
    std::pair<const char*, std::string> before_[3] = {{"HOME", ""}, {"APPDATA", ""}, {"XDG_CONFIG_HOME", ""}};
};

// For the next start of the launcher in the folder of an earlier one.
struct SameFolder {
    std::string dir;
};

// The tests run in the background mode, in which the launcher touches no ini: switched off while it starts.
struct Rig {
    OwnHome home;
    re::launcher::ui::BoxView view{launcher::theme()};
    launcher::Launcher launcher{launcher::info(), view};
    std::string dir, game;

    explicit Rig(const char* name, const std::vector<std::pair<std::string, std::string>>& files = {})
        : Rig(name, files, {"-data", game_folder(re::launcher::join_path(test_folder(), name))}) {}

    Rig(const char* name, const std::vector<std::pair<std::string, std::string>>& files,
        const std::vector<std::string>& args) {
        dir = fresh_folder(name);
        game = game_folder(dir);
        check(re::launcher::write_file(re::launcher::join_path(game, "GRUNTZ.REZ"), "x") &&
                  re::launcher::write_file(re::launcher::join_path(game, "GRUNTZ.VRZ"), "x"),
              "dummy game folder");
        for (const auto& file : files)
            check(re::launcher::write_file(re::launcher::join_path(dir, file.first), file.second),
                  "write " + file.first);
        start(args);
    }

    explicit Rig(const SameFolder& folder) : dir(folder.dir), game(game_folder(folder.dir)) { start({"-data", game}); }

    std::string value(const char* id) const { return launcher.model.value(id); }
    std::string ini(const char* name) const { return content(re::launcher::join_path(dir, name)); }

private:
    static std::string game_folder(const std::string& dir) { return re::launcher::join_path(dir, "game"); }
    void start(const std::vector<std::string>& args) {
        const std::string before = re::launcher::env_value("GRUNTZ_BACKGROUND");
        re::launcher::set_env("GRUNTZ_BACKGROUND", "0");
        view.attach(launcher);
        launcher.start(dir, args);
        re::launcher::set_env("GRUNTZ_BACKGROUND", before);
    }
};

}  // namespace gruntz::test
