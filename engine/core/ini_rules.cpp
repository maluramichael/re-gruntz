#include "core/ini_rules.h"

#include "core/file.h"
#include "core/player_files.h"

namespace gruntz {

bool open_for_change(re::IniFile& ini, const std::string& path, const std::string& seed, const char* new_file) {
    const std::string from = read_path(path, seed);
    if (ini.load(from)) return true;
    if (file_exists(from)) return false;
    ini.parse(native_line_ends(new_file));
    return true;
}

}  // namespace gruntz
