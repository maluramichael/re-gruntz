#pragma once
// Was ein Level an Fundstücken enthält, für den Bootybildschirm ("Coinz 3 of 5").
#include "assets/world.h"

namespace gruntz {

struct LevelTotals {
    int coins = 0;    // sichtbar (InGameIcon) und verdeckt (CoveredPowerup, GiantRock)
    int letters = 0;  // Buchstaben SECRETW, SECRETA, SECRETR, SECRETP (die Questz-Level haben je einen)
    // Without the warpstone. A megaphone counts as what it calls out.
    int tools = 0, toys = 0, powerups = 0;
};

// Zählt über die Objekte der Hauptebene, Gegenstände wie die Spiellogik (game/items.h: InGameIcon aus dem
// Bildverweis, CoveredPowerup und GiantRock aus powerup; Dizgruntled logic/buildLogic.ts). Kinds and logics as in
// Gruntz.exe 1.01, 0x004d6600.
LevelTotals count_level_totals(const WwdLevel& level);

}  // namespace gruntz
