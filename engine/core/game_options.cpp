#include "core/game_options.h"

#include <algorithm>
#include <cstdlib>

#include "core/ini_rules.h"
#include "re/key_names.h"
#include "re/settings_keys.h"
#include "re/strings.h"
#include "re/vk.h"

namespace gruntz {

namespace {

// A new file: the comments stand above their keys, write_game_options fills in the values.
constexpr const char* kNewFile =
    "# re-gruntz, settings of the game and the launcher\n"
    "# Volumes 0 to 100, scroll speed 1 to 5\n"
    "sfx_volume = \nvoice_volume = \nmusic_volume = \nscroll_speed = \n"
    "# Battlez setup: opponents 1 to 3 (0 none, 1 easy, 2 normal, 3 difficult), Gruntz per team 1 to 15\n"
    "battle_opponent1 = \nbattle_opponent2 = \nbattle_opponent3 = \nbattle_max_gruntz = \n"
    "# Skip the logo and the intro (1) or show them as the original does (0)\n"
    "skip_intro = \n"
    "# Key of the in-game menu, F1 to F12\n"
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
    if (const auto text = ini.get("", key)) value = re::settings::parse_switch(re::trim(*text)).value_or(value);
}

// The name of a key, "F10". Any other key than F1 to F12 is no menu key.
void read_f_key(const re::IniFile& ini, const char* key, int& number) {
    const auto text = ini.get("", key);
    const int code = text ? re::key_from_name(re::trim(*text)) : 0;
    if (code >= re::kVkF1 && code < re::kVkF1 + GameOptions::kMenuKeys) number = code - re::kVkF1 + 1;
}

int within(int value, int lowest, int highest) {
    return std::clamp(value, lowest, highest);
}

// The volumes of options.ini went from 0 to 10.
void scale_old_volume(re::IniFile& ini, const char* old_key, const char* key) {
    int step = 0;
    if (!ini.get("", old_key)) return;
    read_number(ini, old_key, step);
    ini.set_int("", key, within(step, 0, GameOptions::kSteps) * GameOptions::kVolumeMax / GameOptions::kSteps);
}

void take_settings(const re::IniFile& ini, GameOptions& o) {
    read_number(ini, "sfx_volume", o.sound);
    read_number(ini, "voice_volume", o.voice);
    read_number(ini, "music_volume", o.music);
    read_number(ini, "scroll_speed", o.scroll);
    read_number(ini, "battle_opponent1", o.battle_opponent[0]);
    read_number(ini, "battle_opponent2", o.battle_opponent[1]);
    read_number(ini, "battle_opponent3", o.battle_opponent[2]);
    read_number(ini, "battle_max_gruntz", o.battle_max_gruntz);
    read_f_key(ini, "menu_key", o.menu_key);
    read_switch(ini, "skip_intro", o.skip_intro);
    read_switch(ini, "easy_mode", o.easy_mode);
    read_switch(ini, "cheats", o.cheats);
    read_switch(ini, "match_report", o.match_report);
    read_switch(ini, "load_mods", o.load_mods);
    read_text(ini, "lobby_server", o.lobby_server);
    read_text(ini, "player_name", o.player_name);
    // The performance keys are those of anvil (re/perf.h), literal here for test_launcher.
    std::string display = re::perf::kLevelNames[int(o.performance_display)];
    std::string corner = re::perf::kCornerNames[int(o.performance_corner)];
    read_text(ini, "performance_display", display);
    read_text(ini, "performance_corner", corner);
    o.performance_display = re::perf::level_from(display);
    o.performance_corner = re::perf::corner_from(corner);
    o.clamp();
}

}  // namespace

double GameOptions::scroll_speed() const {
    static const double kSpeeds[kScrollLevels] = {200, 300, 400, 550, 700};
    return kSpeeds[(scroll < 1 ? 1 : scroll > kScrollLevels ? kScrollLevels : scroll) - 1];
}

void GameOptions::clamp() {
    for (int* volume : {&sound, &voice, &music}) *volume = within(*volume, 0, kVolumeMax);
    scroll = within(scroll, 1, kScrollLevels);
    for (int& b : battle_opponent) b = within(b, 0, 3);
    battle_max_gruntz = within(battle_max_gruntz, 1, 15);
    menu_key = within(menu_key, 1, kMenuKeys);
}

int GameOptions::volume_step(int volume) {
    return (volume * kSteps + kVolumeMax / 2) / kVolumeMax;
}

int GameOptions::next_volume(int volume, int steps) {
    constexpr int kOneStep = kVolumeMax / kSteps;
    const int below = volume / kOneStep, above = (volume + kOneStep - 1) / kOneStep;
    return within((steps > 0 ? below : above) + steps, 0, kSteps) * kOneStep;
}

void read_game_options(const std::string& path, GameOptions& o) {
    re::IniFile ini(ini_rules());
    ini.load(path);
    take_settings(ini, o);
}

void read_old_options(const std::string& path, GameOptions& o) {
    re::IniFile ini(ini_rules());
    ini.load(path);
    scale_old_volume(ini, "sound_volume", "sfx_volume");
    scale_old_volume(ini, "voice_volume", "voice_volume");
    scale_old_volume(ini, "music_volume", "music_volume");
    int number = 0;
    if (ini.get("", "menu_key")) {
        read_number(ini, "menu_key", number);
        ini.set("", "menu_key", "F" + std::to_string(within(number, 1, GameOptions::kMenuKeys)));
    }
    // Those versions took any number but 0 for on.
    for (const char* key : {"skip_intro", "easy_mode", "cheats"}) {
        const auto text = ini.get("", key);
        if (!text || re::settings::parse_switch(re::trim(*text))) continue;
        read_number(ini, key, number);
        ini.set_bool("", key, number != 0);
    }
    take_settings(ini, o);
}

bool write_game_options(const std::string& path, const GameOptions& o, const std::string& seed) {
    re::IniFile ini(ini_rules());
    if (!open_for_change(ini, path, seed, kNewFile)) return false;
    ini.set_int("", "sfx_volume", o.sound);
    ini.set_int("", "voice_volume", o.voice);
    ini.set_int("", "music_volume", o.music);
    ini.set_int("", "scroll_speed", o.scroll);
    ini.set_int("", "battle_opponent1", o.battle_opponent[0]);
    ini.set_int("", "battle_opponent2", o.battle_opponent[1]);
    ini.set_int("", "battle_opponent3", o.battle_opponent[2]);
    ini.set_int("", "battle_max_gruntz", o.battle_max_gruntz);
    ini.set_bool("", "skip_intro", o.skip_intro);
    ini.set("", "menu_key", "F" + std::to_string(o.menu_key));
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
