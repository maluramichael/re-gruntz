#pragma once
// Wie ein Levelobjekt (WWD) aussieht: Standbild oder Animation, Ebene der Zeichenreihenfolge, Teamfarbe.
//
// Zuordnung Logik -> Darstellung nach Dizgruntled (MIT, nachgebaut): client/src/logic/buildLogic.ts (welche Logik
// welche Felder nutzt) und client/src/views/*View.ts (was gezeichnet wird). Belegt am Archiv (alle 61 Level):
//   - Das 4. Zeichenkettenfeld eines Objekts ("sound") ist bei EyeCandyAni/BehindCandyAni ein ANI-Verweis wie die
//     Bildverweise: LEVEL_WATER1 -> AREAn/ANIZ/WATER1.ANI, GAME_WATER1 -> GAME/ANIZ/WATER1.ANI (2.945 von 3.411
//     Objekten dieser Logiken haben ihn, die übrigen spielen alle Bilder des Ordners, Dizgruntled: je 100 ms).
//   - Bei GlobalAmbientSound ist dasselbe Feld ein Tonverweis (LEVEL_AMBIENT_AMBIENT1A), hier nicht verwendet.
//   - Logiken mit Bild aus GAME/IMAGEZ/WAPWORLDONLY sind Editor-Marken und werden nicht gezeichnet (vermutet, wie
//   bisher).
#include <string>
#include <vector>

#include "anim/frame_timing.h"

namespace gruntz {

struct WwdLevel;
struct WwdObject;

// Zeichenreihenfolge: Boden zuerst (fest geordnet nach floor_order, Dizgruntled zIndex unter 1000), dann alles nach
// z und Unterkante y (Bäume, Grunts), zuletzt Anzeigen (Lebensbalken).
enum class DrawLayer : uint8_t { Floor = 0, Sorted = 1, Overlay = 2 };

// Bodenreihenfolge nach Dizgruntled-zIndex: BehindCandy 10, GruntCreationPoint 50, GruntPuddle 75, Auswahl 100, Pickups
// 150.
namespace floor_order {
constexpr int kBehindCandy = 10;
constexpr int kCreationPoint = 50;
constexpr int kPuddle = 75;
constexpr int kWormhole = 80;
constexpr int kSelection = 100;
constexpr int kPickup = 150;
}  // namespace floor_order

struct ObjectVisual {
    std::string images;     // Archivpfad des Bildordners (oder eines Einzelbilds ohne .PID, wie SpriteCache::frame)
    std::string ani;        // ANI mit .ANI; leer und animated: alle Bilder des Ordners je 100 ms
    bool animated = false;  // false: Standbild still_frame
    int still_frame = 1;    // FRAMEnnn (Objektfeld i, -1 -> 1)
    PlayMode mode = PlayMode::Loop;
    DrawLayer layer = DrawLayer::Sorted;
    int floor_order = 0;
    std::string color;  // Teamfarbe (Palettenpräfix), "#RRGGBB" Lichtbild, "@NN" Deckkraft (SpriteCache::image)
    int dx = 0;         // waagrechter Versatz zum Objekt (Scheinwerfer links und rechts am UFO)
    int dy = 0;         // senkrechter Versatz zum Objekt (Fort auf der Kachelmitte)
    // Sortiert nach dem Ankerpunkt statt nach der Unterkante des Bilds. Nur das Fort: sein Bild reicht bis unter die
    // untere Fortreihe, ein Grunt in der mittleren Reihe läge sonst darunter (Karte 3385).
    bool sort_at_anchor = false;
};

// Darstellung eines Objekts der Hauptebene: leer = nicht zeichnen (kein Bild, Flag NoDraw, Editor-Marke).
// Mehrere Einträge werden in dieser Reihenfolge übereinander gezeichnet (z. B. Fort und Warlord, Pickup und Glitzern).
std::vector<ObjectVisual> describe_object(const WwdLevel& level, const WwdObject& object);

// ANI-Verweis eines Objekts (LEVEL_X, GAME_X) als Archivpfad mit .ANI, leer wenn kein Präfix passt.
std::string resolve_animation_ref(const WwdLevel& level, const std::string& ref);

// Gebiet des Levels ("AREA1") aus dem Bildersatz des Präfixes LEVEL, leer wenn keiner.
std::string level_area(const WwdLevel& level);

// Objekte, die nur im Editor zu sehen sind (Bilder unter GAME/IMAGEZ/WAPWORLDONLY: Auslöser, Wegpunkte, Startpunkte).
bool is_editor_only_image(const std::string& image_set_path);

}  // namespace gruntz
