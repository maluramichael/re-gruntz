#include "flow/save_game.h"

#include <cstdlib>
#include <sstream>

#include "core/file.h"
#include "re/file.h"

namespace gruntz {

namespace {
// Loading plays the whole level again: a time beyond a day comes from a broken file and would never end.
constexpr uint32_t kMaxLevelTimeMs = 24u * 60 * 60 * 1000;

bool read_values(std::istream& in, int (&values)[4], int lowest, int highest) {
    for (int& v : values)
        if (!(in >> v) || v < lowest || v > highest) return false;
    return true;
}

// The ranges are those Game::start_battle accepts: difficulty -1 is a human, at most 15 Gruntz.
bool read_battle(std::istream& in, Game::BattleSetup& battle) {
    int active[4];
    if (!read_values(in, active, 0, 1) || !read_values(in, battle.difficulty, -1, 2) ||
        !read_values(in, battle.max_gruntz, 1, 15))
        return false;
    for (int t = 0; t < 4; ++t) battle.active[t] = active[t] != 0;
    return true;
}

// Up to 0.11.0 the path of a custom level was written in the ANSI code page of Windows.
std::string saved_level_path(const std::string& path) {
    const std::string old = re::from_ansi(path);
    return !file_exists(path) && file_exists(old) ? old : path;
}

// A command line starts with its time, which the caller has read already.
bool read_command(const std::string& time, std::istream& in, GameCommand& c) {
    char kind = 0;
    int add = 0;
    c.time_ms = uint32_t(std::strtoul(time.c_str(), nullptr, 10));
    if (!(in >> kind >> c.a >> c.b >> c.c >> c.d >> add)) return false;
    c.kind = GameCommand::Kind(kind);
    c.add = add != 0;
    return c.time_ms <= kMaxLevelTimeMs;
}
}  // namespace

bool write_save_game(const std::string& path, const SaveGame& s) {
    std::ostringstream out;
    out << "re-gruntz save 1\n"
        << "level " << s.level_path << "\n"
        << "time " << s.time_ms << "\n"
        << "camera " << s.cam_x << " " << s.cam_y << "\n";
    if (s.easy) out << "easy 1\n";
    if (s.mods) out << "mods " << s.mods << "\n";
    if (!s.mod_names.empty()) out << "mod_names " << s.mod_names << "\n";
    if (s.battle) {
        out << "battle";
        for (const bool active : s.battle->active) out << " " << (active ? 1 : 0);
        for (const int difficulty : s.battle->difficulty) out << " " << difficulty;
        for (const int max_gruntz : s.battle->max_gruntz) out << " " << max_gruntz;
        out << "\n";
    }
    for (const GameCommand& c : s.commands)
        out << c.time_ms << " " << char(c.kind) << " " << c.a << " " << c.b << " " << c.c << " " << c.d << " "
            << (c.add ? 1 : 0) << "\n";
    return write_text_file(path, out.str());
}

bool read_save_game(const std::string& path, SaveGame& s) {
    std::istringstream in = text_stream(path);
    std::string line;
    if (!std::getline(in, line) || line.compare(0, 16, "re-gruntz save 1") != 0) return false;
    s = SaveGame();
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.compare(0, 6, "level ") == 0) {
            s.level_path = saved_level_path(line.substr(6));
            continue;
        }
        if (line.compare(0, 10, "mod_names ") == 0) {
            s.mod_names = line.substr(10);
            continue;
        }
        std::istringstream ls(line);
        std::string key;
        ls >> key;
        if (key == "time")
            ls >> s.time_ms;
        else if (key == "camera")
            ls >> s.cam_x >> s.cam_y;
        else if (key == "easy")
            ls >> s.easy;
        else if (key == "mods")
            ls >> s.mods;
        else if (key == "battle") {
            if (!read_battle(ls, s.battle.emplace())) return false;
        } else if (!key.empty()) {
            GameCommand c;
            if (!read_command(key, ls, c)) return false;
            s.commands.push_back(c);
        }
    }
    return !s.level_path.empty() && s.time_ms <= kMaxLevelTimeMs;
}

}  // namespace gruntz
