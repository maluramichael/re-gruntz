#pragma once
// The changed levels of a mod on the disk: <mods>/<folder>/levels/*.diff (mods/level_diff.h). The game reads them, the
// level editor writes them.
#include <optional>
#include <string>
#include <vector>

#include "mods/level_diff.h"

namespace gruntz {

// Letters, digits, '-' and '_', at most 64 of them: what the editor accepts as the folder of a mod.
bool valid_mod_folder(const std::string& folder);

// All changed levels of a mod. A file with a mistake is left out and logged.
std::vector<LevelDiff> read_level_diffs(const std::string& mods_dir, const std::string& folder);
// The changes a mod makes to a level, nothing when it has none. Throws like parse_diff, with the file in the text.
std::optional<LevelDiff> read_level_diff(const std::string& mods_dir, const std::string& folder,
                                         const std::string& level_path);
// Writes them, or removes the file when nothing is changed any more. A new mod gets its folder, a mod.ini and the top
// line of load_order.txt; a mod that is listed there, also a switched off one, stays as it is. Throws when a file
// cannot be written.
void write_level_diff(const std::string& mods_dir, const std::string& folder, const LevelDiff& diff);

}  // namespace gruntz
