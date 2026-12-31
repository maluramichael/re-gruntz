#include "anim/object_anim.h"

#include <cstdlib>

#include "assets/world.h"
#include "game/items.h"
#include "game/tile_rules.h"

namespace gruntz {
namespace {

// Dizgruntled client/src/data/data.ts (TEAMS, COLORS) und logic/Pickup.ts (POWERUPS, CURSES).
const char* const kTeams[] = {"KING", "NAPOLEAN", "PATTON", "VIKING"};
const char* const kPowerups[] = {"GHOST",      "SUPERSPEED", "INVULNERABILITY", "CONVERSION",
                                 "DEATHTOUCH", "ROIDZ",      "REACTIVEARMOR"};
const char* const kCurses[] = {"BLACKSCREEN", "MINICAM", "RANDOMCOLORZ", "SCREENSHAKE"};

template <size_t N>
bool contains(const char* const (&table)[N], const std::string& s) {
    for (const char* t : table)
        if (s == t) return true;
    return false;
}

template <size_t N>
const char* pick(const char* const (&table)[N], int index) {
    return index >= 0 && size_t(index) < N ? table[index] : nullptr;
}

std::string last_component(const std::string& path) {
    const size_t slash = path.rfind('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// Teamfarbe eines Teams: in Dizgruntled hat nur das Spielerteam 0 eine Farbe (game/Game.ts getTeam: ORANGE).
std::string team_color(int team, bool battle = false) {
    // Battlez (Karte 3406): vier Teams, Standardfarben ORANGE, GREEN, BLUE, RED (FUN_004e2430).
    static const char* const kBattleColors[] = {"ORANGE", "GREEN", "BLUE", "RED"};
    if (battle) return team >= 0 && team < 4 ? kBattleColors[team] : "";
    return team == 0 ? "ORANGE" : "";
}

ObjectVisual still(const std::string& images, const WwdObject& o) {
    ObjectVisual v;
    v.images = images;
    v.still_frame = o.i < 1 ? 1 : o.i;
    return v;
}

ObjectVisual cycle(const std::string& images, const std::string& ani = std::string()) {
    ObjectVisual v;
    v.images = images;
    v.ani = ani;
    v.animated = true;
    return v;
}

// Glitter over pickups after Dizgruntled views/PickupView.ts (getSparkle): curse green, powerup red. Dizgruntled also
// puts gold glitter on the WARP letters; Gruntz.exe does not (0x00495a30 creates only green and red, and none of the
// recordings of levels 1, 4 and 10 shows any).
std::string pickup_sparkle(const std::string& images) {
    const std::string item = last_component(images);
    if (images.find("/INGAMEICONZ/POWERUPZ/") != std::string::npos) {
        if (contains(kPowerups, item)) return "GAME/IMAGEZ/GLITTERRED";
        if (contains(kCurses, item)) return "GAME/IMAGEZ/GLITTERGREEN";
        return {};  // COIN, HEALTH1..3, MEGAPHONEZ, STOPWATCH
    }
    return {};
}

}  // namespace

bool is_editor_only_image(const std::string& image_set_path) {
    return image_set_path.compare(0, 25, "GAME/IMAGEZ/WAPWORLDONLY/") == 0 ||
           image_set_path == "GAME/IMAGEZ/WAPWORLDONLY";
}

std::string resolve_animation_ref(const WwdLevel& level, const std::string& ref) {
    std::string p = level.resolve_image_set(ref);
    if (p.empty()) return {};
    const size_t at = p.find("/IMAGEZ/");
    if (at == std::string::npos) return {};
    p.replace(at, 8, "/ANIZ/");
    return p + ".ANI";
}

std::string level_area(const WwdLevel& level) {
    for (const std::string& prefix : level.prefixes) {
        if (prefix != "LEVEL") continue;
        const std::string p = level.resolve_image_set("LEVEL_X");
        const size_t slash = p.find('/');
        return slash == std::string::npos ? std::string() : p.substr(0, slash);
    }
    return {};
}

namespace {

// Objekte mit Spiellogik stehen im WWD frei neben der Kachelmitte, das Original zeichnet sie auf der Mitte.
// Pixelgenau verglichen: Fort in TRAINING4, LEVEL1 und LEVEL13 (Karte 3521), Pfützen, Pickups, Hilfebücher und
// Wurmlöcher an den Startbildern der 36 Level (Karte 3529). Dizgruntled logic/buildLogic.ts (snapPosition) tut das
// auch für Logiken, die in keinem Startbild zu sehen sind; die bleiben hier, bis sie belegt sind. Frei liegen
// nachweislich Candy und Fortfahnen.
bool on_tile_center(const std::string& logic) {
    return logic == "ExitTrigger" || logic == "GruntPuddle" || logic == "InGameIcon" || logic == "InGameText" ||
           logic == "Teleporter" || logic == "TileTriggerSwitch";  // Plattensymbol, FUN_00512b80
}

// Druckplatten, die ein Werkzeug oder Spielzeug verlangen, tragen dessen kleines Statz-Symbol ("Item Specific Pressure
// Platez have an icon of a Tool or a Toy on them", Spielhilfe). Gruntz.exe FUN_00512b80: Bild Nummer = Pickup-Nummer
// aus GAME_STATUSBAR_TABZ_STATZTAB_SMALLICONZ, hinter allem anderen. smarts an anderen Schaltern zählt nicht.
void add_plate_icon(const WwdLevel& level, const WwdObject& o, std::vector<ObjectVisual>& out) {
    const WwdPlane& plane = level.main_plane();
    const int tx = o.x / plane.tile_width, ty = o.y / plane.tile_height;
    const std::string area = level_area(level);
    if (!o.smarts || tx < 0 || ty < 0 || tx >= plane.tiles_x || ty >= plane.tiles_y || area.size() < 5) return;
    const std::string type =
        TileRules(std::atoi(area.c_str() + 4)).type_name(plane.tiles[size_t(ty * plane.tiles_x + tx)]);
    if (type.rfind("SWITCH_CHECK", 0) != 0) return;
    ObjectVisual v = still(level.resolve_image_set("GAME_STATUSBAR_TABZ_STATZTAB_SMALLICONZ"), o);
    v.layer = DrawLayer::Floor;
    v.floor_order = floor_order::kBehindCandy;
    v.still_frame = o.smarts;
    out.push_back(v);
}

// Dizgruntled views/PickupView.ts: all pictures, zIndex 150.
void add_pickup(const std::string& images, const WwdObject& o, bool battle, std::vector<ObjectVisual>& out) {
    ObjectVisual v = cycle(images);
    v.layer = DrawLayer::Floor;
    v.floor_order = floor_order::kPickup;
    // Wand and scroll carry the colour of their spell in Questz levels (face_dir as in the game logic).
    const std::string item = last_component(images);
    if (!battle && (item == "WANDZ" || item == "SCROLLZ")) v.color = spell_color_name(o.face_dir);
    out.push_back(v);
    const std::string sparkle = pickup_sparkle(images);
    if (!sparkle.empty()) {
        ObjectVisual s = cycle(sparkle);
        s.layer = DrawLayer::Floor;
        s.floor_order = floor_order::kPickup;
        out.push_back(s);
    }
}

// Dizgruntled views/FortView.ts: the fort with all pictures, above it the warlord of the team (smarts) idling. Fort and
// Grunts both have z = 0 in the WWD (all 105 forts of the 54 levels). Dizgruntled sorts the fort by the lower edge of
// the picture (getZIndex), then a Grunt in the middle row of the fort vanishes behind the tyre on the tree (card 3385).
// Here the middle of the fort counts: Grunts in the middle and lower row stand in front, in the upper row behind. How
// the original sorts is not known.
void add_fort(const std::string& images, const WwdObject& o, bool battle, std::vector<ObjectVisual>& out) {
    ObjectVisual fort = cycle(images);
    fort.sort_at_anchor = true;
    out.push_back(fort);
    const char* team = pick(kTeams, o.smarts);
    if (!team) return;
    ObjectVisual w = cycle(std::string("GRUNTZ/IMAGEZ/WARLORDZ/") + team + "/IDLE",
                           std::string("GRUNTZ/ANIZ/WARLORDZ/") + team + "/IDLE1.ANI");
    w.color = team_color(o.smarts, battle);
    out.push_back(w);
}

// Gruntz.exe FUN_004b4a80: the UFO is half transparent (draw mode 8, level 0x80), with two ordinary spot lights 64
// pixels to its left and right, so brightening. ponytail: here they stand still, the game logic replaces these images
// on load and moves them (game/game.cpp, ufo_light).
void add_ufo(const WwdLevel& level, const std::string& images, const WwdObject& o, std::vector<ObjectVisual>& out) {
    ObjectVisual ufo = cycle(images, level_area(level) + "/ANIZ/UFO.ANI");
    ufo.color = "@50";
    out.push_back(ufo);
    for (int dx : {64, -64}) {
        ObjectVisual spot = still("AREA8/IMAGEZ/SPOTLIGHT", o);
        spot.still_frame = 1;
        spot.color = "brighten";
        spot.dx = dx;
        out.push_back(spot);
    }
}

std::vector<ObjectVisual> visuals_at_anchor(const WwdLevel& level, const WwdObject& o) {
    std::vector<ObjectVisual> out;
    if (o.draw_flags & WwdObject::kNoDraw) return out;
    const std::string& logic = o.logic;
    const bool battle = level.name.find("Battlez") != std::string::npos;

    // Pfützen haben im Level nur eine Editor-Marke als Bild (Dizgruntled views/GruntPuddleView.ts).
    if (logic == "GruntPuddle") {
        ObjectVisual v = cycle("GRUNTZ/IMAGEZ/GRUNTPUDDLE", "GRUNTZ/ANIZ/GRUNTPUDDLE/GRUNTPUDDLE2.ANI");
        v.layer = DrawLayer::Floor;
        v.floor_order = floor_order::kPuddle;
        v.color = palette_color_name(o.score);  // Dizgruntled nimmt COLORS[points], das Original nicht (Karte 3521)
        out.push_back(v);
        return out;
    }

    if (logic == "TileTriggerSwitch") {  // Bild im Level nur Editor-Marke
        add_plate_icon(level, o, out);
        return out;
    }

    if (o.image_set.empty()) return out;
    const std::string images = level.resolve_image_set(o.image_set);
    if (images.empty() || is_editor_only_image(images)) return out;

    if (logic == "EyeCandyAni" || logic == "BehindCandyAni") {
        // Dizgruntled buildLogic.ts: animation = 4. Feld, views/EyeCandyView.ts: mit ANI oder alle Bilder.
        ObjectVisual v = cycle(images, o.sound.empty() ? std::string() : resolve_animation_ref(level, o.sound));
        if (logic == "BehindCandyAni") {
            v.layer = DrawLayer::Floor;
            v.floor_order = floor_order::kBehindCandy;
        }
        out.push_back(v);
    } else if (logic == "BehindCandy" || logic == "DoNothing") {
        ObjectVisual v = still(images, o);  // Dizgruntled: EyeCandy mit behind = true
        v.layer = DrawLayer::Floor;
        v.floor_order = floor_order::kBehindCandy;
        out.push_back(v);
    } else if (logic == "InGameIcon") {
        add_pickup(images, o, battle, out);
    } else if (logic == "ExitTrigger") {
        add_fort(images, o, battle, out);
    } else if (logic == "FortressFlag") {
        ObjectVisual v = cycle(images);  // Dizgruntled views/FortressFlagView.ts, Team in smarts
        v.color = team_color(o.smarts, battle);
        out.push_back(v);
    } else if (logic == "GruntCreationPoint") {
        ObjectVisual v = cycle(images);  // Dizgruntled views/GruntCreationPointView.ts, Team in points, zIndex 50
        v.layer = DrawLayer::Floor;
        v.floor_order = floor_order::kCreationPoint;
        v.color = battle ? team_color(o.smarts, true) : team_color(o.points);
        out.push_back(v);
    } else if (logic == "InGameText" || logic == "RollingBall" || logic == "KitchenSlime" || logic == "ToobSpikez") {
        // Hilfebuch, rollende Kugel im Leerlauf (rollt auf der Stelle), Schleim, Röhrenstacheln: alle Bilder im Kreis.
        out.push_back(cycle(images));
    } else if (logic == "StaticHazard") {
        // Dizgruntled views/StaticHazardView.ts: <GEBIET>/ANIZ/STATICHAZARDIDLE (Verzögerung in points > 0) oder ...GO.
        const std::string area = level_area(level);
        out.push_back(cycle(area + "/IMAGEZ/STATICHAZARD",
                            area + "/ANIZ/STATICHAZARD" + (o.points > 0 ? "IDLE" : "GO") + ".ANI"));
    } else if (logic == "UFO") {
        add_ufo(level, images, o, out);
    } else if (logic == "Teleporter") {
        // Dizgruntled views/WormholeView.ts: Lichtbild GAME/IMAGEZ/WORMHOLE, blau bei smarts 1, sonst grün, offen
        // TELEPORTER.ANI, Boden (zIndex 80).
        ObjectVisual v = cycle("GAME/IMAGEZ/WORMHOLE", "GAME/ANIZ/TELEPORTER.ANI");
        v.color = o.smarts == 1 ? "#0088FF" : "#00FF00";
        v.layer = DrawLayer::Floor;
        v.floor_order = floor_order::kWormhole;
        out.push_back(v);
    } else if (logic == "SpotLight") {
        // Gruntz.exe hellt den Grund auf (Sprite::from_brighten). Das Kreisen (Radius smarts) macht die Spiellogik,
        // die dieses Bild beim Laden ersetzt (game/game.cpp, spot_position).
        ObjectVisual v = still("AREA5/IMAGEZ/SPOTLIGHT", o);
        v.still_frame = 1;
        v.color = "brighten";
        out.push_back(v);
    } else if (logic == "RainCloud") {
        // Schatten der Wolke, abgedunkelt wie in Gruntz.exe (Sprite::from_darken). Zieht im Spiel über Wegpunkte,
        // hier steht es am Start (Bewegung: Karte 3260).
        ObjectVisual v = still("AREA7/IMAGEZ/RAINCLOUD", o);
        v.still_frame = 1;
        v.color = "darken";
        out.push_back(v);
    } else {
        // EyeCandy, CheckpointTrigger (Fahne erst bei Erreichen animiert) und alles Übrige: Standbild.
        out.push_back(still(images, o));
    }
    return out;
}

}  // namespace

std::vector<ObjectVisual> describe_object(const WwdLevel& level, const WwdObject& o) {
    std::vector<ObjectVisual> out = visuals_at_anchor(level, o);
    if (on_tile_center(o.logic))
        for (ObjectVisual& v : out) {
            v.dx += (o.x / 32) * 32 + 16 - o.x;
            v.dy += (o.y / 32) * 32 + 16 - o.y;
        }
    return out;
}

}  // namespace gruntz
