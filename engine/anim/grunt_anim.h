#pragma once
// Welche Animation zeigt ein Grunt in welcher GruntPose (Vertrag engine/game/grunt_pose.h)?
//
// Belegt am Archiv (GRUNTZ.REZ, alle 26 Werkzeug-Grunts mit IDLE1.ANI):
//   - Die Bildnummer eines ANI-Bilds ist die Nummer nnn von FRAMEnnn.PID im Bildordner, ohne Versatz.
//   - Bildordner je Richtung und Gruppe: GRUNTZ/IMAGEZ/<WERKZEUG>GRUNT/<RICHTUNG>/<GRUPPE>/ mit den Gruppen IDLE
//   (IDLE1..4),
//     WALK, ATTACK (ATTACK1, ATTACK2, ATTACK-IDLE), STRUCK (STRUCK1, STRUCK2), ITEM (ITEM, ITEM2, USE-ITEM).
//     IDLE1, WALK, ATTACK1/2, ATTACK-IDLE, STRUCK1/2 finden alle Bilder in allen 8 Richtungen.
//   - In den vier Schrägrichtungen enthält IDLE nur die Bilder von IDLE1 (NORMALGRUNT: SOUTH/IDLE 16 Bilder,
//     SOUTHEAST/IDLE nur FRAME006..008). IDLE2..4 gibt es also nur in den vier Hauptrichtungen.
//   - DEATH ohne Richtung: GRUNTZ/IMAGEZ/<WERKZEUG>GRUNT/DEATH/.
//   - Spielzeug-Grunts (BABYWALKER, BIGWHEEL, GOKART, POGOSTICK) haben WALK mit Bildern direkt in <RICHTUNG>/,
//     BEACHBALL, JACKINTHEBOX, JUMPROPE, SCROLL, SQUEAKTOY, YOYO nur TOY1/TOY2/TOY-BREAK mit Bildern im Grunt-Ordner.
//   - Todesarten GRUNTZ/ANIZ/DEATHZ/<ART>: Bilder in GRUNTZ/IMAGEZ/DEATHZ/<ART>, SHATTER und UNFREEZE in FREEZE
//     (Dizgruntled GruntView.ts), FALL2, QUICKFALL, QUICKFALL2 in FALL (nur dort sind alle Bildnummern vorhanden).
//   - ENTRANCEZ/<ART>: Bilder in GRUNTZ/IMAGEZ/ENTRANCEZ, DROP in ENTRANCEZ/DROP; EXITZ/<ART>: GRUNTZ/IMAGEZ/EXITZ.
// Zuordnung Aktion -> ANI nach Dizgruntled client/src/views/GruntView.ts (getAnimation), MIT-Lizenz, nachgebaut.
#include <string>
#include <vector>

#include "anim/frame_timing.h"
#include "game/grunt_pose.h"

namespace gruntz {

struct WwdLevel;
struct WwdObject;

// Ein Kandidat: ANI-Pfad (mit .ANI) und Bildordner. Der erste Kandidat, dessen ANI es gibt und dessen Bilder
// vollständig sind, gilt (Rückfall z. B. IDLE3 in Schrägrichtung -> IDLE1).
struct GruntAnimRef {
    std::string ani;
    std::string images;
    PlayMode mode = PlayMode::Loop;
};

// Ordnername des Werkzeugs: Großbuchstaben, leer -> NORMAL, WARPSTONEZ1..4 -> WARPSTONE (Dizgruntled GruntView.ts).
std::string grunt_tool_name(const std::string& tool);

// Kandidaten in Reihenfolge, am Ende immer die Leerlauf-Animation als Rückfall.
std::vector<GruntAnimRef> grunt_animation_candidates(const GruntPose& pose);

// Auswahlmarkierung unter dem Grunt (Dizgruntled GruntView.ts drawSelect): Schleife.
inline const char* grunt_selection_ani() {
    return "GAME/ANIZ/GRUNTSELECTEDSPRITE.ANI";
}
inline const char* grunt_selection_images() {
    return "GAME/IMAGEZ/GRUNTSELECTEDSPRITE";
}
// Lebensbalken: GAME/IMAGEZ/GRUNTHEALTHSPRITE/FRAME(21 - health), 26 Pixel über dem Grunt (Dizgruntled drawHealth).
// Belegt: der Ordner hat 21 Bilder FRAME001..021. Sichtbar, wenn ausgewählt oder health < 20, und health > 0.
std::string grunt_health_image(int health);
constexpr int kGruntHealthOffsetY = -26;
constexpr int kGruntMaxHealth = 20;
// Ausdauerbalken: GAME/IMAGEZ/GRUNTSTAMINASPRITE/FRAME(21 - stamina), 32 Pixel über dem Grunt, sichtbar solange
// stamina < 20 (Dizgruntled GruntView.drawStamina; Hilfetext: zeigt, wie lange der Grunt bis zum nächsten Werkzeug
// wartet).
std::string grunt_stamina_image(int stamina);
constexpr int kGruntStaminaOffsetY = -32;
// Getragenes Spielzeug: kleines Symbol GAME/IMAGEZ/STATUSBAR/TABZ/STATZTAB/SMALLICONZ/FRAME<Pickup-Nummer> 40 Pixel
// über dem Grunt (Dizgruntled views/GruntView.ts drawToy, offsetY -40).
constexpr int kGruntToyOffsetY = -40;
// Spielhilfe "Toy Bar" und "Wingz Bar": GAME/IMAGEZ/GRUNTTOYTIMESPRITE bzw. GRUNTWINGZTIMESPRITE, je 21 Bilder,
// FRAME(21 - Wert), Höhen nach Dizgruntled views/GruntView.ts (drawToyTime -44, drawFlight -38).
std::string grunt_toy_time_image(int left);
std::string grunt_flight_image(int left);
constexpr int kGruntToyTimeOffsetY = -44;
constexpr int kGruntFlightOffsetY = -38;
// Steht ein solcher Balken da, rückt das Spielzeugsymbol darüber, sonst verdecken sie sich (eigene Wahl).
constexpr int kGruntToyRaisedOffsetY = -56;

// Vorschau ohne Spiellogik: an jedem GruntStartingPoint der Hauptebene ein Grunt im Leerlauf, Blick nach Süden.
// Felder nach Dizgruntled client/src/logic/buildLogic.ts (GruntStartingPoint) und data/data.ts:
//   points = KI-Art (0 = keine), powerup = Werkzeug (1..22, TOOLS[powerup-1]), smarts = Team,
//   Werkzeug der KI-Arten Bomber, Brick, Gauntletz, Goober, Shovel, TimeBomb, Wand steht fest,
//   Farbe: ohne KI und Team > 0 TEAM_COLORS[team] (ORANGE, GREEN, BLUE, RED), sonst COLORS[points] (Team 0 ohne KI:
//   ORANGE). Position: Mitte der Kachel (snapPosition).
std::vector<GruntPose> starting_grunt_poses(const WwdLevel& level);
// The same for one GruntStartingPoint, on the spot where the object stands.
GruntPose starting_grunt_pose(const WwdObject& start);

// Prüfbild: Zeilen verschiedener Werkzeuge und Teamfarben, Spalten die 8 Richtungen (N, NO, O, SO, S, SW, W, NW),
// abwechselnd Laufen und Leerlauf; die erste Zeile ist ausgewählt und hat halbe Lebenskraft und Ausdauer. Linke obere
// Ecke (x, y).
std::vector<GruntPose> gallery_grunt_poses(int x, int y);

}  // namespace gruntz
