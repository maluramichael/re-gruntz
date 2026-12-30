#include "flow/save_game.h"

#include <cstdlib>
#include <sstream>

#include "core/file.h"

namespace gruntz {

namespace {
// Loading plays the whole level again: a time beyond a day comes from a broken file and would never end.
constexpr uint32_t kMaxLevelTimeMs = 24u * 60 * 60 * 1000;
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
    for (const GameCommand& c : s.commands)
        out << c.time_ms << " " << char(c.kind) << " " << c.a << " " << c.b << " " << c.c << " " << c.d << " "
            << (c.add ? 1 : 0) << "\n";
    return write_text_file(path, out.str());
}

bool read_save_game(const std::string& path, SaveGame& s) {
    std::string text;
    read_text_file(path, text);
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line) || line.compare(0, 16, "re-gruntz save 1") != 0) return false;
    s = SaveGame();
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.compare(0, 6, "level ") == 0) {
            s.level_path = line.substr(6);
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
        else if (!key.empty()) {
            GameCommand c;
            char kind = 0;
            int add = 0;
            c.time_ms = uint32_t(std::strtoul(key.c_str(), nullptr, 10));
            if (!(ls >> kind >> c.a >> c.b >> c.c >> c.d >> add)) return false;
            c.kind = GameCommand::Kind(kind);
            if (c.time_ms > kMaxLevelTimeMs) return false;
            c.add = add != 0;
            s.commands.push_back(c);
        }
    }
    return !s.level_path.empty() && s.time_ms <= kMaxLevelTimeMs;
}

}  // namespace gruntz
