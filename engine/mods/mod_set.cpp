#include "mods/mod_set.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <exception>

#include "core/file.h"
#include "core/log.h"
#include "mods/mod_text.h"
#include "re/mod_manifest.h"

namespace gruntz::mods {
namespace {

constexpr int kMaxDepth = 16;

std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool same_folder(const std::string& a, const std::string& b) {
    return lower(a) == lower(b);
}

// Files and folders that systems and editors leave behind (".DS_Store", "Thumbs.db") are no game files.
bool is_leftover(const std::string& name) {
    return name[0] == '.' || lower(name) == "thumbs.db" || lower(name) == "desktop.ini";
}

// The files below dir, as paths relative to it.
void walk_files(const std::string& dir, const std::string& rel, int depth, std::vector<std::string>& out) {
    if (depth > kMaxDepth) return;
    for (const DirEntry& e : list_directory(dir)) {
        if (is_leftover(e.name)) continue;
        const std::string below = rel.empty() ? e.name : rel + "/" + e.name;
        if (e.is_directory)
            walk_files(path_join(dir, e.name), below, depth + 1, out);
        else
            out.push_back(below);
    }
}

std::string with_line_breaks(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        const bool line_break = text.compare(i, 2, "\\n") == 0;
        out += line_break ? '\n' : text[i];
        if (line_break) ++i;
    }
    return out;
}

void check_script(ModInfo& info) {
    const re::ScriptStatus status = re::script_status(info.script, info.api, kLuaApiVersion);
    if (status == re::ScriptStatus::None) return;
    info.participates = status != re::ScriptStatus::ApiTooNew;
    info.script_ok = status == re::ScriptStatus::Ok && file_exists(path_join(info.dir, info.script));
    if (status != re::ScriptStatus::Ok)
        info.note = re::script_status_text(status, info.api, kLuaApiVersion);
    else if (!info.script_ok)
        info.note = "script file " + info.script + " is missing";
}

}  // namespace

std::string default_mods_dir() {
    return path_join(program_directory(), "mods");
}

bool valid_folder_name(const std::string& name) {
    return !name.empty() && name[0] != '.' && name.find_first_of("/\\") == std::string::npos &&
           re::is_safe_relative_path(name);
}

std::vector<LoadLine> parse_load_order(const std::string& text) {
    std::vector<LoadLine> out;
    for (const std::string& raw : lines_of(text)) {
        LoadLine line{trimmed(raw)};
        if (!line.folder.empty() && line.folder[0] == '#') line = {trimmed(line.folder.substr(1)), false};
        const auto same = [&line](const LoadLine& l) { return same_folder(l.folder, line.folder); };
        if (valid_folder_name(line.folder) && std::none_of(out.begin(), out.end(), same)) out.push_back(line);
    }
    return out;
}

ModInfo read_mod_info(const std::string& mods_dir, const std::string& folder) {
    ModInfo info;
    info.folder = folder;
    info.dir = path_join(mods_dir, folder);
    const std::string ini = path_join(info.dir, kModIniFile);
    const re::ModManifest m = re::ModManifest::parse(file_exists(ini) ? read_mod_text(ini) : std::string());
    info.name = m.name.empty() ? folder : m.name;
    info.version = m.version;
    info.author = m.author;
    info.description = m.description;
    info.min_engine = m.min_engine;
    info.script = m.script;
    info.api = m.api;
    if (!info.min_engine.empty() && re::compare_versions(info.min_engine, kEngineVersion) > 0) {
        info.participates = false;
        info.note = "needs engine " + info.min_engine + " (this is " + kEngineVersion + ")";
    } else {
        check_script(info);
    }
    return info;
}

ModSet ModSet::load(const std::string& mods_dir) {
    const std::string order = path_join(mods_dir, kLoadOrderFile);
    return file_exists(order) ? build(mods_dir, parse_load_order(read_mod_text(order))) : ModSet();
}

ModSet ModSet::build(const std::string& mods_dir, const std::vector<LoadLine>& lines) {
    ModSet set;
    for (const LoadLine& line : lines) {
        if (!line.enabled) continue;
        if (!valid_folder_name(line.folder) || !directory_exists(path_join(mods_dir, line.folder))) {
            set.skipped_.push_back(line.folder + ": folder missing");
            continue;
        }
        ModInfo info = read_mod_info(mods_dir, line.folder);
        if (info.participates)
            set.mods_.push_back(std::move(info));
        else
            set.skipped_.push_back(info.name + ": " + info.note);
    }
    for (const ModInfo& mod : set.mods_) {
        set.add_files(mod);
        set.add_texts(mod);
    }
    set.owners_.clear();
    return set;
}

bool ModSet::claim(const std::string& what, const ModInfo& mod) {
    const auto [owner, is_new] = owners_.emplace(what, &mod);
    if (!is_new && owner->second != &mod) conflicts_.push_back({what, owner->second->name, mod.name});
    return is_new;
}

void ModSet::add_files(const ModInfo& mod) {
    const std::string dir = path_join(mod.dir, kDataFolder);
    std::vector<std::string> files;
    walk_files(dir, "", 0, files);
    for (const std::string& file : files) {
        const std::string path = overlay_path(file);
        if (claim(path, mod)) overlay_.files[path] = path_join(dir, file);
    }
}

void ModSet::add_texts(const ModInfo& mod) {
    const std::string file = path_join(mod.dir, kTextsFile);
    if (!file_exists(file)) return;
    for (const std::string& line : lines_of(read_mod_text(file))) {
        const size_t equals = line.find('=');
        const uint32_t number = uint32_t(std::strtoul(line.c_str(), nullptr, 10));
        if (equals == std::string::npos || number == 0) continue;
        if (claim("text " + std::to_string(number), mod))
            overlay_.texts[number] = with_line_breaks(utf8_to_font_text(trimmed(line.substr(equals + 1))));
    }
}

std::string ModSet::label() const {
    std::string out;
    for (const ModInfo& mod : mods_) out += (out.empty() ? "" : ", ") + mod.label();
    return out;
}

void ModSet::log_summary() const {
    if (!mods_.empty())
        log_line("Mods: %zu active, %zu files, %zu texts", mods_.size(), overlay_.files.size(), overlay_.texts.size());
    for (const ModInfo& m : mods_)
        log_line("  %s [%s]%s %s", m.label().c_str(), m.folder.c_str(), m.script_ok ? " with script" : "",
                 m.note.c_str());
    for (const ModConflict& c : conflicts_)
        log_line("Mod conflict: %s: \"%s\" wins over \"%s\"", c.file.c_str(), c.winner.c_str(), c.loser.c_str());
    for (const std::string& s : skipped_) log_line("Mod skipped: %s", s.c_str());
}

}  // namespace gruntz::mods
