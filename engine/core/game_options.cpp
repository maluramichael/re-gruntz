#include "core/game_options.h"

#include <cstdlib>

#include "core/file.h"
#include "core/ini_rules.h"
#include "re/strings.h"

namespace gruntz {

namespace {

// A new file: the comments stand above their keys, write_game_options fills in the values.
constexpr const char* kNewFile =
    "# re-gruntz, Optionen aus dem Menü (0 bis 10, Scrollgeschwindigkeit 1 bis 5)\n"
    "sound_volume = \nvoice_volume = \nmusic_volume = \nscroll_speed = \n"
    "# Battlez Setup: Gegner 1 bis 3 (0 none, 1 easy, 2 normal, 3 difficult), MaxGruntz 1 bis 15\n"
    "battle_opponent1 = \nbattle_opponent2 = \nbattle_opponent3 = \nbattle_max_gruntz = \n"
    "# Logo und Intro beim Start ueberspringen (1) oder wie im Original zeigen (0)\n"
    "skip_intro = \n"
    "# Taste des internen Menüs im Spiel: Nummer der F-Taste, 1 bis 12\n"
    "menu_key = \neasy_mode = \n"
    "# Cheats: the teleporter in the in-game menu (1)\n"
    "cheats = \n"
    "# Server with the list of open network games, host:port or none\n"
    "lobby_server = \n"
    "# Player name in network games\n"
    "player_name = \n"
    "# Anonymous match report after a network game you host (1), off by default\n"
    "match_report = \n"
    "# Mods of mods/load_order.txt: load them (1) or play the plain game (0)\n"
    "load_mods = \n"
    "# Performance display (Ctrl+F11): off, small, detailed, and its corner top_left ... bottom_right\n"
    "performance_display = \nperformance_corner = \n";

// Without outer blanks, which IniFile keeps in quotes: a name is cut to its length after that.
void read_text(const re::IniFile& ini, const char* key, std::string& value) {
    if (const auto text = ini.get("", key)) value = re::trim(*text);
}

// Leading digits count and a word is 0, not get_int: the launcher reads its sliders the same way.
void read_number(const re::IniFile& ini, const char* key, int& value) {
    if (const auto text = ini.get("", key)) value = std::atoi(text->c_str());
}

void read_switch(const re::IniFile& ini, const char* key, bool& value) {
    int number = value ? 1 : 0;
    read_number(ini, key, number);
    value = number != 0;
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
    re::IniFile ini(ini_rules());
    ini.load(path);
    read_number(ini, "sound_volume", o.sound);
    read_number(ini, "voice_volume", o.voice);
    read_number(ini, "music_volume", o.music);
    read_number(ini, "scroll_speed", o.scroll);
    read_number(ini, "battle_opponent1", o.battle_opponent[0]);
    read_number(ini, "battle_opponent2", o.battle_opponent[1]);
    read_number(ini, "battle_opponent3", o.battle_opponent[2]);
    read_number(ini, "battle_max_gruntz", o.battle_max_gruntz);
    read_number(ini, "menu_key", o.menu_key);
    read_switch(ini, "skip_intro", o.skip_intro);
    read_switch(ini, "easy_mode", o.easy_mode);
    read_switch(ini, "cheats", o.cheats);
    read_text(ini, "lobby_server", o.lobby_server);
    read_text(ini, "player_name", o.player_name);
    std::string match_report = o.match_report ? "1" : "0", load_mods = o.load_mods ? "1" : "0";
    read_text(ini, "match_report", match_report);
    read_text(ini, "load_mods", load_mods);
    o.match_report = match_report == "1";
    o.load_mods = load_mods != "0";
    // The performance keys are those of anvil (re/perf.h), literal here for test_launcher.
    std::string display = re::perf::kLevelNames[int(o.performance_display)];
    std::string corner = re::perf::kCornerNames[int(o.performance_corner)];
    read_text(ini, "performance_display", display);
    read_text(ini, "performance_corner", corner);
    o.performance_display = re::perf::level_from(display);
    o.performance_corner = re::perf::corner_from(corner);
    o.clamp();
}

bool write_game_options(const std::string& path, const GameOptions& o) {
    re::IniFile ini(ini_rules());
    if (!ini.load(path)) ini.parse(native_line_ends(kNewFile));
    ini.set_int("", "sound_volume", o.sound);
    ini.set_int("", "voice_volume", o.voice);
    ini.set_int("", "music_volume", o.music);
    ini.set_int("", "scroll_speed", o.scroll);
    ini.set_int("", "battle_opponent1", o.battle_opponent[0]);
    ini.set_int("", "battle_opponent2", o.battle_opponent[1]);
    ini.set_int("", "battle_opponent3", o.battle_opponent[2]);
    ini.set_int("", "battle_max_gruntz", o.battle_max_gruntz);
    ini.set_bool("", "skip_intro", o.skip_intro);
    ini.set_int("", "menu_key", o.menu_key);
    ini.set_bool("", "easy_mode", o.easy_mode);
    ini.set_bool("", "cheats", o.cheats);
    ini.set("", "lobby_server", o.lobby_server);
    ini.set("", "player_name", o.player_name);
    ini.set_bool("", "match_report", o.match_report);
    ini.set_bool("", "load_mods", o.load_mods);
    ini.set("", re::perf::kLevelKey, re::perf::kLevelNames[int(o.performance_display)]);
    ini.set("", re::perf::kCornerKey, re::perf::kCornerNames[int(o.performance_corner)]);
    return ini.save(path);
}

}  // namespace gruntz
