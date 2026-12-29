#include "mods/mod_set.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <exception>
#include <sstream>
#include <stdexcept>

#include "assets/rez_archive.h"
#include "core/file.h"
#include "core/log.h"

namespace gruntz {
namespace {

constexpr char kOrderFile[] = "load_order.txt";
constexpr size_t kMaxFileSize = 4 << 20;

std::string read_text(const std::string& path) {
    const std::vector<uint8_t> bytes = read_file(path);
    if (bytes.size() > kMaxFileSize) throw std::runtime_error("file too large: " + path);
    return std::string(bytes.begin(), bytes.end());
}

void write_text(const std::string& path, const std::string& text) {
    write_file(path, std::vector<uint8_t>(text.begin(), text.end()));
}

std::string level_dir(const std::string& mods_dir, const std::string& folder) {
    return path_join(path_join(mods_dir, folder), "levels");
}

LevelDiff read_diff_file(const std::string& path) {
    try {
        return parse_diff(read_text(path));
    } catch (const std::exception& ex) {
        throw std::runtime_error(path + ": " + ex.what());
    }
}

struct OrderLine {
    std::string folder;
    bool active = true;
};

std::vector<OrderLine> read_order(const std::string& mods_dir) {
    std::vector<OrderLine> order;
    const std::string path = path_join(mods_dir, kOrderFile);
    if (!file_exists(path)) return order;
    std::istringstream in(read_text(path));
    std::string line;
    while (std::getline(in, line)) {
        const size_t from = line.find_first_not_of("# \t\r");
        if (from == std::string::npos) continue;
        const size_t to = line.find_last_not_of(" \t\r");
        order.push_back({line.substr(from, to - from + 1), line.find('#') > from});
    }
    return order;
}

bool is_mod(const std::string& mods_dir, const std::string& folder) {
    return file_exists(path_join(path_join(mods_dir, folder), "mod.ini")) ||
           !list_files(level_dir(mods_dir, folder), "*.diff").empty();
}

Mod read_mod(const std::string& mods_dir, const std::string& folder) {
    Mod mod;
    mod.folder = folder;
    const std::string ini = path_join(path_join(mods_dir, folder), "mod.ini");
    if (file_exists(ini)) mod.info = re::ModManifest::parse(read_text(ini));
    if (mod.info.name.empty()) mod.info.name = folder;
    const std::string dir = level_dir(mods_dir, folder);
    for (const std::string& name : list_files(dir, "*.diff")) {
        try {
            mod.levels.push_back(read_diff_file(path_join(dir, name)));
        } catch (const std::exception& ex) {
            log_line("Mod %s: level left out, %s", folder.c_str(), ex.what());
        }
    }
    return mod;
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
    const std::string dir = level_dir(mods_dir, folder);
    return path_join(dir, diff_file_name(normalize_rez_path(level_path)));
}

void create_mod(const std::string& mods_dir, const std::string& folder) {
    const std::string dir = path_join(mods_dir, folder);
    if (!make_directory(mods_dir) || !make_directory(dir) || !make_directory(level_dir(mods_dir, folder)))
        throw std::runtime_error("folder cannot be created: " + dir);
    const std::string ini = path_join(dir, "mod.ini");
    if (!file_exists(ini)) write_text(ini, "[mod]\nname = " + folder + "\nversion = 1.0\n");
    const std::vector<OrderLine> order = read_order(mods_dir);
    if (std::any_of(order.begin(), order.end(), [&](const OrderLine& l) { return l.folder == folder; })) return;
    const std::string path = path_join(mods_dir, kOrderFile);
    write_text(path, folder + "\n" + (file_exists(path) ? read_text(path) : std::string()));
}

}  // namespace

ModSet ModSet::load(const std::string& mods_dir) {
    ModSet set;
    try {
        for (const OrderLine& line : read_order(mods_dir)) {
            if (!line.active) continue;
            if (!re::is_safe_relative_path(line.folder)) {
                log_line("Mod left out, no folder below mods: %s", line.folder.c_str());
                continue;
            }
            const bool twice =
                std::any_of(set.mods_.begin(), set.mods_.end(), [&](const Mod& m) { return m.folder == line.folder; });
            if (twice || !is_mod(mods_dir, line.folder)) {
                log_line("Mod left out, %s: %s", twice ? "listed twice" : "no such mod", line.folder.c_str());
                continue;
            }
            set.mods_.push_back(read_mod(mods_dir, line.folder));
            const Mod& mod = set.mods_.back();
            log_line("Mod %zu: %s, %zu levels", set.mods_.size(), mod.info.name.c_str(), mod.levels.size());
        }
    } catch (const std::exception& ex) {
        log_line("Mods not readable: %s", ex.what());
    }
    return set;
}

LevelDiff ModSet::level_diff(const std::string& level_path) const {
    LevelDiff all;
    all.level = normalize_rez_path(level_path);
    for (const Mod& mod : mods_)
        for (const LevelDiff& diff : mod.levels) {
            if (diff.level != all.level) continue;
            const uint32_t original = all.original ? all.original : diff.original;
            all = merge_diffs(diff, all);
            all.original = original;
        }
    return all;
}

bool valid_mod_folder(const std::string& folder) {
    return !folder.empty() && folder.size() <= 64 && re::is_safe_relative_path(folder) &&
           std::all_of(folder.begin(), folder.end(),
                       [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_'; });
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
