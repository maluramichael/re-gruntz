#pragma once
// Kachelverhalten von Gruntz: Kachelnummer der Hauptebene -> Typname -> Merkmale (begehbar, Wand, Wasser,
// Tod, Loch, Schalter ...), dazu die Umschaltregeln (Schalter, Brücken, Pyramiden, Felsen, Löcher).
//
// Herkunft der Tabellen: Dizgruntled (MIT), client/src/data/TileTypes.ts, TileTraits.ts, TileToggles.ts,
// AreaInfo.ts und data/data.ts (getTileDirection), Stand 301536c. Nachgebaut, nicht übersetzt eingebunden.
// Gruntz entscheidet das Verhalten allein über die Kachelnummer (die WWD-Kachelbeschreibungen sind in allen
// Original-Leveln "einfach, 32x32, 0", siehe assets/world.h). Die Zuordnung ist für alle 8 Gebiete gleich bis
// auf einige Todeskacheln (Gebiete 1 bis 4 gegen 5 bis 8) und Kachel 267 (Gebiet 2: Loch).
// Prüfung am echten Archiv: tests/test_game.cpp (tile_rules_match_levels).
#include <cstdint>
#include <string>
#include <vector>

#include "game/grunt_pose.h"

namespace gruntz {

struct WwdLevel;

// Merkmale einer Kachel als Bitmaske, Namen wie in Dizgruntled TileTraits.ts.
enum TileTrait : uint64_t {
    kTraitNogo = 1ull << 0,              // nicht betretbar, aber Diagonalen daneben erlaubt
    kTraitSolid = 1ull << 1,             // Wand: nicht betretbar, sperrt auch Diagonalen
    kTraitHill = 1ull << 2,
    kTraitBreak = 1ull << 3,             // Handschuh (Gauntletz) bricht
    kTraitGiantRock = 1ull << 4,
    kTraitDeath = 1ull << 5,             // Todeskachel, Todesart nach Gebiet (AreaInfo)
    kTraitFly = 1ull << 6,
    kTraitWater = 1ull << 7,             // ertrinken ohne Schwimmreifen (TOOB)
    kTraitHole = 1ull << 8,              // offenes Loch: hineinfallen
    kTraitDig = 1ull << 9,               // Schaufel gräbt (Loch <-> Erdhügel)
    kTraitMound = 1ull << 10,
    kTraitTrap = 1ull << 11,
    kTraitPain = 1ull << 12,             // Stacheln: 2 Lebenspunkte je Sekunde
    kTraitTrigger = 1ull << 13,
    kTraitAuto = 1ull << 14,             // schaltet von selbst im Takt
    kTraitCrumble = 1ull << 15,          // bröckelt eine Sekunde nach dem Betreten
    kTraitCrossArrow = 1ull << 16,
    kTraitArrow = 1ull << 17,            // Pfeil: schiebt den Grunt weiter
    kTraitLeftArrow = 1ull << 18,
    kTraitRightArrow = 1ull << 19,
    kTraitDownArrow = 1ull << 20,
    kTraitUpArrow = 1ull << 21,
    kTraitSwitch = 1ull << 22,           // Schalter oben (drückbar)
    kTraitLowSwitch = 1ull << 23,        // Schalter unten (gedrückt)
    kTraitHoldSwitch = 1ull << 24,       // schaltet beim Verlassen zurück
    kTraitOneSwitch = 1ull << 25,
    kTraitManySwitch = 1ull << 26,
    kTraitPurpleSwitch = 1ull << 27,
    kTraitRedSwitch = 1ull << 28,
    kTraitTimeSwitch = 1ull << 29,
    kTraitOrangeSwitch = 1ull << 30,
    kTraitCheckpointSwitch = 1ull << 31,
    kTraitDiamond5 = 1ull << 32,
    kTraitDiamond1 = 1ull << 33,
    kTraitDiamond20 = 1ull << 34,
    kTraitSecretSwitch = 1ull << 35,
    kTraitBrickz = 1ull << 36,
    kTraitLay = 1ull << 37,
    kTraitPyramid = 1ull << 38,
    kTraitLowPyramid = 1ull << 39,
    kTraitManyPyramid = 1ull << 40,
    kTraitRedPyramid = 1ull << 41,
    kTraitTimePyramid = 1ull << 42,
    kTraitOrangePyramid = 1ull << 43,
    kTraitHide = 1ull << 44,
    kTraitFog = 1ull << 45,
};

// Werte je Gebiet (Dizgruntled AreaInfo.ts): Todesart der Todeskacheln und der statischen Gefahren.
struct AreaInfo {
    int id = 1;
    const char* death = "SINK";                // GRUNTZ/ANIZ/DEATHZ/<death>
    const char* static_hazard_death = "";      // leer = keine
    int static_hazard_time = 0;
    int static_hazard_kill_time = 0;
    const char* static_hazard_sound = "";
};

// Wirkung beim Umschalten einer Kachel (Dizgruntled TileToggles.ts). Pfade mit "{area}" sind schon durch
// "AREAn" ersetzt. Leer = keine Animation oder kein Ton.
struct TileToggleEffect {
    std::string animation;  // z. B. "AREA1/ANIZ/ROCKBREAK"
    std::string images;     // z. B. "AREA1/IMAGEZ/ROCKBREAK"
    std::string sound;      // z. B. "AREA1/SOUNDZ/ROCKBREAK" (ohne .WAV)
};

class TileRules {
public:
    // area: 1..8 (Gebietsnummer aus dem WWD-Kopf), wirft bei anderen Werten.
    explicit TileRules(int area);

