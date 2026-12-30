#pragma once
// Spielstand (Karte 3262): Level, Levelzeit, Kamera und die Befehle des Spielers (GameCommand). Laden startet das Level
// neu und spielt die Befehle zu ihren Zeiten nach (LevelPlay::restore_from); die Logik ist deterministisch (feste
// Schritte, eigener Zufallsgenerator), das Ergebnis also derselbe Zustand. Eigene Textdatei neben der Exe, nicht das
// Format des Originals (Slot1.sav ...), das wir nicht lesen.
//   re-gruntz save 1
//   level <pfad>
//   time <ms>
//   camera <x> <y>
//   easy 1                                nur im Easy Mode
//   mods <number>                         only with levels changed by mods, diff_fingerprint (mods/level_diff.h)
//   mod_names <name version>, ...         only with active mods (docs/modding.md)
//   battle <active x4> <difficulty x4> <max_gruntz x4>   only for a Battlez match, one value per team
//   <ms> <art> <a> <b> <c> <d> <add>     je Befehl, art ist der Buchstabe aus GameCommand::Kind
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "game/game.h"

namespace gruntz {

struct SaveGame {
    std::string level_path;
    uint32_t time_ms = 0;
    int cam_x = 0, cam_y = 0;
    bool easy = false;                        // Level lief im Easy Mode: so muss es auch nachgespielt werden
    uint32_t mods = 0;                        // the commands only fit a level with the same changes
    std::string mod_names;                    // all active mods, empty without
    std::optional<Game::BattleSetup> battle;  // without it the options decide, as in older saves
    std::vector<GameCommand> commands;
};

bool write_save_game(const std::string& path, const SaveGame& s);
// false, wenn die Datei fehlt oder nicht passt (s bleibt dann unbrauchbar).
bool read_save_game(const std::string& path, SaveGame& s);

}  // namespace gruntz
