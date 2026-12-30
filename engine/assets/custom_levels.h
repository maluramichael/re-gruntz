#pragma once
// Levels of the player's Custom folder (<game folder>/Custom/*.wwd). In a network game such a level is called
// "CUSTOM/<file name>". That name may come from another player, so it is only compared with the names in the own folder
// and never becomes part of a path.
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "assets/world.h"

namespace gruntz {

inline constexpr char kCustomMapPrefix[] = "CUSTOM/";
// Longer names do not fit into the lobby message (net::kMaxMapPath).
constexpr size_t kMaxCustomMapName = 72;

bool is_custom_map(const std::string& map);
// The last part of a path with either separator: what may be shown and logged of a file of the player.
std::string file_name_of(const std::string& path);
// A level in the log: its path in the archive, or the file name alone of a level on the disk.
std::string level_label(const GameData& data, const std::string& path);

// The level, or nothing when the file is broken or cannot be read. The log then names the file without its folder.
std::optional<WwdLevel> read_custom_level(const std::string& file);
// A Battlez map on which the host (team 0) and at least one more team have a place to put their gruntz.
bool fits_network_game(const WwdLevel& level);

// "CUSTOM/<file name>" of every level in the folder that fits a network game.
std::vector<std::string> custom_net_maps(const std::string& custom_dir);
// The own file name for such a map, empty when there is none. The same spelling goes first, then any upper and lower
// case, because Windows does not tell them apart.
std::string find_custom_map(const std::string& custom_dir, const std::string& map);

}  // namespace gruntz
