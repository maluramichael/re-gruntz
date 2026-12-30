#include "assets/custom_levels.h"

#include <algorithm>
#include <exception>

#include "assets/rez_archive.h"
#include "core/file.h"
#include "core/log.h"

namespace gruntz {

namespace {

constexpr int kTileSize = 32;  // the only size the rules can play on
constexpr int kTeams = 4;

// Plain ASCII, as the lobby message takes nothing else. Windows also finds "x.wwdold" for "*.wwd".
bool valid_name(const std::string& name) {
    const std::string upper = normalize_rez_path(name);
    return name.size() > 4 && name.size() <= kMaxCustomMapName && upper.compare(upper.size() - 4, 4, ".WWD") == 0 &&
           std::all_of(name.begin(), name.end(), [](char c) { return c >= 32 && c <= 126; });
}

}  // namespace

bool is_custom_map(const std::string& map) {
    return map.rfind(kCustomMapPrefix, 0) == 0;
}

std::string file_name_of(const std::string& path) {
    return path.substr(path.find_last_of("/\\") + 1);
}

std::string level_label(const GameData& data, const std::string& path) {
    return data.find(path) ? path : file_name_of(path);
}

std::optional<WwdLevel> read_custom_level(const std::string& file) {
    std::vector<uint8_t> bytes;
    try {
        bytes = read_file(file);
    } catch (const std::exception&) {  // its text has the whole path
        log_line("Custom level %s cannot be read", file_name_of(file).c_str());
        return std::nullopt;
    }
    try {
        return WwdLevel::decode(ByteView{bytes.data(), bytes.size()});
    } catch (const std::exception& ex) {
        log_line("Custom level %s is broken: %s", file_name_of(file).c_str(), ex.what());
        return std::nullopt;
    }
}

bool fits_network_game(const WwdLevel& level) {
    if (level.name.find("Battlez") == std::string::npos) return false;
    const WwdPlane& plane = level.main_plane();
    if (plane.tile_width != kTileSize || plane.tile_height != kTileSize) return false;
    bool has_place[kTeams] = {};
    for (const WwdObject& o : plane.objects)
        if (o.logic == "GruntCreationPoint" && o.smarts >= 0 && o.smarts < kTeams) has_place[o.smarts] = true;
    return has_place[0] && std::any_of(has_place + 1, has_place + kTeams, [](bool place) { return place; });
}

std::vector<std::string> custom_net_maps(const std::string& custom_dir) {
    std::vector<std::string> maps;
    for (const std::string& name : list_files(custom_dir, "*.wwd")) {
        if (!valid_name(name)) continue;
        const std::optional<WwdLevel> level = read_custom_level(path_join(custom_dir, name));
        if (level && fits_network_game(*level)) maps.push_back(kCustomMapPrefix + name);
    }
    return maps;
}

std::string find_custom_map(const std::string& custom_dir, const std::string& map) {
    if (!is_custom_map(map)) return {};
    std::string wanted = map.substr(sizeof(kCustomMapPrefix) - 1);
    if (!valid_name(wanted)) return {};
    const std::vector<std::string> names = list_files(custom_dir, "*.wwd");
    if (std::find(names.begin(), names.end(), wanted) != names.end()) return wanted;
    const auto same = std::find_if(names.begin(), names.end(), [&wanted](const std::string& name) {
        return valid_name(name) && normalize_rez_path(name) == normalize_rez_path(wanted);
    });
    return same == names.end() ? std::string() : *same;
}

}  // namespace gruntz
