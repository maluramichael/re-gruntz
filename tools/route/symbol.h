#pragma once
// Ein Zeichen je Kachel nach ihrem jetzigen Zustand, für die Karten von route_dump und route_search -play.
#include <string>

#include "game/game.h"

namespace gruntz::route {

inline char symbol(const Game& g, TilePos p) {
    const uint64_t t = g.traits(p);
    const std::string& type = g.rules().type_name(g.tile(p));
    Facing f;
    if (t & kTraitSwitch) {
        if (t & kTraitCheckpointSwitch) return 'C';
        if (t & kTraitSecretSwitch) return '$';
        if (t & kTraitOrangeSwitch) return 'N';
        if (t & kTraitTimeSwitch) return 'T';
        if (t & kTraitRedSwitch) return 'Q';
        if (t & kTraitPurpleSwitch) return 'U';
        if (t & kTraitManySwitch) return 'M';
        if (t & kTraitOneSwitch) return '1';
        if (t & kTraitHoldSwitch) return 'H';
        return 'S';
    }
    if (t & kTraitGiantRock) return 'G';
    if (t & kTraitBreak) return (t & kTraitBrickz) ? 'K' : 'R';
    if (t & kTraitHole) return 'O';
    if (t & kTraitMound) return 'm';
    if (t & kTraitWater) return '~';
    if (t & kTraitDeath) return 'D';
    if (TileRules::arrow_direction(g.tile(p), f)) {
        const char* a = "^/>\\v/<\\";
        return a[int(f)];
    }
    if (TileRules::is_intersection(g.tile(p))) return '+';
    if (t & (kTraitPyramid | kTraitManyPyramid | kTraitRedPyramid | kTraitTimePyramid | kTraitOrangePyramid))
        return (t & (kTraitSolid | kTraitNogo)) ? 'A' : '_';
    if (t & kTraitPain) return '*';
    if (t & kTraitCrumble) return '%';
    if (type.find("BRIDGE") != std::string::npos) return '=';
    if (type.find("HAZARD") != std::string::npos) return '!';  // Takt-Fallen (StaticHazard): töten, solange sie auslösen
    if (t & kTraitSolid) return '#';
    if (t & kTraitNogo) return 'x';
    if (t & kTraitDig) return 'd';
    if (t & kTraitBrickz) return 'b';
    return '.';
}

}  // namespace gruntz::route
