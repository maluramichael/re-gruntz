#pragma once
// Was ein Level an Münzen und WARP-Buchstaben enthält, für den Bootybildschirm ("Coinz 3 of 5").
#include "assets/world.h"

namespace gruntz {

struct LevelTotals {
    int coins = 0;    // sichtbar (InGameIcon) und verdeckt (CoveredPowerup)
    int letters = 0;  // Buchstaben SECRETW, SECRETA, SECRETR, SECRETP (die Questz-Level haben je einen)
};

// Zählt über die Objekte der Hauptebene, Gegenstände wie die Spiellogik (game/items.h: InGameIcon aus dem
// Bildverweis, CoveredPowerup aus powerup; Dizgruntled logic/buildLogic.ts).
LevelTotals count_level_totals(const WwdLevel& level);

}  // namespace gruntz
