#pragma once
// Teamfarben der Übersichtskarte (Karte 3465): Gruntz stehen als Kachel in der Teamfarbe, gedeckt, die hellere Fassung
// für gewählte Gruntz (dass das Original damit die Auswahl zeigt, ist vermutet). Die Kachelfarben liest die Engine
// aus der Gruntz.exe des Spielers (assets/exe_minimap.h, Karte 3493), sonst nimmt sie die Kachelbilder
// (LevelView::tile_color); die Farbtabellen des Originals stehen nicht im Repo.
#include <cstdint>
#include <string>

namespace gruntz {

// 0x00RRGGBB
uint32_t minimap_grunt_color(const std::string& team_color, bool bright);

}  // namespace gruntz
