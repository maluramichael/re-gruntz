#include "core/game_options.h"

#include <cstdlib>
#include <fstream>

namespace gruntz {

double GameOptions::scroll_speed() const {
    static const double kSpeeds[kScrollLevels] = {200, 300, 400, 550, 700};
    return kSpeeds[(scroll < 1 ? 1 : scroll > kScrollLevels ? kScrollLevels : scroll) - 1];
}

void GameOptions::clamp() {
    auto c = [](int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; };
    sound = c(sound, 0, kSteps);
    music = c(music, 0, kSteps);
    scroll = c(scroll, 1, kScrollLevels);
}

void read_game_options(const std::string& path, GameOptions& o) {
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.pop_back();
        const int v = std::atoi(line.c_str() + eq + 1);
        if (key == "sound_volume") o.sound = v;
        else if (key == "music_volume") o.music = v;
        else if (key == "scroll_speed") o.scroll = v;
    }
    o.clamp();
}

bool write_game_options(const std::string& path, const GameOptions& o) {
    std::ofstream out(path, std::ios::trunc);
    out << "# re-gruntz, Optionen aus dem Menü (0 bis 10, Scrollgeschwindigkeit 1 bis 5)\n"
        << "sound_volume = " << o.sound << "\n"
        << "music_volume = " << o.music << "\n"
        << "scroll_speed = " << o.scroll << "\n";
    return bool(out);
}

}  // namespace gruntz