    int area() const { return area_; }
    const AreaInfo& area_info() const;

    // Typname der Kachel ("DEF", "WATER", "BRIDGE_LO" ...). Nummern über 100000 und -1 gelten wie in
    // Dizgruntled (Registry.getTileTraits) als "DEATH". Unbekannte Nummern ergeben "".
    const std::string& type_name(int32_t tile) const;
    uint64_t traits(int32_t tile) const;
    bool has(int32_t tile, uint64_t trait) const { return (traits(tile) & trait) != 0; }

    // Erste Kachelnummer mit diesem Typ (Dizgruntled Registry.tileIds), -1 wenn keine.
    int32_t first_tile_of(const std::string& type) const;

    // Umschalten nach TileToggles: liefert die neue Kachelnummer (Typ der Gegenkachel, erste Nummer dieses
    // Typs) oder die alte Nummer, wenn die Kachel keinen Umschalter hat. fx (optional) bekommt die Wirkung.
    // Wie Dizgruntled: fehlt der Zieltyp, wird Kachel 1 (DEF) gesetzt.
    int32_t toggled(int32_t tile, TileToggleEffect* fx = nullptr) const;
    bool can_toggle(int32_t tile) const;

    // Schieberichtung einer Pfeilkachel (Dizgruntled data.ts getTileDirection, Nummern 201 bis 208).
    // Am Level 1 geprüft: die Pfeile schieben auf freie Kacheln, nicht in Treppen oder Hügel.
    // false, wenn die Kachel nicht schiebt.
    static bool arrow_direction(int32_t tile, Facing& dir);
    // Kreuzung zwischen Pfeilen (Kachel 209, am Bild belegt: goldenes Pluszeichen in allen acht Gebieten): wer darauf
    // tritt, läuft in seiner Blickrichtung weiter (Spielhilfe "Intersectionz").
    static bool is_intersection(int32_t tile) { return tile == 209; }

private:
    int area_;
    std::vector<std::string> names_;     // Index = Kachelnummer - 1
    std::vector<uint64_t> traits_;       // Index = Kachelnummer - 1
};

// Gebietsnummer aus dem WWD-Kopf: Kachelverzeichnis "\AREA1\TILEZ" (Dizgruntled getWorldRez.ts liest das
// Zeichen bei Kopfoffset 469 = Kachelverzeichnis[5]). Ersatzweise der erste Bildersatz "AREA1\IMAGEZ".
// Wirft, wenn keine Nummer 1..8 zu finden ist.
int level_area_number(const WwdLevel& level);

}  // namespace gruntz
