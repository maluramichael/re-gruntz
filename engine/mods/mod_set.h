#pragma once
// The mods in the folder mods/ beside the program: load order, description and the files they lay over the game data
// (docs/modding.md). The original has no mods, this is a definition of the engine. This part only reads files, the
// launcher and the engine share it. The Lua scripts of the mods run in scripting/mod_scripts.h.
#include <map>
#include <string>
#include <vector>

#include "assets/overlay.h"
#include "mods/level_diff.h"

namespace gruntz {

// For "min_engine" in mod.ini: the version in which the interface for mods last grew. For "api": the number of the Lua
// interface, it only changes when something is removed or behaves differently.
constexpr const char* kEngineVersion = "0.10";
constexpr const char* kLuaApiVersion = "1";
constexpr const char* kLoadOrderFile = "load_order.txt";
constexpr const char* kModIniFile = "mod.ini";
constexpr const char* kDataFolder = "data";      // its files stand for the archive files of the same path
constexpr const char* kLevelsFolder = "levels";  // differences to levels (mods/level_diff.h)
constexpr const char* kTextsFile = "texts.txt";  // "<number> = <text>" replaces a text of Gruntz.exe

std::string default_mods_dir();

struct ModInfo {
    std::string folder;  // name below mods/
    std::string dir;     // full path
    std::string name;    // from mod.ini, else the folder
    std::string version, author, description, min_engine;
    std::string script;  // Lua file in the folder of the mod, empty: data only
    std::string api;     // version of the Lua interface the script is written for
    std::vector<LevelDiff> levels;
    bool participates = true;  // false: written for a newer engine, the whole mod is left out
    bool script_ok = false;    // the script may run
    std::string note;          // what does not fit, for the log
    std::string label() const { return version.empty() ? name : name + " " + version; }
};

// A line of load_order.txt: "<folder>", or "# <folder>" for a mod that is switched off.
struct LoadLine {
    std::string folder;
    bool enabled = true;
};

// Two active mods bring the same file or text, or change the same spot of a level: the upper one wins.
struct ModConflict {
    std::string file;
    std::string winner, loser;  // names of the mods
};

class ModSet {
public:
    // The active mods of mods_dir/load_order.txt. Without the file there are none.
    static ModSet load(const std::string& mods_dir);
    // The same with these lines instead of the file: the launcher checks a selection that is not saved yet.
    static ModSet build(const std::string& mods_dir, const std::vector<LoadLine>& lines);

    bool empty() const { return mods_.empty(); }
    const std::vector<ModInfo>& mods() const { return mods_; }  // the most important first
    const std::vector<ModConflict>& conflicts() const { return conflicts_; }
    // Lines that were not loaded, with the reason.
    const std::vector<std::string>& skipped() const { return skipped_; }
    const GameOverlay& overlay() const { return overlay_; }
    // What all mods together change in this level, empty for most.
    LevelDiff level_diff(const std::string& level_path) const;
    // "Big Coinz 1.2, Health bars 1.0": what a saved game was played with.
    std::string label() const;
    void log_summary() const;

private:
    void add_files(const ModInfo& mod);
    void add_texts(const ModInfo& mod);
    void note_level_conflicts();
    // True when no mod further up has `what`; otherwise notes the conflict.
    bool claim(const std::string& what, const ModInfo& mod);

    std::vector<ModInfo> mods_;
    std::vector<ModConflict> conflicts_;
    std::vector<std::string> skipped_;
    GameOverlay overlay_;
    std::map<std::string, const ModInfo*> owners_;  // only while build() runs
};

std::vector<LoadLine> parse_load_order(const std::string& text);
bool same_folder(const std::string& a, const std::string& b);  // upper and lower case do not matter
// One plain part of a path, no drive, device or ".." name.
bool valid_folder_name(const std::string& name);
ModInfo read_mod_info(const std::string& mods_dir, const std::string& folder);

}  // namespace gruntz
