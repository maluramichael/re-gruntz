#include "game/tile_rules.h"

#include <cctype>
#include <cstring>
#include <map>
#include <stdexcept>

#include "assets/world.h"

namespace gruntz {
namespace {

// Kachelnummer -> Typ. Nachbau von Dizgruntled client/src/data/TileTypes.ts (MIT): Eintrag n gilt für
// Kachel n (Registry.ts: tileTypes.set(i + 1, value)). Einträge mit zwei Namen hängen vom Gebiet ab:
// Le4 = erster Name in Gebiet 1 bis 4, sonst der zweite; Eq2 = erster Name nur in Gebiet 2.
struct TypeEntry {
    const char* name;
    const char* other;
    int cond;  // 0 immer name, 1 Gebiet <= 4, 2 Gebiet == 2
};
constexpr TypeEntry E(const char* n) {
    return {n, n, 0};
}
constexpr TypeEntry Le4(const char* a, const char* b) {
    return {a, b, 1};
}
constexpr TypeEntry Eq2(const char* a, const char* b) {
    return {a, b, 2};
}

const TypeEntry kTileTypes[] = {
    /*   1 */ E("DEF"),
    E("DEF"),
    E("DEF"),
    E("DEF"),
    E("DEF"),
    E("DEF"),
    E("DEF"),
    E("DEF"),
    E("ALT"),
    /*  10 */ E("ALT"),
    E("ALT"),
    E("ALT"),
    E("ALT"),
    E("ALT"),
    E("ALT"),
    E("ALT"),
    E("ALT_BR_X"),
    E("ALT_B"),
    /*  19 */ E("ALT_B"),
    E("ALT_BL_X"),
    E("ALT_BR_X"),
    E("ALT_TL"),
    E("ALT_TR"),
    E("ALT_BL_X"),
    E("ALT_R"),
    /*  26 */ E("ALT_L"),
    E("ALT_R"),
    E("ALT_L"),
    E("ALT_TR_X"),
    E("ALT_BL"),
    E("ALT_BR"),
    E("ALT_TL_X"),
    /*  33 */ E("ALT_TR_X"),
    E("ALT_T"),
    E("ALT_B"),
    E("ALT_TL_X"),
    E("INVALID"),
    E("INVALID"),
    E("HILL_BR"),
    /*  40 */ E("HILL_BR_DIAG"),
    E("HILL_B"),
    E("HILL_B"),
    E("HILL_BL_DIAG"),
    E("HILL_BL"),
    E("HILL_BR_DIAG"),
    /*  46 */ E("HILL_TL_DIAG_X"),
    E("HILL_TL_X"),
    E("HILL_TR_X"),
    E("HILL_TR_DIAG_X"),
    E("HILL_BL_DIAG"),
    /*  51 */ E("HILL_R"),
    E("HILL_R_Y"),
    E("HILL_TL_DIAG_Y"),
    E("HILL_TR_DIAG_Y"),
    E("HILL_L_Y"),
    /*  56 */ E("HILL_L"),
    E("HILL_R"),
    E("HILL_R"),
    E("HILL_BL_DIAG_X"),
    E("HILL_BR_DIAG_X"),
    E("HILL_L"),
    /*  62 */ E("HILL_L_Z"),
    E("HILL_TR_DIAG"),
    E("HILL_BL_DIAG_X"),
    E("HILL_BL_X"),
    E("HILL_BR_X"),
    /*  67 */ E("HILL_BR_DIAG_X"),
    E("HILL_TL_DIAG"),
    E("HILL_TL"),
    E("HILL_B_L"),
    E("HILL_B"),
    E("HILL_B"),
    /*  73 */ E("HILL_B_R"),
    E("HILL_TR"),
    E("HILL_B"),
    E("HILL_B"),
    E("ROCK"),
    E("ROCK"),
    E("ROCK"),
    /*  80 */ E("ROCK"),
    E("ROCK_ALT"),
    E("ROCK_ALT"),
    E("ROCK_ALT"),
    E("ROCK_ALT"),
    E("INVALID"),
    /*  86 */ E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    /*  92 */ E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    /*  98 */ E("INVALID"),
    E("DEATH_TL"),
    E("DEATH_TL_DIAG"),
    E("DEATH_T"),
    E("DEATH_T"),
    E("DEATH_TR_DIAG"),
    /* 104 */ Le4("DEATH_TL", "DEATH_TR"),
    Le4("DEATH_T", "DEATH_TR"),
    Le4("DEATH_T", "DEATH_TL_DIAG"),
    /* 107 */ Le4("DEATH_TR", "DEATH_TL_X"),
    Le4("DEATH_TL", "DEATH_TR_X"),
    /* 109 */ Le4("DEATH_TL_DIAG", "DEATH_TR_DIAG_X"),
    E("DEATH_TR_DIAG"),
    E("DEATH_L"),
    /* 112 */ Le4("DEATH_TR_DIAG", "DEATH_L_Y"),
    Le4("DEATH_TR", "DEATH_TL_DIAG_X"),
    Le4("INVALID", "DEATH"),
    /* 115 */ Le4("DEATH_R", "SPECIAL"),
    E("DEATH_TR_DIAG_X"),
    Le4("DEATH", "DEATH_R_Y"),
    /* 118 */ Le4("DEATH", "DEATH_R"),
    E("DEATH_L"),
    Le4("DEATH_R", "DEATH_L"),
    E("DEATH_BL_DIAG_X"),
    /* 122 */ Le4("INVALID", "DEATH"),
    Le4("DEATH_L", "DEATH_BR_X"),
    E("DEATH_BR_DIAG_X"),
    /* 125 */ Le4("DEATH", "DEATH_R"),
    Le4("DEATH", "DEATH_R"),
    E("DEATH_BL_DIAG"),
    /* 128 */ Le4("DEATH_R", "DEATH_BL_DIAG_X"),
    E("DEATH_BL_X"),
    Le4("DEATH_BL", "DEATH_BR_X"),
    /* 131 */ Le4("DEATH_BL_X", "DEATH_BR_DIAG_X"),
    E("DEATH_BR_DIAG"),
    E("DEATH_BL"),
    /* 134 */ Le4("DEATH_BR_X", "DEATH_BL_X"),
    Le4("DEATH_BR", "DEATH_B"),
    Le4("DEATH_BL", "DEATH_B"),
    /* 137 */ Le4("DEATH_B", "DEATH_BR_DIAG"),
    Le4("DEATH_B", "DEATH_BR"),
    Le4("DEATH_BR", "DEATH_B"),
    /* 140 */ E("DEATH_B"),
    E("INVALID"),
    E("WATER_TL"),
    E("WATER_TR"),
    E("WATER_TL_DIAG"),
    E("WATER_T"),
    /* 146 */ E("WATER_T"),
    E("WATER_TR_DIAG"),
    E("WATER_TL_DIAG"),
    E("WATER_TL_DIAG"),
    E("WATER_TL_DIAG_X"),
    /* 151 */ E("WATER_TR_X"),
    E("WATER_TL_X"),
    E("WATER_TR_DIAG"),
    E("WATER_L"),
    E("WATER_L_Y"),
    /* 156 */ E("WATER_TL_DIAG_X"),
    E("WATER"),
    E("WATER"),
    E("WATER_TR_DIAG_X"),
    E("WATER_R_Y"),
    /* 161 */ E("WATER_R"),
    E("WATER_L"),
    E("WATER_L"),
    E("WATER_BL_DIAG_X"),
    E("WATER"),
    E("WATER"),
    /* 167 */ E("WATER_BR_DIAG_X"),
    E("WATER_R"),
    E("WATER_R"),
    E("WATER_BL_DIAG"),
    E("WATER_BL_DIAG_X"),
    /* 172 */ E("WATER_BL_X"),
    E("WATER_BR_X"),
    E("WATER_BR_DIAG_X"),
    E("WATER_BR_DIAG"),
    E("WATER_BL_DIAG"),
    /* 177 */ E("WATER_B"),
    E("WATER_B"),
    E("WATER_BR_DIAG"),
    E("WATER_BL"),
    E("WATER_BR"),
    E("INVALID"),
    /* 183 */ E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    /* 189 */ E("INVALID"),
    E("INVALID"),
    E("SPIKEZ"),
    E("SPIKEZ_ALT"),
    E("HAZARD"),
    E("HAZARD_ALT"),
    /* 195 */ E("FHOLE"),
    E("HOLE"),
    E("FHOLE_ALT"),
    E("HOLE_ALT"),
    E("BLIP"),
    E("BLIP_ALT"),
    E("2ARROW_T"),
    /* 202 */ E("2ARROW_B"),
    E("2ARROW_L"),
    E("2ARROW_R"),
    E("ARROW_T"),
    E("ARROW_R"),
    E("ARROW_B"),
    /* 208 */ E("ARROW_L"),
    E("ARROW_R"),
    E("ARROW"),
    E("INVALID"),
    E("INVALID"),
    E("PYRAMID_CHECK"),
    /* 214 */ E("PYRAMID_CHECK_LO"),
    E("SWITCH_CHECK"),
    E("SWITCH_CHECK_LO"),
    E("SWITCH_ONE"),
    /* 218 */ E("SWITCH_ONE_LO"),
    E("INVALID"),
    E("INVALID"),
    E("SWITCH_YSTEP"),
    E("SWITCH_YSTEP_LO"),
    /* 223 */ E("SWITCH_YHOLD"),
    E("SWITCH_YHOLD_LO"),
    E("SWITCH_BSTEP"),
    E("SWITCH_BSTEP_LO"),
    /* 227 */ E("SWITCH_BHOLD"),
    E("SWITCH_BHOLD_LO"),
    E("SWITCH_GSTEP"),
    E("SWITCH_GSTEP_LO"),
    /* 231 */ E("SWITCH_GHOLD"),
    E("SWITCH_GHOLD_LO"),
    E("SWITCH_RSTEP"),
    E("SWITCH_RSTEP_LO"),
    /* 235 */ E("SWITCH_RHOLD"),
    E("SWITCH_RHOLD_LO"),
    E("SWITCH_MANY"),
    E("SWITCH_MANY_LO"),
    /* 239 */ E("SWITCH_ORANGE"),
    E("SWITCH_ORANGE_LO"),
    E("SWITCH_SECRET"),
    E("SWITCH_SECRET_LO"),
    /* 243 */ E("SWITCH_TIME"),
    E("SWITCH_TIME_LO"),
    E("PYRAMID_TIME"),
    E("PYRAMID_TIME_LO"),
    /* 247 */ E("PYRAMID_ORANGE"),
    E("PYRAMID_ORANGE_LO"),
    E("PYRAMID_ONE"),
    E("PYRAMID_ONE_LO"),
    /* 251 */ E("PYRAMID_GREEN"),
    E("PYRAMID_GREEN_LO"),
    E("PYRAMID_RED"),
    E("PYRAMID_RED_LO"),
    /* 255 */ E("PYRAMID_MANY"),
    E("PYRAMID_MANY_LO"),
    E("BRIDGE"),
    E("BRIDGE_LO"),
    E("DBRIDGE"),
    /* 260 */ E("DBRIDGE_LO"),
    E("CRUMBLE"),
    E("DCRUMBLE"),
    E("BRIDGE_HIP"),
    E("BRIDGE_LOP"),
    /* 265 */ E("DBRIDGE_HIP"),
    E("DBRIDGE_LOP"),
    Eq2("HOLE", "ALT"),
    E("ALT"),
    E("ALT"),
    E("TSTAIRS_L"),
    /* 271 */ E("TSTAIRS"),
    E("TSTAIRS_R"),
    E("BSTAIRS_L"),
    E("BSTAIRS"),
    E("BSTAIRS_R"),
    E("LSTAIRS_T"),
    /* 277 */ E("RSTAIRS_T"),
    E("LSTAIRS"),
    E("RSTAIRS"),
    E("LSTAIRS_B"),
    E("RSTAIRS_B"),
    E("STEP_T"),
    /* 283 */ E("STEP_L"),
    E("STEP_R"),
    E("STEP_B"),
    E("GROCK_TL"),
    E("GROCK_T"),
    E("GROCK_TR"),
    E("GROCK_L"),
    /* 290 */ E("GROCK"),
    E("GROCK_R"),
    E("GROCK_BL"),
    E("GROCK_B"),
    E("GROCK_BR"),
    E("INVALID"),
    /* 296 */ E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    E("INVALID"),
    E("METAL_TILE"),
    /* 302 */ E("METAL"),
    E("BRICKZ_N"),
    E("BRICKZ_NN"),
    E("BRICKZ_NNN"),
    E("BRICKZ_R"),
    E("BRICKZ_RN"),
    /* 308 */ E("BRICKZ_NR"),
    E("BRICKZ_RNN"),
    E("BRICKZ_NRN"),
    E("BRICKZ_NNR"),
    E("BRICKZ_B"),
    /* 313 */ E("BRICKZ_BN"),
    E("BRICKZ_NB"),
    E("BRICKZ_BNN"),
    E("BRICKZ_NBN"),
    E("BRICKZ_NNB"),
    /* 318 */ E("BRICKZ_Y"),
    E("BRICKZ_YN"),
    E("BRICKZ_NY"),
    E("BRICKZ_YNN"),
    E("BRICKZ_NYN"),
    /* 323 */ E("BRICKZ_NNY"),
    E("BRICKZ_K"),
    E("BRICKZ_KN"),
    E("BRICKZ_NK"),
    E("BRICKZ_KNN"),
    /* 328 */ E("BRICKZ_NKN"),
    E("BRICKZ_NNK"),
};

// Typ -> Merkmale. Nachbau von Dizgruntled client/src/data/TileTraits.ts (MIT). Typen ohne Eintrag
// (DEF, ALT, Ränder ohne Hügel, Treppenmitten, STEP_*) haben keine Merkmale und sind begehbar.
struct TraitEntry {
    const char* type;
    uint64_t traits;
};
const TraitEntry kTileTraits[] = {
    {"HILL_T", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_R", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_R_Y", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_B", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_B_R", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_B_L", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_L", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_L_Y", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_TR", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_BR", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_BL", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_TL", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_TR_X", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_BR_X", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_BL_X", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_TL_X", kTraitNogo | kTraitSolid | kTraitHill},
    {"HILL_BL_DIAG", kTraitNogo | kTraitHill},
    {"HILL_BR_DIAG", kTraitNogo | kTraitHill},
    {"HILL_BR_DIAG_X", kTraitNogo | kTraitHill},
    {"HILL_BL_DIAG_X", kTraitNogo | kTraitHill},
    {"HILL_TL_DIAG_Y", kTraitNogo | kTraitHill},
    {"HILL_TR_DIAG_Y", kTraitNogo | kTraitHill},
    {"HILL_TL_DIAG", kTraitNogo | kTraitHill},
    {"HILL_TR_DIAG", kTraitNogo | kTraitHill},
    {"HILL_TL_DIAG_X", kTraitNogo | kTraitHill},
    {"HILL_TR_DIAG_X", kTraitNogo | kTraitHill},
    {"BLIP", kTraitNogo},
    {"BLIP_ALT", kTraitNogo},
    {"ROCK", kTraitSolid | kTraitBreak},
    {"ROCK_ALT", kTraitSolid | kTraitBreak},
    {"GROCK", kTraitSolid | kTraitBreak | kTraitGiantRock},
    {"GROCK_T", kTraitSolid | kTraitBreak | kTraitGiantRock},
    {"GROCK_R", kTraitSolid | kTraitBreak | kTraitGiantRock},
    {"GROCK_B", kTraitSolid | kTraitBreak | kTraitGiantRock},
    {"GROCK_L", kTraitSolid | kTraitBreak | kTraitGiantRock},
    {"GROCK_TR", kTraitSolid | kTraitBreak | kTraitGiantRock},
    {"GROCK_BR", kTraitSolid | kTraitBreak | kTraitGiantRock},
    {"GROCK_BL", kTraitSolid | kTraitBreak | kTraitGiantRock},
    {"GROCK_TL", kTraitSolid | kTraitBreak | kTraitGiantRock},
    {"DEATH", kTraitDeath | kTraitFly},
    {"DEATH_T", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_R", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_R_Y", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_B", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_L", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_L_Y", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_TR", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_BR", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_BL", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_TL", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_TR_X", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_BR_X", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_BL_X", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_TL_X", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_TR_DIAG", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_TL_DIAG", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_BL_DIAG", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_BR_DIAG", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_TL_DIAG_X", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_TR_DIAG_X", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_BL_DIAG_X", kTraitHill | kTraitDeath | kTraitFly},
    {"DEATH_BR_DIAG_X", kTraitHill | kTraitDeath | kTraitFly},
    {"WATER", kTraitWater | kTraitFly},
    {"WATER_T", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_R", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_R_Y", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_B", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_L", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_L_Y", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_TR", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_BR", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_BL", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_TL", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_TR_X", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_BR_X", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_BL_X", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_TL_X", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_TR_DIAG", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_TL_DIAG", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_BL_DIAG", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_BR_DIAG", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_TL_DIAG_X", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_TR_DIAG_X", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_BL_DIAG_X", kTraitNogo | kTraitHill | kTraitFly},
    {"WATER_BR_DIAG_X", kTraitNogo | kTraitHill | kTraitFly},
    {"HOLE", kTraitHole | kTraitDig | kTraitFly},
    {"FHOLE", kTraitMound | kTraitDig},
    {"HOLE_ALT", kTraitHole | kTraitDig | kTraitFly},
    {"FHOLE_ALT", kTraitMound | kTraitDig},
    {"HOLE_WEB", kTraitTrap},
    {"SPIKEZ", kTraitPain | kTraitFly},
    {"SPIKEZ_ALT", kTraitPain | kTraitFly},
    {"TSTAIRS_R", kTraitNogo},
    {"TSTAIRS_L", kTraitNogo},
    {"RSTAIRS_T", kTraitNogo},
    {"RSTAIRS_B", kTraitNogo},
    {"BSTAIRS_L", kTraitNogo},
    {"BSTAIRS_R", kTraitNogo},
    {"LSTAIRS_T", kTraitNogo},
    {"LSTAIRS_B", kTraitNogo},
    {"BRIDGE", kTraitTrigger},
    {"BRIDGE_LO", kTraitWater | kTraitTrigger | kTraitFly},
    {"BRIDGE_HIP", kTraitTrigger | kTraitAuto},
    {"BRIDGE_LOP", kTraitWater | kTraitTrigger | kTraitAuto | kTraitFly},
    {"DBRIDGE", kTraitTrigger},
    {"DBRIDGE_LO", kTraitDeath | kTraitTrigger | kTraitFly},
    {"DBRIDGE_HIP", kTraitTrigger | kTraitAuto},
    {"DBRIDGE_LOP", kTraitDeath | kTraitTrigger | kTraitAuto | kTraitFly},
    {"CRUMBLE", kTraitCrumble},
    {"DCRUMBLE", kTraitCrumble},
    {"ARROW", kTraitCrossArrow | kTraitArrow},
    {"ARROW_L", kTraitLeftArrow | kTraitArrow},
    {"ARROW_R", kTraitRightArrow | kTraitArrow},
    {"ARROW_B", kTraitDownArrow | kTraitArrow},
    {"ARROW_T", kTraitUpArrow | kTraitArrow},
    {"2ARROW_L", kTraitLeftArrow | kTraitArrow | kTraitTrigger},
    {"2ARROW_R", kTraitRightArrow | kTraitArrow | kTraitTrigger},
    {"2ARROW_B", kTraitDownArrow | kTraitArrow | kTraitTrigger},
    {"2ARROW_T", kTraitUpArrow | kTraitArrow | kTraitTrigger},
    {"SWITCH_YSTEP", kTraitSwitch},
    {"SWITCH_YSTEP_LO", kTraitLowSwitch},
    {"SWITCH_YHOLD", kTraitSwitch | kTraitHoldSwitch},
    {"SWITCH_YHOLD_LO", kTraitLowSwitch | kTraitHoldSwitch},
    {"SWITCH_GSTEP", kTraitSwitch},
    {"SWITCH_GSTEP_LO", kTraitLowSwitch},
    {"SWITCH_GHOLD", kTraitSwitch | kTraitHoldSwitch},
    {"SWITCH_GHOLD_LO", kTraitLowSwitch | kTraitHoldSwitch},
    {"SWITCH_ONE", kTraitSwitch | kTraitOneSwitch},
    {"SWITCH_ONE_LO", kTraitLowSwitch | kTraitOneSwitch},
    {"SWITCH_MANY", kTraitSwitch | kTraitManySwitch | kTraitPurpleSwitch},
    {"SWITCH_MANY_LO", kTraitLowSwitch | kTraitManySwitch | kTraitPurpleSwitch},
    {"SWITCH_BSTEP", kTraitSwitch},
    {"SWITCH_BSTEP_LO", kTraitLowSwitch},
    {"SWITCH_BHOLD", kTraitSwitch | kTraitHoldSwitch},
    {"SWITCH_BHOLD_LO", kTraitLowSwitch | kTraitHoldSwitch},
    {"SWITCH_RSTEP", kTraitSwitch | kTraitRedSwitch},
    {"SWITCH_RSTEP_LO", kTraitLowSwitch | kTraitRedSwitch},
    {"SWITCH_RHOLD", kTraitSwitch | kTraitHoldSwitch | kTraitRedSwitch},
    {"SWITCH_RHOLD_LO", kTraitLowSwitch | kTraitHoldSwitch | kTraitRedSwitch},
    {"SWITCH_TIME", kTraitSwitch | kTraitTimeSwitch},
    {"SWITCH_TIME_LO", kTraitLowSwitch | kTraitTimeSwitch},
    {"SWITCH_ORANGE", kTraitSwitch | kTraitOrangeSwitch},
    {"SWITCH_ORANGE_LO", kTraitLowSwitch | kTraitOrangeSwitch},
    {"SWITCH_CHECK", kTraitSwitch | kTraitManySwitch | kTraitCheckpointSwitch},
    {"SWITCH_CHECK_LO", kTraitLowSwitch | kTraitManySwitch | kTraitCheckpointSwitch},
    {"SWITCH_CHECK_B", kTraitSwitch | kTraitManySwitch | kTraitCheckpointSwitch | kTraitDiamond5},
    {"SWITCH_CHECK_B_LO", kTraitLowSwitch | kTraitManySwitch | kTraitCheckpointSwitch | kTraitDiamond5},
    {"SWITCH_CHECK_G", kTraitSwitch | kTraitCheckpointSwitch | kTraitManySwitch | kTraitDiamond1},
    {"SWITCH_CHECK_G_LO", kTraitLowSwitch | kTraitManySwitch | kTraitCheckpointSwitch | kTraitDiamond1},
    {"SWITCH_CHECK_P", kTraitSwitch | kTraitCheckpointSwitch | kTraitManySwitch | kTraitDiamond20},
    {"SWITCH_CHECK_P_LO", kTraitLowSwitch | kTraitCheckpointSwitch | kTraitManySwitch | kTraitDiamond20},
    {"SWITCH_WSTEP", kTraitSwitch},
    {"SWITCH_WSTEP_LO", kTraitLowSwitch},
    {"SWITCH_WHOLD", kTraitSwitch | kTraitHoldSwitch},
    {"SWITCH_WHOLD_LO", kTraitLowSwitch | kTraitHoldSwitch},
    {"SWITCH_SECRET", kTraitSwitch | kTraitSecretSwitch},
    {"SWITCH_SECRET_LO", kTraitLowSwitch | kTraitSecretSwitch},
    {"METAL", kTraitSolid},
    {"METAL_TILE", kTraitBrickz | kTraitLay},
    {"PYRAMID_ONE", kTraitPyramid | kTraitTrigger | kTraitSolid},
    {"PYRAMID_ONE_LO", kTraitLowPyramid | kTraitTrigger},
    {"PYRAMID_GREEN", kTraitPyramid | kTraitTrigger | kTraitSolid},
    {"PYRAMID_GREEN_LO", kTraitLowPyramid | kTraitTrigger},
    {"PYRAMID_MANY", kTraitPyramid | kTraitTrigger | kTraitManyPyramid | kTraitSolid},
    {"PYRAMID_MANY_LO", kTraitLowPyramid | kTraitManyPyramid | kTraitTrigger},
    {"PYRAMID_RED", kTraitPyramid | kTraitTrigger | kTraitRedPyramid | kTraitSolid},
    {"PYRAMID_RED_LO", kTraitLowPyramid | kTraitRedPyramid | kTraitTrigger},
    {"PYRAMID_TIME", kTraitPyramid | kTraitTrigger | kTraitSolid | kTraitTimePyramid},
    {"PYRAMID_TIME_LO", kTraitLowPyramid | kTraitTrigger | kTraitTimePyramid},
    {"PYRAMID_CHECK", kTraitPyramid | kTraitManyPyramid | kTraitTrigger | kTraitSolid},
    {"PYRAMID_CHECK_LO", kTraitLowPyramid | kTraitManyPyramid | kTraitTrigger},
    {"PYRAMID_GEM", kTraitPyramid | kTraitTrigger | kTraitSolid},
    {"PYRAMID_GEM_LO", kTraitLowPyramid | kTraitTrigger},
    {"PYRAMID_ORANGE", kTraitPyramid | kTraitOrangePyramid | kTraitTrigger | kTraitSolid},
    {"PYRAMID_ORANGE_LO", kTraitLowPyramid | kTraitOrangePyramid | kTraitTrigger},
    {"BRICKZ_N", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_NN", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_NNN", kTraitSolid | kTraitBrickz | kTraitBreak},
    {"BRICKZ_R", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_RN", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_RNN", kTraitSolid | kTraitBrickz | kTraitBreak},
    {"BRICKZ_NR", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_NRN", kTraitSolid | kTraitBrickz | kTraitBreak},
    {"BRICKZ_NNR", kTraitSolid | kTraitBrickz | kTraitBreak},
    {"BRICKZ_Y", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_YN", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_YNN", kTraitSolid | kTraitBrickz | kTraitBreak},
    {"BRICKZ_NY", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_NYN", kTraitSolid | kTraitBrickz | kTraitBreak},
    {"BRICKZ_NNY", kTraitSolid | kTraitBrickz | kTraitBreak},
    {"BRICKZ_B", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_BN", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_BNN", kTraitSolid | kTraitBrickz | kTraitBreak},
    {"BRICKZ_NB", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_NBN", kTraitSolid | kTraitBrickz | kTraitBreak},
    {"BRICKZ_NNB", kTraitSolid | kTraitBrickz | kTraitBreak},
    {"BRICKZ_K", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_KN", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_KNN", kTraitSolid | kTraitBrickz | kTraitBreak},
    {"BRICKZ_NK", kTraitSolid | kTraitBrickz | kTraitLay | kTraitBreak},
    {"BRICKZ_NKN", kTraitSolid | kTraitBrickz | kTraitBreak},
    {"BRICKZ_NNK", kTraitSolid | kTraitBrickz | kTraitBreak},
    {"NOGO", kTraitHide | kTraitNogo},
    {"SOLID", kTraitHide | kTraitSolid},
    {"SIGN", kTraitSolid},
    {"FOG_0", kTraitFog},
    {"FOG_1", kTraitFog},
    {"FOG_2", kTraitFog},
    {"FOG_3", kTraitFog},
    {"FOG_4", kTraitFog},
    {"FOG_5", kTraitFog},
    {"FOG_6", kTraitFog},
    {"FOG_7", kTraitFog},
    {"FOG_8", kTraitFog},
    {"FOG_9", kTraitFog},
    {"FOG_10", kTraitFog},
    {"FOG_11", kTraitFog},
    {"FOG_12", kTraitFog},
    {"FOG_13", kTraitFog},
    {"FOG_14", kTraitFog},
};

// Typ -> Gegentyp beim Umschalten, Animation, Bildersatz, Ton. Nachbau von Dizgruntled
// client/src/data/TileToggles.ts (MIT). "{area}" steht für das Gebiet ("AREA1").
struct ToggleEntry {
    const char* type;
    const char* next;
    const char* animation;
    const char* images;
    const char* sound;
};
const ToggleEntry kTileToggles[] = {
    {"2ARROW_L", "2ARROW_R", "", "", ""},
    {"2ARROW_R", "2ARROW_L", "", "", ""},
    {"2ARROW_B", "2ARROW_T", "", "", ""},
    {"2ARROW_T", "2ARROW_B", "", "", ""},
    {"HOLE", "FHOLE", "", "", ""},
    {"FHOLE", "HOLE", "", "", ""},
    {"HOLE_ALT", "FHOLE_ALT", "", "", ""},
    {"FHOLE_ALT", "HOLE_ALT", "", "", ""},
    {"SWITCH_YSTEP", "SWITCH_YSTEP_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_YSTEP_LO", "SWITCH_YSTEP", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"SWITCH_YHOLD", "SWITCH_YHOLD_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_YHOLD_LO", "SWITCH_YHOLD", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"SWITCH_GSTEP", "SWITCH_GSTEP_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_GSTEP_LO", "SWITCH_GSTEP", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"SWITCH_GHOLD", "SWITCH_GHOLD_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_GHOLD_LO", "SWITCH_GHOLD", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"SWITCH_BSTEP", "SWITCH_BSTEP_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_BSTEP_LO", "SWITCH_BSTEP", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"SWITCH_BHOLD", "SWITCH_BHOLD_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_BHOLD_LO", "SWITCH_BHOLD", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"SWITCH_RSTEP", "SWITCH_RSTEP_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_RSTEP_LO", "SWITCH_RSTEP", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"SWITCH_RHOLD", "SWITCH_RHOLD_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_RHOLD_LO", "SWITCH_RHOLD", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"SWITCH_MANY", "SWITCH_MANY_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_MANY_LO", "SWITCH_MANY", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"SWITCH_TIME", "SWITCH_TIME_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_TIME_LO", "SWITCH_TIME", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"SWITCH_ONE", "SWITCH_ONE_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_ORANGE", "SWITCH_ORANGE_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_ORANGE_LO", "SWITCH_ORANGE", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"SWITCH_WHOLD", "SWITCH_WHOLD_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_WHOLD_LO", "SWITCH_WHOLD", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"SWITCH_WSTEP", "SWITCH_WSTEP_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_WSTEP_LO", "SWITCH_WSTEP", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"SWITCH_CHECK", "SWITCH_CHECK_LO", "", "", ""},
    {"SWITCH_CHECK_LO", "SWITCH_CHECK", "", "", ""},
    {"SWITCH_CHECK_B", "SWITCH_CHECK_B_LO", "", "pressurePlate.ogg", ""},
    {"SWITCH_CHECK_B_LO", "SWITCH_CHECK_B", "", "", ""},
    {"SWITCH_CHECK_G", "SWITCH_CHECK_G_LO", "", "pressurePlate.ogg", ""},
    {"SWITCH_CHECK_G_LO", "SWITCH_CHECK_G", "", "", ""},
    {"SWITCH_CHECK_P", "SWITCH_CHECK_P_LO", "", "pressurePlate.ogg", ""},
    {"SWITCH_CHECK_P_LO", "SWITCH_CHECK_P", "", "", ""},
    {"SWITCH_SECRET", "SWITCH_SECRET_LO", "", "", "GAME/SOUNDZ/SWITCHDOWN"},
    {"SWITCH_SECRET_LO", "SWITCH_SECRET", "", "", "GAME/SOUNDZ/SWITCHUP"},
    {"PYRAMID_GREEN", "PYRAMID_GREEN_LO", "GAME/ANIZ/PYRAMIDDOWN", "GAME/IMAGEZ/GREENPYRAMIDZ",
     "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_GREEN_LO", "PYRAMID_GREEN", "GAME/ANIZ/PYRAMIDUP", "GAME/IMAGEZ/GREENPYRAMIDZ",
     "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_ONE", "PYRAMID_ONE_LO", "GAME/ANIZ/PYRAMIDDOWN", "GAME/IMAGEZ/BLACKPYRAMIDZ", "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_ONE_LO", "PYRAMID_ONE", "GAME/ANIZ/PYRAMIDUP", "GAME/IMAGEZ/BLACKPYRAMIDZ", "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_MANY", "PYRAMID_MANY_LO", "GAME/ANIZ/PYRAMIDDOWN", "GAME/IMAGEZ/PURPLEPYRAMIDZ",
     "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_MANY_LO", "PYRAMID_MANY", "GAME/ANIZ/PYRAMIDUP", "GAME/IMAGEZ/PURPLEPYRAMIDZ", "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_RED", "PYRAMID_RED_LO", "GAME/ANIZ/PYRAMIDDOWN", "GAME/IMAGEZ/REDPYRAMIDZ", "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_RED_LO", "PYRAMID_RED", "GAME/ANIZ/PYRAMIDUP", "GAME/IMAGEZ/REDPYRAMIDZ", "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_TIME", "PYRAMID_TIME_LO", "GAME/ANIZ/PYRAMIDDOWN", "GAME/IMAGEZ/WHITEPYRAMIDZ",
     "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_TIME_LO", "PYRAMID_TIME", "GAME/ANIZ/PYRAMIDUP", "GAME/IMAGEZ/WHITEPYRAMIDZ", "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_ORANGE", "PYRAMID_ORANGE_LO", "GAME/ANIZ/PYRAMIDDOWN", "GAME/IMAGEZ/ORANGEPYRAMIDZ",
     "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_ORANGE_LO", "PYRAMID_ORANGE", "GAME/ANIZ/PYRAMIDUP", "GAME/IMAGEZ/ORANGEPYRAMIDZ",
     "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_GEM", "PYRAMID_GEM_LO", "GAME/ANIZ/PYRAMIDDOWN", "GAME/ANIZ/PYRAMIDUP", "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_GEM_LO", "PYRAMID_GEM", "GAME/ANIZ/PYRAMIDUP", "GAME/ANIZ/PYRAMIDUP", "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_CHECK", "PYRAMID_CHECK_LO", "GAME/ANIZ/PYRAMIDDOWN", "GAME/IMAGEZ/CHECKPOINTPYRAMIDZ",
     "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"PYRAMID_CHECK_LO", "PYRAMID_CHECK", "GAME/ANIZ/PYRAMIDUP", "GAME/IMAGEZ/CHECKPOINTPYRAMIDZ",
     "GAME/SOUNDZ/PYRAMIDMOVE"},
    {"ROCK", "DEF", "{area}/ANIZ/ROCKBREAK", "{area}/IMAGEZ/ROCKBREAK", "{area}/SOUNDZ/ROCKBREAK"},
    {"ROCK_ALT", "ALT", "{area}/ANIZ/ROCKBREAK", "{area}/IMAGEZ/ROCKBREAK", "{area}/SOUNDZ/ROCKBREAK"},
    {"GROCK", "DEF", "{area}/ANIZ/ROCKBREAK", "{area}/IMAGEZ/ROCKBREAK", "{area}/SOUNDZ/ROCKBREAK"},
    {"BRIDGE", "BRIDGE_LO", "{area}/ANIZ/BRIDGEDOWN", "{area}/IMAGEZ/WATERBRIDGE", "{area}/SOUNDZ/WATERBRIDGEMOVE"},
    {"BRIDGE_LO", "BRIDGE", "{area}/ANIZ/BRIDGEUP", "{area}/IMAGEZ/WATERBRIDGE", "{area}/SOUNDZ/WATERBRIDGEMOVE"},
    {"BRIDGE_HIP", "BRIDGE_LOP", "{area}/ANIZ/TOGGLEBRIDGEDOWN", "{area}/IMAGEZ/TOGGLEWATERBRIDGE",
     "{area}/SOUNDZ/WATERBRIDGEMOVE"},
    {"BRIDGE_LOP", "BRIDGE_HIP", "{area}/ANIZ/TOGGLEBRIDGEUP", "{area}/IMAGEZ/TOGGLEWATERBRIDGE",
     "{area}/SOUNDZ/WATERBRIDGEMOVE"},
    {"DBRIDGE", "DBRIDGE_LO", "{area}/ANIZ/TOGGLEBRIDGEDOWN", "{area}/IMAGEZ/DEATHBRIDGE",
     "{area}/SOUNDZ/DEATHBRIDGEMOVE"},
    {"DBRIDGE_LO", "DBRIDGE", "{area}/ANIZ/TOGGLEBRIDGEUP", "{area}/IMAGEZ/DEATHBRIDGE",
     "{area}/SOUNDZ/DEATHBRIDGEMOVE"},
    {"DBRIDGE_HIP", "DBRIDGE_LOP", "{area}/ANIZ/BRIDGEDOWN", "{area}/IMAGEZ/TOGGLEDEATHBRIDGE",
     "{area}/SOUNDZ/DEATHBRIDGEMOVE"},
    {"DBRIDGE_LOP", "DBRIDGE_HIP", "{area}/ANIZ/BRIDGEUP", "{area}/IMAGEZ/TOGGLEDEATHBRIDGE",
     "{area}/SOUNDZ/DEATHBRIDGEMOVE"},
    {"CRUMBLE", "WATER", "{area}/ANIZ/CRUMBLEBRIDGE", "{area}/IMAGEZ/CRUMBLEWATERBRIDGE",
     "{area}/SOUNDZ/CRUMBLEWATERBRIDGE"},
    {"DCRUMBLE", "DEATH", "{area}/ANIZ/CRUMBLEBRIDGE", "{area}/IMAGEZ/CRUMBLEDEATHBRIDGE",
     "{area}/SOUNDZ/CRUMBLEDEATHBRIDGE"},
    {"BRICKZ_N", "METAL_TILE", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NN", "BRICKZ_N", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NNN", "BRICKZ_NN", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_R", "METAL_TILE", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/REDBRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NR", "BRICKZ_N", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/REDBRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NNR", "BRICKZ_NN", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/REDBRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_RN", "BRICKZ_R", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_RNN", "BRICKZ_RN", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NRN", "BRICKZ_NR", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_Y", "METAL_TILE", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/GOLDBRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NY", "BRICKZ_N", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/GOLDBRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NNY", "BRICKZ_NN", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/GOLDBRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_YN", "BRICKZ_Y", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_YNN", "BRICKZ_YN", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NYN", "BRICKZ_NY", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_B", "METAL_TILE", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BLUEBRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NB", "BRICKZ_N", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BLUEBRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NNB", "BRICKZ_NN", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BLUEBRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_BN", "BRICKZ_B", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_BNN", "BRICKZ_BN", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NBN", "BRICKZ_NB", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_K", "METAL_TILE", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BLACKBRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NK", "BRICKZ_K", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BLACKBRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NNK", "BRICKZ_NN", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BLACKBRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_KN", "BRICKZ_K", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_KNN", "BRICKZ_KN", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
    {"BRICKZ_NKN", "BRICKZ_NK", "GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/BRICKBREAK", "GAME/SOUNDZ/BRICKBREAK"},
};

// Dizgruntled client/src/data/AreaInfo.ts (MIT).
const AreaInfo kAreas[8] = {
    {1, "SINK", "", 0, 0, ""},
    {2, "SINK", "", 0, 0, ""},
    {3, "BURN", "EXPLODE", 1050, 0, "LAVAGEYSER"},
    {4, "FALL", "EXPLODE", 2480, 0, "CANDLEUP"},
    {5, "FALL", "FALL", 4280, 1400, "TRAPDOOROPEN"},
    {6, "MELT", "ELECTROCUTE", 1760, 0, ""},
    {7, "SINK", "EXPLODE", 1560, 0, ""},
    {8, "FALL", "EXPLODE", 1050, 0, "LAVAGEYSER"},
};

const std::map<std::string, uint64_t>& trait_map() {
    static const std::map<std::string, uint64_t> m = [] {
        std::map<std::string, uint64_t> r;
        for (const TraitEntry& e : kTileTraits) r[e.type] = e.traits;
        return r;
    }();
    return m;
}

const ToggleEntry* find_toggle(const std::string& type) {
    for (const ToggleEntry& e : kTileToggles)
        if (type == e.type) return &e;
    return nullptr;
}

std::string replace_area(const char* s, int area) {
    std::string r(s);
    const std::string key = "{area}";
    const size_t p = r.find(key);
    if (p != std::string::npos) r.replace(p, key.size(), "AREA" + std::to_string(area));
    return r;
}

// Nummern über 100000 (und -1 als u32) sind in Dizgruntled "DEATH" (Registry.getTileTraits).
bool is_death_number(int32_t tile) {
    return tile < 0 || tile > 100000;
}

}  // namespace

TileRules::TileRules(int area) : area_(area) {
    if (area < 1 || area > 8)
        throw std::runtime_error("Kachelregeln: Gebiet " + std::to_string(area) + " gibt es nicht (1..8)");
    const std::map<std::string, uint64_t>& tm = trait_map();
    for (const TypeEntry& e : kTileTypes) {
        const bool first = e.cond == 0 || (e.cond == 1 && area <= 4) || (e.cond == 2 && area == 2);
        names_.push_back(first ? e.name : e.other);
        const auto it = tm.find(names_.back());
        traits_.push_back(it == tm.end() ? 0 : it->second);
    }
}

const AreaInfo& TileRules::area_info() const {
    return kAreas[area_ - 1];
}

const std::string& TileRules::type_name(int32_t tile) const {
    static const std::string death = "DEATH", none;
    if (is_death_number(tile)) return death;
    if (tile < 1 || size_t(tile) > names_.size()) return none;
    return names_[size_t(tile) - 1];
}

uint64_t TileRules::traits(int32_t tile) const {
    if (is_death_number(tile)) return trait_map().at("DEATH");
    if (tile < 1 || size_t(tile) > traits_.size()) return 0;
    return traits_[size_t(tile) - 1];
}

int32_t TileRules::first_tile_of(const std::string& type) const {
    for (size_t i = 0; i < names_.size(); ++i)
        if (names_[i] == type) return int32_t(i + 1);
    return -1;
}

bool TileRules::can_toggle(int32_t tile) const {
    return find_toggle(type_name(tile)) != nullptr;
}

int32_t TileRules::toggled(int32_t tile, TileToggleEffect* fx) const {
    const ToggleEntry* t = find_toggle(type_name(tile));
    if (!t) return tile;
    if (fx) {
        fx->animation = replace_area(t->animation, area_);
        fx->images = replace_area(t->images, area_);
        fx->sound = replace_area(t->sound, area_);
    }
    const int32_t next = first_tile_of(t->next);
    return next > 0 ? next : 1;
}

bool TileRules::arrow_direction(int32_t tile, Facing& dir) {
    switch (tile) {
        case 201:
        case 205:
            dir = Facing::North;
            return true;
        case 202:
        case 206:
            dir = Facing::South;
            return true;
        case 203:
        case 207:
            dir = Facing::West;
            return true;
        case 204:
        case 208:
            dir = Facing::East;
            return true;
        default:
            return false;
    }
}

int level_area_number(const WwdLevel& level) {
    for (const std::string* s : {&level.tile_directory, &level.image_sets[0]}) {
        std::string up;
        for (char c : *s) up += char(std::toupper(static_cast<unsigned char>(c)));
        const size_t p = up.find("AREA");
        if (p != std::string::npos && p + 4 < up.size()) {
            const int n = up[p + 4] - '0';
            if (n >= 1 && n <= 8) return n;
        }
    }
    throw std::runtime_error("Level ohne Gebietsnummer (Kachelverzeichnis \"" + level.tile_directory + "\")");
}

}  // namespace gruntz
