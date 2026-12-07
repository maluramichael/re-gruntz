#pragma once
// Vertrag zwischen Spiellogik (engine/game) und Darstellung (engine/scene) für parallele Arbeit:
// Die Logik liefert je Grunt eine GruntPose, die Darstellung wählt daraus Animation und Bild.
// Namen folgen den Verzeichnissen in GRUNTZ.REZ (belegt):
//   GRUNTZ/ANIZ/<WERKZEUG>GRUNT/<AKTION>.ANI   z. B. NORMALGRUNT/WALK.ANI, SHOVELGRUNT/USE-ITEM.ANI
//   GRUNTZ/IMAGEZ/<WERKZEUG>GRUNT/<RICHTUNG>/  z. B. NORMALGRUNT/SOUTHEAST/
//   GRUNTZ/ANIZ/DEATHZ/<TODESART>.ANI          z. B. SINK, BURN, SQUASH, HOLE
//   GRUNTZ/ANIZ/ENTRANCEZ/<ART>.ANI            DROP, ONE, TWO, THREE, RESSURECT (so geschrieben)
#include <cstdint>
#include <string>

namespace gruntz {

// Acht Blickrichtungen, Namen wie die Bildordner.
enum class Facing : uint8_t { North, NorthEast, East, SouthEast, South, SouthWest, West, NorthWest };

inline const char* facing_name(Facing f) {
    static const char* const names[] = {"NORTH", "NORTHEAST", "EAST", "SOUTHEAST",
                                        "SOUTH", "SOUTHWEST", "WEST", "NORTHWEST"};
    return names[static_cast<int>(f)];
}

enum class GruntAction : uint8_t {
    Idle,        // IDLE1..IDLE4 (variant wählt)
    Walk,        // WALK
    UseItem,     // USE-ITEM (Werkzeug auf eine Kachel anwenden)
    Item,        // ITEM (Werkzeug hochhalten nach dem Aufheben, vermutet)
    AttackIdle,  // ATTACK-IDLE
    Attack,      // ATTACK1/ATTACK2 (variant)
    Struck,      // STRUCK1/STRUCK2 (variant)
    Death,       // DEATH des Werkzeugs, oder death_kind gesetzt: GRUNTZ/ANIZ/DEATHZ/<death_kind>
    Entrance,    // GRUNTZ/ANIZ/ENTRANCEZ/<entrance_kind>
    Exit,        // GRUNTZ/ANIZ/EXITZ (Ausgang, vermutet)
    Play,        // Spielzeug (tool = Spielzeugname): variant 1 TOY1, 2 TOY-BREAK, 3 fahren (WALK)
};

// Teamfarben wie die Paletten GRUNTZ/PALETTEZ/<FARBE>TOOL.PAL und <FARBE>TOY.PAL.
// Die Bilder tragen die Grundfarbe GREENTOOL; Dizgruntled (rez/Resources.ts, getColorMapRez) tauscht
// Farbe für Farbe gegen <FARBE>TOOL. Welche Farbe der Spieler in der Kampagne hat, ist offen.
struct GruntPose {
    int32_t id = 0;
    int32_t x = 0, y = 0;  // Weltpixel der Hauptebene (Fußpunkt/Mitte der Kachel wie WWD-Objekte)
    Facing facing = Facing::South;
    GruntAction action = GruntAction::Idle;
    int variant = 1;              // IDLE1.., ATTACK1.., STRUCK1..
    std::string tool = "NORMAL";  // Werkzeug oder Spielzeug als Ordnerpräfix: NORMAL, SHOVEL, GAUNTLETZ, BABYWALKER ...
    std::string color;            // Teamfarbe als Palettenpräfix (BLUE, RED ...), leer = Grundfarbe der Bilder
    std::string death_kind;       // nur bei Death, leer = DEATH.ANI des Werkzeugs
    std::string entrance_kind;    // nur bei Entrance
    int32_t action_time_ms = 0;   // Zeit seit Beginn der Aktion, für die Bildwahl in der Animation
    bool selected = false;
    bool blink_off = false;  // Schutz nach dem Abwurf: Grunt in diesem Takt nicht zeichnen
    int health = 20;         // 0..20, Anzeige GAME/IMAGEZ/GRUNTHEALTHSPRITE (21 Bilder, vermutet)
    int stamina = 20;        // 0..20, unter 20 blauer Balken GAME/IMAGEZ/GRUNTSTAMINASPRITE (Werkzeug lädt nach)
    std::string held_toy;    // getragenes Spielzeug (BEACHBALL ...), Symbol über dem Kopf; leer = keins
    int toy_time = -1;       // 0..20, Restzeit des Spielzeugs (pinker "Toy Bar"), -1 = keiner
    int flight = -1;         // 0..20, Restflugzeit (grauer "Wingz Bar"), -1 = fliegt nicht
    bool ghost = false;      // unsichtbar (Powerup GHOST): nur schwach gezeichnet
};

}  // namespace gruntz
