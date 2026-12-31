#include "core/old_settings.h"

#include <cstdio>
#include <cstdlib>

#include "core/display_ini.h"
#include "core/file.h"
#include "core/game_options.h"
#include "core/ini_rules.h"
#include "core/log.h"

namespace gruntz {
namespace {

constexpr bool kOverwrite = true;

bool settings_written(bool ok, const PlayerFiles& files) {
    if (!ok) log_line("Settings not writable, the old ones stay where they are: %s", files.settings.path.c_str());
    return ok;
}

}  // namespace

bool move_in_options(const PlayerFiles& files) {
    const StoredFile& old = files.old_options;
    const std::string done = old.path + ".old";
    // The file beside a program folder that cannot be written stays there: once done exists, it was taken over.
    const std::string from = file_exists(old.path) || file_exists(done) ? old.path : old.seed;
    if (from.empty() || !file_exists(from)) return true;
    GameOptions options;
    read_old_options(from, options);
    read_game_options(read_path(files.settings.path, files.settings.seed), options);
    if (!settings_written(write_game_options(files.settings.path, options, files.settings.seed), files)) return false;
    if (from == old.path) return re::replace_file(from, done);
    return re::copy_file(from, done, kOverwrite);
}

bool move_in_picture_size(const PlayerFiles& files) {
    constexpr const char* kSection = "launcher";
    re::IniFile launcher(true);
    if (!launcher.load(read_path(files.launcher.path, files.launcher.seed))) return true;
    const auto size = launcher.get(kSection, "res"), scale = launcher.get(kSection, "scale");
    if (!size && !scale) return true;

    re::IniFile settings(ini_rules());
    if (!settings_written(open_for_change(settings, files.settings.path, files.settings.seed, ""), files)) return false;
    int width = 0, height = 0;
    if (size && std::sscanf(size->c_str(), "%dx%d", &width, &height) == 2 && is_picture_size(width, height) &&
        !settings.get("", "width") && !settings.get("", "height")) {
        settings.set_int("", "width", width);
        settings.set_int("", "height", height);
    }
    const int factor = scale ? std::atoi(scale->c_str()) : 0;  // "2x"
    if (factor > 0 && !settings.get("", "window_scale")) settings.set_int("", "window_scale", factor);
    if (!settings_written(settings.save(files.settings.path), files)) return false;

    for (const char* key : {"res", "scale"})
        while (launcher.remove(kSection, key)) {
        }
    return launcher.save(files.launcher.path);
}

}  // namespace gruntz
