#pragma once
// Welche Musik und welche Töne wann spielen. Abgeleitet aus Dizgruntled (MIT, Klon gruntz-dizgruntled
// 301536c, nur gelesen): game/Game.ts (getMap: Intro und Thema je Level), game/SoundManager.ts (Intro
// einmal, dann Thema wiederholt; Ambient-Lautstärke), logic/buildLogic.ts (GlobalAmbientSound),
// views/SoundView.ts, controllers/*.ts (Geräusche je Ereignis), game/CommandController.ts (Stimmen bei
// Auswahl und Befehl), data/GruntVoices.ts (Variantenlisten, übernommen als Daten).
// Jeder Pfad dieser Tabellen ist in tests/test_audio.cpp gegen die Archive geprüft.
#include <cstdint>
#include <string>
#include <vector>

namespace gruntz {

// ---- Musik ----------------------------------------------------------------------------------------

struct LevelMusic {
    std::string intro;  // einmal
    std::string theme;  // danach in Schleife
};

// intro = AREAn/MIDIZ/INTRO<i>.XMI, Thema = AREAn/MIDIZ/AMBIENT<i>.XMI mit i = (level + 1) % 2: Level 1 nimmt die 0.
// Belegt an der Exe (FUN_004da230, Formate "INTRO%d" und "AMBIENT%d") und an den Anforderungen des laufenden
// Originals in allen 36 Leveln (docs/original-vergleich.md, Karte 3521). Dizgruntled Game.ts rechnet level % 2.
LevelMusic level_music(int area, int level);
// Dasselbe aus einem Levelpfad wie "AREA1/WORLDZ/LEVEL3.WWD" oder ".../TRAINING2.WWD" (als Level 38); leere Pfade,
// wenn der Pfad kein AREAn mit LEVELm oder TRAININGm hat.
LevelMusic level_music_for_path(const std::string& wwd_path);

// Musik außerhalb der Level. Zuordnung nach Dateinamen und Ordnern, vermutet.
namespace music {
constexpr const char* kMenuChord = "STATEZ/MENU/MIDIZ/CHORD.XMI";  // 2,2 s, kurzer Akkord im Menü
constexpr const char* kCredits = "STATEZ/CREDITZ/MIDIZ/PLAY.XMI";  // gleich AREA1/MIDIZ/AMBIENT0.XMI
constexpr const char* kCreditsLogo = "STATEZ/CREDITZ/MIDIZ/MONOLITH.XMI";
constexpr const char* kMonolith = "GAME/MIDIZ/MONOLITH.XMI";  // Monolith-Logo
constexpr const char* kCurse = "GAME/MIDIZ/CURSE.XMI";        // 31 s, Zweck unbekannt
}  // namespace music

// ---- Stimmen (GRUNTZ.VRZ) -------------------------------------------------------------------------

enum class Voice {
    SelectGrunt,    // Grunt angeklickt (CommandController.speakSelect)
    SelectAngry,    // derselbe Grunt mehr als 2-mal hintereinander
    SelectFuming,   // mehr als 4-mal
    GoodCommand,    // Laufbefehl angenommen (speakCommand)
    AttackCommand,  // Angriffsbefehl auf einen Gegner
    BadCommand,     // kein Weg zum Ziel
    Entrance,       // Grunt erscheint (GruntController, Level.ts)
    Exit,           // Grunt erreicht den Ausgang (FortController)
    EnemySees,      // Gegner-KI entdeckt einen Grunt (AIController)
    SecretSwitch,   // geheimer Schalter (SwitchController)
    SecretSpot,     // Wurmloch-Auslöser (WormholeTriggerController)
    DamageTile,     // Stachelkachel (TileController)
    DeathExplode,   // DeathController
    DeathHole,      // TileController
    DeathGoo,       // DeathController (Tod ohne eigene Stimme)
    DeathKaraoke,   // DeathController (Tanz-Tod)
    BombItem,       // Werkzeugstimmen (ToolController), ITEM = Werkzeug benutzt
    BrickItem,
    GauntletzItem,
    GooberItem,
    ShovelItem,
    SpyItem,
    WandItem,
    ToobSplash,  // Schwimmring ins Wasser (MoveController)
    KingJoy,     // König tanzt am Levelende (FortController)
    FortPanic,   // Battlez: the own fort is under attack (Gruntz.exe 1.01, 0x00445190, voice group 1088)
    Count
};

struct VoiceSet {
    const char* prefix;                 // Archivpfad ohne Variante und ohne ".WAV"
    std::vector<const char*> variants;  // Endungen, eine wird gewählt
};

const VoiceSet& voice_set(Voice v);
// Archivpfad einer Variante: prefix + variants[pick % Anzahl], z. B. "VOICES/ACKNOWLEDGE/SELECTGRUNT1J".
std::string voice_path(Voice v, uint32_t pick);
// Aufheben eines Werkzeugs oder Spielzeugs (PickupController): VOICES/PICKUPZ/<name>PICKUP<A|B>.
// name wie in den Dateien, mit Z am Ende ("SHOVELZ", "BRICKZ", "GOOBERZ").
std::string pickup_voice_path(const std::string& name, uint32_t pick);
// Durchsage aus dem Megafon: VOICES/MEGAPHONEZ/<name>PHONEZ<A|B>.
std::string megaphone_voice_path(const std::string& name, uint32_t pick);
// VoiceTrigger-Objekt im Level (VoiceController): Gruppe 0..2 = CONFUSED/SCARED/TIMING, Variante 0 = 'A'.
std::string area_trigger_voice_path(int group, int variant);

// ---- Geräusche (GRUNTZ.REZ) -----------------------------------------------------------------------

namespace sound {
// Gemeinsame Geräusche, Ereignis laut Dizgruntled-Controller in Klammern.
constexpr const char* kFlagRise = "GAME/SOUNDZ/FLAGRISE";        // Kontrollpunkt erreicht
constexpr const char* kBrickBreak = "GAME/SOUNDZ/BRICKBREAK";    // Mauerstein zerbricht
constexpr const char* kFinishLevel = "GAME/SOUNDZ/FINISHLEVEL";  // Ausgang
constexpr const char* kPowerup = "GAME/SOUNDZ/POWERUP";          // Powerup oder Geheimbuchstabe
constexpr const char* kTreasure = "GAME/SOUNDZ/TREASURE";        // Münze, Werkzeug, Spielzeug
constexpr const char* kWarpstoneFly = "GAME/SOUNDZ/WARPSTONEFLY";
constexpr const char* kSwitchDown = "GAME/SOUNDZ/SWITCHDOWN";
constexpr const char* kSwitchUp = "GAME/SOUNDZ/SWITCHUP";
constexpr const char* kSecretSwitch = "GAME/SOUNDZ/SECRETSWITCH";
constexpr const char* kTimeBomb = "GAME/SOUNDZ/TIMEBOMB1";
constexpr const char* kTeleporterOpen = "GAME/SOUNDZ/TELEPORTEROPEN";
constexpr const char* kTeleportLoop = "GAME/SOUNDZ/TELEPORTLOOP";  // Schleife
constexpr const char* kTeleporterClose = "GAME/SOUNDZ/TELEPORTERCLOSE";
constexpr const char* kGooCooking = "GAME/SOUNDZ/GOOCOOKING1";
constexpr const char* kCookingComplete = "GAME/SOUNDZ/COOKINGCOMPLETE";
constexpr const char* kChat = "GAME/SOUNDZ/CHAT";  // a line of another player (Gruntz.exe 1.01, 0x004b9939)
// Buttons of the dialogs (Gruntz.exe 1.01, 0x004fea40).
constexpr const char* kTabHighlight = "GAME/SOUNDZ/TABHIGHLIGHT1";
constexpr const char* kSelect = "GAME/SOUNDZ/SELECT";           // Name passt zur Auswahl, vermutet
constexpr const char* kBadSelect = "GAME/SOUNDZ/BADSELECT";     // vermutet
constexpr const char* kBootyLoop = "STATEZ/BOOTY/SOUNDZ/LOOP";  // Bootybildschirm, Schleife
constexpr const char* kMenuLoop = "STATEZ/MENU/SOUNDZ/MENU";    // Menümusik als WAV (1,4 MB), vermutet
constexpr const char* kMenuSelect = "STATEZ/MENU/SOUNDZ/SELECT";
constexpr const char* kMenuActivate = "STATEZ/MENU/SOUNDZ/ACTIVATE";
// Grunt-Geräusche (AttackController, DeathController, TileController)
constexpr const char* kImpactPrefix = "GRUNTZ/SOUNDZ/NORMALGRUNT/IMPACTMM";  // + 1..4
constexpr const char* kGruntPuddle = "GRUNTZ/SOUNDZ/NORMALGRUNT/GRUNTPUDDLE";
constexpr const char* kExitDisappear = "GRUNTZ/SOUNDZ/EXITZ/DISAPPEAR";
}  // namespace sound

// Todesgeräusch nach Todesart wie GruntPose::death_kind ("EXPLODE", "MELT", "FALL", "SQUASH", "BURN",
// "SHATTER", "HOLE", "SINK", "ELECTROCUTE"); leer bei unbekannter Art. pick wählt bei HOLE und SINK.
std::string death_sound_path(const std::string& kind, uint32_t pick);

// Geräusch eines Gebiets, z. B. area_sound_path(4, "ROCKBREAK") = "AREA4/SOUNDZ/ROCKBREAK".
std::string area_sound_path(int area, const std::string& name);
// Geräusch der Gebietsfalle (StaticHazardController, Dizgruntled data/AreaInfo.ts), leer ohne.
std::string static_hazard_sound_path(int area);

// GlobalAmbientSound im Level: Feld "sound" des WWD-Objekts ("LEVEL_AMBIENT_WATER") nach
// AREAn/SOUNDZ/AMBIENT/WATER. Objekte in AREA6 nennen "AREA6LOOP", im Archiv liegt nur AMBIENT6LOOP
// (Dizgruntled getWorldRez.ts lenkt um). Das Original bleibt dort still (LEVEL24, Karte 3521): leer. Leer auch, wenn
// kein AMBIENT-Verweis.
// Lautstärke wie Dizgruntled SoundView: damage / 100 * 0,2; Schleife, wenn move_rect.right (Pause) 0 ist.
std::string ambient_sound_path(int area, const std::string& wwd_sound);
float ambient_volume(int damage);

// Ereignis eines ANI-Bilds nach Archivpfaden. Belegt am Archiv (283 Ereignisse in 660 ANI): die Namen
// folgen dem Präfix-Schema der Bildverweise, "GAME_X" = GAME/SOUNDZ/X, "LEVEL_X" = AREAn/SOUNDZ/X,
// "GRUNTZ_A_B" = GRUNTZ/SOUNDZ/A/B. Ein Ereignis kann mehrere Namen mit Leerzeichen tragen
// ("LEVEL_BIRDHAZARDFLY1 LEVEL_BIRDHAZARDFLY2 ..."); vermutet: das Spiel wählt einen davon zufällig.
std::vector<std::string> animation_event_sounds(const std::string& event, int area);

// Shortest time between two starts of the same sound, 0 without a limit. path is an archive path with .WAV.
// The table of Gruntz.exe (SetSoundIntervals 0x004dc090).
uint32_t sound_min_interval_ms(const std::string& path);

}  // namespace gruntz
