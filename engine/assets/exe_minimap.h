#pragma once
// Kachelfarben der Übersichtskarte aus der Gruntz.exe im Spielordner (Karte 3493). Die Farben des Originals stehen
// nicht im Repo: im Repo steht nur, an welchen Dateistellen der Gruntz.exe 1.01 die Farbkonstanten liegen und in
// welche Kachelbereiche sie gehören (exe_minimap_table.inc). Gelesen werden einzelne Bytes, nichts wird ausgeführt
// oder gedeutet. Entscheidung und Herkunft der Tabelle: docs/entscheidungen.md, docs/module-flow.md.
#include <cstdint>
#include <vector>

namespace gruntz {

// Farben (0x00RRGGBB) je Kachelnummer für Gebiet 1 bis 8; Kacheln ohne Eintrag sind schwarz. Leer, wenn das Gebiet
// nicht dazugehört oder die Exe nicht genau an den erwarteten Stellen die Farbfunktionen von 1.01 trägt (Prüfwert
// über alle acht), z. B. bei 1.00 von der CD.
std::vector<uint32_t> exe_minimap_colors(const std::vector<uint8_t>& exe, int area);

}  // namespace gruntz
