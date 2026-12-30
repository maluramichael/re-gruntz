#include "core/game_options.h"

#include <cstdlib>
#include <sstream>

#include "core/file.h"

namespace gruntz {

namespace {

std::string trimmed(const std::string& text) {
    const char* const blank = " \t\r";
    const size_t first = text.find_first_not_of(blank);
    return first == std::string::npos ? std::string() : text.substr(first, text.find_last_not_of(blank) - first + 1);
}

// The performance keys are those of anvil (re/perf.h), literal here for test_launcher.
void read_other(const std::string& key, const std::string& value, GameOptions& o) {
    if (key == "match_report") o.match_report = value == "1";
    if (key == "load_mods") o.load_mods = value != "0";
    if (key == "player_name") o.player_name = value;
    if (key == "performance_display") o.performance_display = re::perf::level_from(value);
    if (key == "performance_corner") o.performance_corner = re::perf::corner_from(value);
}

}  // namespace

double GameOptions::scroll_speed() const {
    static const double kSpeeds[kScrollLevels] = {200, 300, 400, 550, 700};
    return kSpeeds[(scroll < 1 ? 1 : scroll > kScrollLevels ? kScrollLevels : scroll) - 1];
}

void GameOptions::clamp() {
    auto c = [](int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; };
    sound = c(sound, 0, kSteps);
    voice = c(voice, 0, kSteps);
    music = c(music, 0, kSteps);
    scroll = c(scroll, 1, kScrollLevels);
    for (int& b : battle_opponent) b = c(b, 0, 3);
    battle_max_gruntz = c(battle_max_gruntz, 1, 15);
    menu_key = c(menu_key, 1, 12);
}

void read_game_options(const std::string& path, GameOptions& o) {
    std::istringstream in = text_stream(path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.pop_back();
        const int v = std::atoi(line.c_str() + eq + 1);
        if (key == "sound_volume")
            o.sound = v;
        else if (key == "voice_volume")
            o.voice = v;
        else if (key == "music_volume")
            o.music = v;
        else if (key == "scroll_speed")
            o.scroll = v;
        else if (key == "battle_opponent1")
            o.battle_opponent[0] = v;
        else if (key == "battle_opponent2")
            o.battle_opponent[1] = v;
        else if (key == "battle_opponent3")
            o.battle_opponent[2] = v;
        else if (key == "battle_max_gruntz")
            o.battle_max_gruntz = v;
        else if (key == "skip_intro")
            o.skip_intro = v != 0;
        else if (key == "easy_mode")
            o.easy_mode = v != 0;
        else if (key == "menu_key")
            o.menu_key = v;
        else if (key == "cheats")
            o.cheats = v != 0;
        else if (key == "lobby_server")
            o.lobby_server = trimmed(line.substr(eq + 1));
        else
            read_other(key, trimmed(line.substr(eq + 1)), o);
    }
    o.clamp();
}

bool write_game_options(const std::string& path, const GameOptions& o) {
    std::ostringstream out;
    out << "# re-gruntz, Optionen aus dem Menü (0 bis 10, Scrollgeschwindigkeit 1 bis 5)\n"
        << "sound_volume = " << o.sound << "\n"
        << "voice_volume = " << o.voice << "\n"
        << "music_volume = " << o.music << "\n"
        << "scroll_speed = " << o.scroll << "\n"
        << "# Battlez Setup: Gegner 1 bis 3 (0 none, 1 easy, 2 normal, 3 difficult), MaxGruntz 1 bis 15\n"
        << "battle_opponent1 = " << o.battle_opponent[0] << "\n"
        << "battle_opponent2 = " << o.battle_opponent[1] << "\n"
        << "battle_opponent3 = " << o.battle_opponent[2] << "\n"
        << "battle_max_gruntz = " << o.battle_max_gruntz << "\n"
        << "# Logo und Intro beim Start ueberspringen (1) oder wie im Original zeigen (0)\n"
        << "skip_intro = " << (o.skip_intro ? 1 : 0) << "\n"
        << "# Taste des internen Menüs im Spiel: Nummer der F-Taste, 1 bis 12\n"
        << "menu_key = " << o.menu_key << "\n"
        << "easy_mode = " << (o.easy_mode ? 1 : 0) << "\n"
        << "# Cheats: the teleporter in the in-game menu (1)\n"
        << "cheats = " << (o.cheats ? 1 : 0) << "\n"
        << "# Server with the list of open network games, host:port or none\n"
        << "lobby_server = " << o.lobby_server << "\n"
        << "# Player name in network games\n"
        << "player_name = " << o.player_name << "\n"
        << "# Anonymous match report after a network game you host (1), off by default\n"
        << "match_report = " << (o.match_report ? 1 : 0) << "\n"
        << "# Mods of mods/load_order.txt: load them (1) or play the plain game (0)\n"
        << "load_mods = " << (o.load_mods ? 1 : 0) << "\n"
        << "# Performance display (Ctrl+F11): off, small, detailed, and its corner top_left ... bottom_right\n"
        << re::perf::kLevelKey << " = " << re::perf::kLevelNames[int(o.performance_display)] << "\n"
        << re::perf::kCornerKey << " = " << re::perf::kCornerNames[int(o.performance_corner)] << "\n";
    return write_text_file(path, out.str());
}

}  // namespace gruntz
