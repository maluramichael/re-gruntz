#include "mods/level_files.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <exception>
#include <stdexcept>

#include "assets/rez_entry.h"
#include "core/file.h"
#include "core/log.h"
#include "mods/mod_set.h"
#include "mods/mod_text.h"
#include "re/mod_manifest.h"

namespace gruntz {
namespace {

void write_text(const std::string& path, const std::string& text) {
    write_file(path, std::vector<uint8_t>(text.begin(), text.end()));
}

std::string level_dir(const std::string& mods_dir, const std::string& folder) {
    return path_join(path_join(mods_dir, folder), kLevelsFolder);
}

LevelDiff read_diff_file(const std::string& path) {
    try {
        return parse_diff(read_mod_text(path));
    } catch (const std::exception& ex) {
        throw std::runtime_error(path + ": " + ex.what());
    }
}

// "AREA1/WORLDZ/LEVEL1.WWD" -> "AREA1_WORLDZ_LEVEL1.diff". Only a name, the level itself stands in the file.
std::string diff_file_name(const std::string& level_path) {
    std::string name = level_path.substr(0, level_path.rfind('.'));
    for (char& c : name)
        if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
    return name + ".diff";
}

// Where the mod keeps this level, else the file a new one would get.
std::string diff_path(const std::string& mods_dir, const std::string& folder, const std::string& level_path) {
    return path_join(level_dir(mods_dir, folder), diff_file_name(normalize_rez_path(level_path)));
}

void create_mod(const std::string& mods_dir, const std::string& folder) {
    const std::string dir = path_join(mods_dir, folder);
    if (!make_directory(mods_dir) || !make_directory(dir) || !make_directory(level_dir(mods_dir, folder)))
        throw std::runtime_error("folder cannot be created: " + dir);
    const std::string ini = path_join(dir, kModIniFile);
    if (!file_exists(ini)) write_text(ini, "[mod]\nname = " + folder + "\nversion = 1.0\n");
    const std::string path = path_join(mods_dir, kLoadOrderFile);
    const std::string text = file_exists(path) ? read_mod_text(path) : std::string();
    const std::vector<LoadLine> order = parse_load_order(text);
    if (std::none_of(order.begin(), order.end(), [&](const LoadLine& l) { return same_folder(l.folder, folder); }))
        write_text(path, folder + "\n" + text);
}

}  // namespace

bool valid_mod_folder(const std::string& folder) {
    return !folder.empty() && folder.size() <= 64 && re::is_safe_relative_path(folder) &&
           std::all_of(folder.begin(), folder.end(),
                       [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_'; });
}

std::vector<LevelDiff> read_level_diffs(const std::string& mods_dir, const std::string& folder) {
    std::vector<LevelDiff> levels;
    const std::string dir = level_dir(mods_dir, folder);
    for (const std::string& name : list_files(dir, "*.diff")) {
        try {
            levels.push_back(read_diff_file(path_join(dir, name)));
        } catch (const std::exception& ex) {
            log_line("Mod %s: level left out, %s", folder.c_str(), ex.what());
        }
    }
    return levels;
}

std::optional<LevelDiff> read_level_diff(const std::string& mods_dir, const std::string& folder,
                                         const std::string& level_path) {
    const std::string path = diff_path(mods_dir, folder, level_path);
    if (!file_exists(path)) return std::nullopt;
    return read_diff_file(path);
}

void write_level_diff(const std::string& mods_dir, const std::string& folder, const LevelDiff& diff) {
    if (!valid_mod_folder(folder)) throw std::runtime_error("no name for a mod folder: " + folder);
    const std::string path = diff_path(mods_dir, folder, diff.level);
    if (diff.empty()) {
        std::remove(path.c_str());
        return;
    }
    create_mod(mods_dir, folder);
    write_text(path, format_diff(diff));
}

}  // namespace gruntz
