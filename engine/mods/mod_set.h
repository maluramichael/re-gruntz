#pragma once
// The mods of a game folder. Layout, the same in all our game rebuilds:
//   <mods>/load_order.txt          one folder per line, the top one wins, "# folder" is switched off
//   <mods>/<folder>/mod.ini        name, version, author, description (re/mod_manifest.h), may be missing
//   <mods>/<folder>/levels/*.diff  changed levels (mods/level_diff.h), the level is named in the file
#include <optional>
#include <string>
#include <vector>

#include "mods/level_diff.h"
#include "re/mod_manifest.h"

namespace gruntz {

struct Mod {
    std::string folder;
    re::ModManifest info;
    std::vector<LevelDiff> levels;
};

class ModSet {
public:
    ModSet() = default;
    // Reads the active mods. A folder without load_order.txt has none. What cannot be read is left out and logged.
    static ModSet load(const std::string& mods_dir);

    const std::vector<Mod>& mods() const { return mods_; }  // the top one first
    // What all mods together change in this level, empty for most.
    LevelDiff level_diff(const std::string& level_path) const;

private:
    std::vector<Mod> mods_;
};

// Letters, digits, '-' and '_', at most 64 of them: what the editor accepts as the folder of a mod.
bool valid_mod_folder(const std::string& folder);

// The changes a mod makes to a level, nothing when it has none. Throws like parse_diff, with the file in the text.
std::optional<LevelDiff> read_level_diff(const std::string& mods_dir, const std::string& folder,
                                         const std::string& level_path);
// Writes them, or removes the file when nothing is changed any more. A new mod gets its folder, a mod.ini and the top
// line of load_order.txt; a mod that is listed there, also a switched off one, stays as it is. Throws when a file
// cannot be written.
void write_level_diff(const std::string& mods_dir, const std::string& folder, const LevelDiff& diff);

}  // namespace gruntz
