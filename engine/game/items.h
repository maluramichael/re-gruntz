#pragma once
// Gegenstände und Werkzeugwerte von Gruntz. Herkunft: Dizgruntled (MIT), client/src/logic/Pickup.ts
// (Listen TOOLS, TOYS ..., getPickupItem, getPickupItemFromImage), client/src/data/GruntInfo.ts (ToolInfos)
// und client/src/data/GruntVoices.ts (Sprachvarianten), Stand 301536c. Nachgebaut.
#include <cstdint>
#include <string>
#include <vector>

#include "audio/sound_table.h"  // VoiceSet

namespace gruntz {

enum class ItemType : uint8_t { None, Tool, Toy, Powerup, Curse, Reward, Utility };

// Werte je Werkzeug (Dizgruntled GruntInfo.ts ToolInfos). Zeiten in Millisekunden.
struct ToolInfo {
    const char* name;
    int damage;
    int rate;           // Zeit für einen Schritt von Kachel zu Kachel
    int recharge;       // Ausdauer nach Angriff, 0 = keine Erholung nötig
    int item_recharge;  // Ausdauer nach Werkzeuggebrauch (0 = wie recharge)
    int attack_delay;   // Zeit bis zum Treffer
    int attack_idle_delay;
    int struck_delay;
    int death_duration;  // DEATH.ANI des Werkzeugs, 0 = 3500 (GOO)
};

// Werte eines Werkzeugs. Leer oder unbekannt = NORMAL. "WARPSTONEZ1".."4" = WARPSTONEZ.
const ToolInfo& tool_info(const std::string& tool);

// Werte je Spielzeug (Dizgruntled GruntInfo.ts ToyInfos). rate/tiles nur bei Spielzeug, das fährt (Lauflernhilfe,
// Dreirad, Gokart, Springstock): alle rate ms eine Kachel, nach tiles Kacheln neue Richtung.
struct ToyInfo {
    const char* name;
    int duration;        // so lange spielt ein Gegner damit
    int break_duration;  // TOY-BREAK am Ende
    int rate;            // 0 = bleibt stehen
    int tiles;
};
// nullptr für unbekannte Namen.
const ToyInfo* toy_info(const std::string& toy);

// Pickup-Nummer der WWD-Felder powerup/points (Dizgruntled Pickup.ts getPickupItem). 0 = nichts ("").
std::string pickup_item(int32_t index);
// Umkehrung: kleinste Pickup-Nummer des Gegenstands, 0 für unbekannt (Dizgruntled Pickup.ts getPickupIndex; Bilder
// GAME/IMAGEZ/INGAMEICONZ/NORMCHIPZ/FRAMEnnn der Seitenleiste).
int32_t pickup_index(const std::string& item);
// Gegenstand aus dem Bildverweis eines InGameIcon ("GAME_INGAMEICONZ_TOOLZ_GAUNTLETZ" -> "GAUNTLETZ",
// "GAME_INGAMEICONZ_TOYZ_BEACHBALLZ" -> "BEACHBALL", "GAME_INGAMEICONZ_SECRETW" -> "SECRETW").
// Nachbau von getPickupItemFromImage; nimmt den rohen WWD-Verweis oder einen Archivpfad.
std::string pickup_item_from_image(const std::string& image_ref);
ItemType item_type(const std::string& item);
// The warpstone or one of its pieces (WARPSTONEZ1 to 4): a tool that no statistic counts.
bool is_warpstone(const std::string& item);
// May a mod hand out this item as `type`? Everything with a pickup number, except the warpstone: its piece belongs to
// the level (WARPSTONEZ1 to 4).
bool mod_may_give(const std::string& item, ItemType type);
// Werkzeug für GruntStartingPoint.powerup (1-basiert in TOOLS), "" für 0 oder ungültig.
std::string tool_from_index(int32_t index);
// Spielzeug für GruntStartingPoint.damage (Nummer - 23 in TOYS), "" für ungültig.
std::string toy_from_index(int32_t index);

// Werkzeuge, mit denen ein Grunt Wasser betritt (Dizgruntled GruntInfo.ts WATER_TOOLS).
bool is_water_tool(const std::string& tool);

// Namensteil der Sprachdatei beim Aufheben (Dizgruntled PickupController.getSoundName):
// VOICES/PICKUPZ/<name>PICKUP<A|B>.WAV
std::string pickup_voice_name(const std::string& item);

// Teamfarben (Dizgruntled data.ts COLORS und buildLogic.ts TEAM_COLORS), KI-Namen (data.ts AI).
const char* color_name(int32_t index);      // COLORS[index], "" außerhalb
const char* team_color_name(int32_t team);  // TEAM_COLORS[team], "" außerhalb
// Farbnummer der Exe (Paletten <name>TOOL, Zuordnung um 0x4e2440, 17 Farben), "" außerhalb. Pfützen im Level tragen
// sie im WWD-Feld score (am laufenden Original gesehen, Karte 3521). Nicht dieselbe Reihenfolge wie color_name.
const char* palette_color_name(int32_t index);
// Farbe eines Zauberstabs oder einer Rolle am Boden nach dem Zauber 1 bis 6 (Dizgruntled views/PickupView.ts
// SPELL_PALETTES; die Spielhilfe "Spellz" nennt Weiß Frost, Grün Heilung, Orange Auferstehung, Rot Rollkugeln).
// "" außerhalb.
const char* spell_color_name(int32_t spell);
const char* ai_name(int32_t index);  // AI[index], "" für 0 oder außerhalb
// Werkzeug, das ein KI-Typ immer trägt (Dizgruntled buildLogic.ts AI_TOOLS), "" sonst.
const char* ai_tool(const std::string& ai);

// Sprachvarianten (Dizgruntled GruntVoices.ts). Pfad = Präfix + Variante + ".WAV", VoiceSet aus audio/sound_table.h.
const VoiceSet& voices_select();          // VOICES/ACKNOWLEDGE/SELECTGRUNT
const VoiceSet& voices_good_command();    // VOICES/ACKNOWLEDGE/GOODCOMMAND
const VoiceSet& voices_bad_command();     // VOICES/ACKNOWLEDGE/BADCOMMAND
const VoiceSet& voices_attack_command();  // VOICES/ACKNOWLEDGE/COMMANDATTACK
const VoiceSet& voices_entry();           // VOICES/ENTRANCEZ/
const VoiceSet& voices_exit();            // VOICES/EXITZ/
const VoiceSet& voices_goo_death();       // VOICES/GRUNTZ/NORMALGRUNT/DEATH
const VoiceSet& voices_spikez();          // VOICES/DAMAGETILE/DAMAGE
const VoiceSet& voices_gauntletz();       // VOICES/GRUNTZ/GAUNTLETZGRUNT/ITEM
const VoiceSet& voices_shovel();          // VOICES/GRUNTZ/SHOVELGRUNT/ITEM

}  // namespace gruntz
