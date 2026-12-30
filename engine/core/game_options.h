#pragma once
// Spieleinstellungen der Optionsseite im Menü (Karte 3264): Lautstärke der Geräusche und der Musik,
// Scrollgeschwindigkeit. Das Original hatte dafür einen Windows-Dialog in der Exe (Einträge "Sound Effectz", "Music",
// "Scroll Speed", gelesen in den Ressourcen von Gruntz.exe 1.01) und speicherte "Sound Volume", "Music Volume", "Scroll
// Speed". Hier eine eigene Datei options.ini neben der Exe, Zeilen "schlüssel = wert" wie gruntz.ini. Eigene Datei,
// weil write_display_ini gruntz.ini ganz neu schreibt (Alt+Enter, Launcher). Im Hintergrundmodus liest und schreibt sie
// niemand.
#include <string>

#include "core/lobby_setting.h"
#include "re/perf.h"

namespace gruntz {

struct GameOptions {
    static constexpr int kSteps = 10;        // Lautstärke in Schritten von 10 %
    static constexpr int kScrollLevels = 5;  // Scrollgeschwindigkeit 1 bis 5
    int sound = 10;                          // 0 bis kSteps
    int voice = 10;                          // Stimmen der Gruntz (Spielhilfe "Optionz", Voicez)
    int music = 10;
    int scroll = 3;  // 1 bis kScrollLevels; 3 = 400 Pixel je Sekunde wie bisher
    // Battlez Setup (Karte 3406, Dialog "Battlez Setup" des Originals): Gegner auf den Plätzen 1 bis 3, 0 None, 1 easy,
    // 2 normal, 3 difficult (Vorgabe normal), und MaxGruntz je Team (Vorgabe DefaultMaxGruntz 8, höchstens 15).
    int battle_opponent[3] = {2, 2, 2};
    int battle_max_gruntz = 8;
    // Logo und Intro beim Start überspringen (Karte 3424, 06.12.2026): Vorgabe an. Aus = wie im Original: beide
    // Filme laufen, Esc oder Klick überspringt den laufenden Film. Startschalter -skipintro (an) und -intro (aus) gehen
    // vor.
    bool skip_intro = true;
    // Taste des internen Menüs: die Nummer der F-Taste (Karte 3797, Handbuch 37), Vorgabe F10, 1 bis 12.
    int menu_key = 10;

    // Easy Mode des Originals (Registry "Easy Mode", ab Werk aus): nur Questz, gilt ab dem nächsten Levelstart.
    bool easy_mode = false;

    // Teleporter for testers (GRU-6371): the in-game menu gets the tab Teleporter. Set in the launcher.
    bool cheats = false;

    // Server with the list of open network games (core/lobby_setting.h). Set in the launcher.
    std::string lobby_server = kDefaultLobby;

    // Name in network games, as typed on the JOIN page or in the launcher; empty: none yet. Cleaned where it is used.
    std::string player_name;

    // The host sends an anonymous report after a network game (flow/match_reporter.h). Set in the launcher.
    bool match_report = false;

    // Play with the mods of mods/load_order.txt (docs/modding.md). Off: the game as it is on the CD. Set in the
    // launcher.
    bool load_mods = true;

    // Performance display of all games (anvil re/perf.h): frames per second and latency over the window picture.
    re::perf::Level performance_display = re::perf::kDefaultLevel;
    re::perf::Corner performance_corner = re::perf::kDefaultCorner;

    float sound_volume() const { return float(sound) / float(kSteps); }
    float voice_volume() const { return float(voice) / float(kSteps); }
    float music_volume() const { return float(music) / float(kSteps); }
    // Pixel je Sekunde: 200, 300, 400, 550, 700 (eigene Festlegung, das Original nicht gemessen).
    double scroll_speed() const;
    // Werte in ihren Bereich holen.
    void clamp();
    bool operator==(const GameOptions& o) const {
        return sound == o.sound && voice == o.voice && music == o.music && scroll == o.scroll &&
               battle_opponent[0] == o.battle_opponent[0] && battle_opponent[1] == o.battle_opponent[1] &&
               battle_opponent[2] == o.battle_opponent[2] && battle_max_gruntz == o.battle_max_gruntz &&
               skip_intro == o.skip_intro && menu_key == o.menu_key && easy_mode == o.easy_mode && cheats == o.cheats &&
               lobby_server == o.lobby_server && match_report == o.match_report && load_mods == o.load_mods &&
               performance_display == o.performance_display && performance_corner == o.performance_corner &&
               player_name == o.player_name;
    }
};

// Spielen beim Start Logo und Intro? cmd: -1 = kein Startschalter, 1 = -skipintro, 0 = -intro (Original-Modus).
inline bool play_startup_movies(const GameOptions& o, int cmd) {
    return cmd >= 0 ? cmd == 0 : !o.skip_intro;
}

// Liest, was in der Datei steht, über die Vorgaben in o (fehlende Datei: unverändert).
void read_game_options(const std::string& path, GameOptions& o);
bool write_game_options(const std::string& path, const GameOptions& o);

}  // namespace gruntz
