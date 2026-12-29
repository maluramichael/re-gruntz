#pragma once
// Texte aus der Stringtabelle (RT_STRING) einer Windows-Exe, hier Gruntz.exe im Spielordner: die Hilfebücher im
// Level (Logik InGameText) tragen in smarts die Nummer eines solchen Eintrags (32771 aufwärts, Zuordnung nach
// Dizgruntled data/HelpText.ts, die Nummern sind die Stringtabelle der Exe). Gelesen wird nur die Datei, nichts
// geladen oder ausgeführt. Aufbau nach der PE/COFF-Beschreibung von Microsoft (Abschnitt .rsrc): Ressourcenbaum
// Typ 6 -> Block (Nummer >> 4) + 1 -> erste Sprache; ein Block hält 16 Texte, je u16 Länge und so viele UTF-16-Zeichen.
#include <cstdint>
#include <string>
#include <vector>

namespace gruntz {

class GameData;

// Text mit der Nummer id als Latin-1 (Zeichen über 255 werden '?'), "" wenn die Exe ihn nicht hat oder kein PE ist.
std::string exe_string(const std::vector<uint8_t>& exe, uint32_t id);

// The text with the number id as the game shows it: from an active mod (docs/modding.md), else from the exe.
std::string game_text(const GameData& data, const std::vector<uint8_t>& exe, uint32_t id);

// Dateiversion aus der Versionsressource (RT_VERSION, VS_FIXEDFILEINFO), z. B. {1, 0, 1, 77} bei Gruntz 1.01.
// false, wenn die Exe keine hat. Das Original baut daraus "Gruntz v1.01" (Format "Gruntz v%d.%d%d").
bool exe_file_version(const std::vector<uint8_t>& exe, uint16_t (&v)[4]);

// Gruntz.exe aus dem Spielordner (neben GRUNTZ.REZ); leer, wenn sie fehlt (Log).
std::vector<uint8_t> read_game_exe(const std::string& game_dir);

}  // namespace gruntz
