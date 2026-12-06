#pragma once
// Teamfarben: Grunt-Bilder tragen die Grundfarbe GREENTOOL (Werkzeug-Grunts) oder GREENTOY (Spielzeug-Grunts);
// eine Teamfarbe tauscht die Teamfarbtöne gegen die gleichen Indizes aus <FARBE>TOOL.PAL bzw. <FARBE>TOY.PAL.
//
// Herkunft: Dizgruntled client/src/rez/Resources.ts (getColorMapRez) und getImageRez.ts: Farbe für Farbe, Schlüssel ist
// der RGB-Wert aus GREENTOOL, Ziel derselbe Index in <FARBE>TOOL. Die Spielzeug-Paletten nutzt Dizgruntled nicht; hier
// zusätzlich, weil die 613 Spielzeugbilder genau GREENTOY tragen (s. u.).
//
// Belegt am Archiv (GRUNTZ.REZ):
//   - GRUNTZ/PALETTEZ hat 17 Farben je als TOOL und TOY (BLACK, BLUE, CYAN, DKBLUE, DKGREEN, DKRED, DKYELLOW, GREEN,
//   GREY,
//     HOTPINK, ORANGE, PINK, PURPLE, RED, TURQ, WHITE, YELLOW) plus TOOL.PAL/TOY.PAL (TOOL.PAL gleich GREENTOOL.PAL).
//   - GREENTOOL und ORANGETOOL/REDTOOL/BLUETOOL unterscheiden sich an genau 46 Indizes (80, 81, 87, ... 224), GREENTOOL
//   hat
//     keine doppelten Farben; GREENTOY gegen ORANGETOY ebenfalls 46 Indizes (75, 76, 83, ...).
//   - 12.120 PIDs tragen genau GREENTOOL als eingebettete Palette, 613 genau GREENTOY, alle mit Flag 512 und 256;
//     weitere 139 mit Flag 512 eine abgewandelte Palette (z. B. BRICKGRUNT/<RICHTUNG>/ITEM,
//     GAUNTLETZGRUNT/<RICHTUNG>/HIT).
// Vermutet: Flag 512 im PID-Kopf heißt "Teamfarbe anwenden".
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>

#include "assets/image.h"

namespace gruntz {

class GameData;

class TeamColorMap {
public:
    // Lädt GRUNTZ/PALETTEZ/GREENTOOL, GREENTOY, <color>TOOL, <color>TOY. Wirft, wenn GREENTOOL oder <color>TOOL fehlt.
    TeamColorMap(const GameData& data, const std::string& color);

    const std::string& color() const { return color_; }

    // Tauscht die Teamfarbtöne einer Bildpalette. Palette gleich GREENTOY: Index für Index gegen <color>TOY.
    // Sonst jede Farbe, die in GREENTOOL vorkommt, gegen denselben Index in <color>TOOL (wie Dizgruntled).
    // Rückgabe: Zahl getauschter Paletteneinträge.
    int apply(Palette& palette) const;

private:
    std::string color_;
    Palette green_tool_, color_tool_, green_toy_, color_toy_;
    bool has_toy_ = false;
    std::unordered_map<uint32_t, uint32_t> tool_map_;  // RGB GREENTOOL -> RGB <color>TOOL, nur abweichende Einträge
};

}  // namespace gruntz
