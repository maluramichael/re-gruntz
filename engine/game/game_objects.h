#pragma once
// Types, numbers and small helpers of the rules. Private to engine/game/: only its files include this.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "assets/world.h"
#include "game/game.h"

namespace gruntz {

// Benannte Wahrheitswerte für Aufrufe (sauber: kein bool-Literal am Aufruf).
inline constexpr bool kAttackCost = true;     // charge_stamina: Kosten eines Angriffs
inline constexpr bool kBlockGrunts = true;    // Wegsuche: andere Gruntz versperren den Weg
inline constexpr bool kByExplosion = true;    // break_tile: durch eine Explosion
inline constexpr bool kEdgeBlast = false;     // Explosion: Rand
inline constexpr bool kEphemeral = true;      // Wurmloch: verschwindet nach der Dauer
inline constexpr bool kFastBomb = true;       // Zeitbombe: kurze Zündschnur
inline constexpr bool kForeignToy = false;    // play_toy: Spielzeug eines anderen
inline constexpr bool kIgnoreGrunts = false;  // Wegsuche: andere Gruntz stehen nicht im Weg
inline constexpr bool kMiddleBlast = true;    // Explosion: Mitte
inline constexpr bool kNoTool = false;        // Wegsuche, Befehl: ohne Werkzeug
inline constexpr bool kOwnToy = true;         // play_toy: eigenes Spielzeug
inline constexpr bool kPermanent = false;     // Wurmloch: bleibt bestehen
inline constexpr bool kPressed = true;        // Schalter: gedrückt
inline constexpr bool kReleased = false;      // Schalter: losgelassen
inline constexpr bool kSlowBomb = false;      // Zeitbombe: normale Zündschnur
inline constexpr bool kStepCost = false;      // charge_stamina: Kosten eines Schritts
inline constexpr bool kThrough = true;        // Wegsuche: durch Gruntz hindurch
inline constexpr bool kUntimed = false;       // Schalter: ohne Zeitschaltung
inline constexpr bool kUseTool = true;        // Wegsuche, Befehl: mit Werkzeug
inline constexpr bool kUseToy = true;         // Befehl: Spielzeug benutzen

// Zeiten in Millisekunden, Herkunft Dizgruntled (Datei in Klammern).
inline constexpr uint32_t kTeleportTime =
    4600 + 1770;                                // TELEPORT_SQUASH_TIME + TELEPORT_CLEANUP_TIME (GruntController)
inline constexpr uint32_t kPickupDelay = 1240;  // PICKUP_DELAY (PickupController)
inline constexpr uint32_t kHelpDelay = 1160;    // HELP_DELAY (PickupController)
// ATTRIBUTEZ [Powerupz] GhostTime, SuperSpeedTime, InvulnerabilityTime, DeathTouchTime, ReactiveArmorTime, RoidzTime.
// Ein Chip im Level kann eine eigene Dauer tragen (WWD face_dir, Dizgruntled effectTime).
inline constexpr uint32_t kPowerupDuration = 20000;
// ATTRIBUTEZ [Powerupz] ConversionTime: so oft kostet die Bekehrung Leben, 5 von 100 (Exe 0x45e14a), hier 1 von 20.
inline constexpr uint32_t kConversionTick = 500;
inline constexpr int kConversionDamage = 1;
// ATTRIBUTEZ [Grunt] EntranceSafeTime: Schutz nach dem Abwurf aus dem Ofen, gerechnet ab Abwurf (Startpunkt vermutet).
// Blinktakt eigene Wahl.
inline constexpr uint32_t kEntranceSafe = 7000;
inline constexpr uint32_t kSafeBlink = 150;
inline constexpr int kKnockBack = 150;  // ATTRIBUTEZ [Grunt] KnockBackTimePerTile
// ATTRIBUTEZ [Spellz] FreezeRadius, HealthRadius; Auferstehen ebenso (Exe-Schlüssel RessurectionRadius).
inline constexpr int kSpellRadius = 8;
inline constexpr int kSpellBallRate = 300;        // ATTRIBUTEZ [Spellz] RollingBallzSpeed
inline constexpr uint32_t kSpellBallTime = 5000;  // ATTRIBUTEZ [Spellz] RollingBallzTime
// ATTRIBUTEZ [Projectile] BoomerangProjectileTimePerTile 200: der ganze Kreis dauert 400 ms je Kachel Abstand.
inline constexpr int kBoomerangMsPerTile = 400;
// ATTRIBUTEZ [Projectile] WingzProjectileTimePerTile; dass der Wert hier wirklich je Kachel gilt, ist vermutet.
inline constexpr int kTornadoMsPerTile = 500;
inline constexpr int kHazardAniPad =
    500;  // ATTRIBUTEZ [Hazardz] AniPad: Fallenfenster = Animation + AniPad (FUN_004fb8d0)
// ATTRIBUTEZ [Hazardz] ObjectDropperDelay, DroppedObjectYOffset, DroppedObjectTimePerTile (200 ms je 32 Pixel).
inline constexpr uint32_t kDropperDelay = 5000;
inline constexpr int kDropHeight = 160;
inline constexpr uint32_t kDropFall = kDropHeight / 32 * 200;
inline constexpr uint32_t kCloudFlashTime = 2000;  // ATTRIBUTEZ [Hazardz] RainCloudFlashTime
inline constexpr const char* kCloudImages = "AREA7/IMAGEZ/RAINCLOUD";
inline constexpr const char* kCloudAni = "AREA7/ANIZ/RAINCLOUD.ANI";  // one picture, asks for CLOUDHAZARDMOVE every 5 s
inline constexpr int kSlimeRate = 2000;  // ATTRIBUTEZ [Hazardz] KitchenSlimeTimePerTile, wenn das Level keine setzt
inline constexpr uint32_t kGauntletzDelay = 1200;  // GAUNTLETZ_DELAY (ToolController)
// Goober (ToolController): ansetzen, saugen, ausruhen; Kochen im Team (GOOBER_*_DELAY), Abwurf eines gekochten
// Grunts (GruntController.init: drop 1840 ms).
inline constexpr uint32_t kGooberStart = 800;
inline constexpr uint32_t kGooberFinish = 3300;
inline constexpr uint32_t kGooberIdle = 2000;
inline constexpr uint32_t kGooberCook = 5000;
inline constexpr uint32_t kDropEntrance = 1840;
// Wurmlöcher (WormholeController, GruntController.teleport): öffnen und schließen je 1000 ms, das kurze Wurmloch am
// Ziel steht 3370 ms, ein grünes öffnet sich danach neu (EPHEMERAL + OPEN + CLOSE); der Grunt landet nach 4600 ms
// (TELEPORT_SQUASH_TIME) und ist nach weiteren 1770 ms bereit.
inline constexpr uint32_t kWormholeOpen = 1000;
inline constexpr uint32_t kWormholeClose = 1000;
inline constexpr uint32_t kWormholeEphemeral = 3370;
inline constexpr uint32_t kWormholeGreenDelay = kWormholeEphemeral + kWormholeOpen + kWormholeClose;
inline constexpr uint32_t kTeleportSquash = 4600;
inline constexpr uint32_t kFinishDelay = 600;  // FINISH_DELAY (ToolController)
inline constexpr uint32_t kShovelDelays[4] = {600, 1200, 1200,
                                              800};  // SHOVEL_DIG1..3, SHOVEL_FINISH_DIG (ToolController)
inline constexpr uint32_t kSpikesHurtDelay = 1000;   // SPIKES_HURT_DELAY (TileController)
inline constexpr int kSpikesDamage = 2;              // SPIKES_DAMAGE (TileController)
inline constexpr uint32_t kCrumbleDelay = 1000;      // CRUMBLE_DELAY (TileController)
inline constexpr uint32_t kTinkleDelay = 3200;       // TINKLE_DELAY (FortController)
inline constexpr uint32_t kDestructDelay = 4460;     // Dauer von WARLORDZ/KING/DEATH.ANI
inline constexpr uint32_t kWinDelay = 4960;          // WIN_DELAY (FortController)
inline constexpr uint32_t kMegaphoneDelay = 1000;
inline constexpr uint32_t kStartSwimming = 1400;   // START_SWIMMING_DELAY (MoveController)
inline constexpr uint32_t kFinishSwimming = 1520;  // FINISH_SWIMMING_DELAY (MoveController)
inline constexpr uint32_t kFlyRate =
    500;  // FLY_RATE (MoveController), Flugzeit 20 Stufen        // MEGAPHONE_DELAY (PickupController)
inline constexpr uint32_t kFreezeDuration = 10000;   // FREEZE_DURATION (DeathController)
inline constexpr uint32_t kUnfreezeDuration = 2000;  // UNFREEZE_DURATION (DeathController)
inline constexpr uint32_t kGooDeath = 3500;          // DEATH_TIMES.GOO (DeathController)
// Eigene Werte (nicht aus einer Quelle): Warten auf einen blockierenden Grunt, KI-Takt.
inline constexpr uint32_t kWalkRetryDelay = 300;
inline constexpr int kWalkRetries = 5;
inline constexpr uint32_t kThinkDelay = 500;
inline constexpr uint32_t kAttackRetryDelay = 100;
inline constexpr uint32_t kSpyDelay = 1920;      // SPY_DELAY (ToolController)
inline constexpr uint32_t kWandDelay = 1120;     // WAND_DELAY
inline constexpr uint32_t kBrickDelay = 2400;    // BRICK_DELAY
inline constexpr uint32_t kBombDelay = 400;      // BOMB_DELAY (ToolController): anzünden, dann loslaufen
inline constexpr int kBombRunRate = 200;         // MoveController.run
inline constexpr uint32_t kTimeBombDelay = 800;  // TIMEBOMB_DELAY (ToolController)
inline constexpr uint32_t kTimeBombSlowTick = 1000,
                          kTimeBombSlow = 4000;  // SLOW_TICK, ATTRIBUTEZ [Projectile] TimeBombSlowTime
inline constexpr uint32_t kTimeBombFastTick = 200, kTimeBombFast = 1000;  // FAST_TICK, FAST_DURATION
inline constexpr uint32_t kTimeBombHidden = 2000;  // HIDDEN_DURATION: Zeitbombe unter einem Fels tickt gleich schnell
inline constexpr uint32_t kHitTick = 50;           // HIT_TICK (ProjectileController): Bumerang trifft unterwegs
inline constexpr int32_t kHitDistance = 16;        // HIT_DISTANCE (ProjectileController), Pixel
inline constexpr int kThrowArc = 60;               // Scheitelhöhe der Würfe, Pixel (draw_projectile)
inline constexpr int32_t kBoomerangLift = 10;      // Bumerang über seinem Schatten, Pixel

// Fernwaffen (Dizgruntled GruntInfo.ts range, throwDuration, attackSounds; ProjectileController.getSoundName).
// WINGZ: Tornado (Spielhilfe "Wingz"), Reichweite ATTRIBUTEZ [WINGZGRUNT] ToolAA (Dizgruntled nimmt 5), Flug
// kTornadoMsPerTile je Kachel, trifft unterwegs jeden und stößt ihn in eine zufällige Richtung.
// Bumerang-Reichweite: ATTRIBUTEZ [BOOMERANGGRUNT] ToolAA. Flugzeit Gun Hat und Nerf: [Projectile]
// GunhatProjectileTimePerTile, NerfGunProjectileTimePerTile (trotz des Namens der ganze Flug, Exe 0x4df080).
struct RangedInfo {
    const char* tool;
    int range;
    uint32_t throw_ms;   // Flugzeit unabhängig vom Abstand (Bumerang: kBoomerangMsPerTile je Kachel)
    const char* sound;   // Wurfgeräusch ohne Variante, "" = keins
    const char* impact;  // Einschlag, "" = keiner
};
inline const RangedInfo kRanged[] = {
    {"BOOMERANG", 5, 500, "GRUNTZ/SOUNDZ/BOOMERANGGRUNT/BOOMERANGZGRUNTPS", ""},
    {"GUNHAT", 6, 1500, "GRUNTZ/SOUNDZ/GUNHATGRUNT/GUNHATGRUNTA1", "GRUNTZ/SOUNDZ/GUNHATGRUNT/GUNHATGRUNTPROJIMPACT"},
    // Nerf-Einschlag nach dem Ereignis in NERFGUNGRUNT/PROJECTILEIMPACT.ANI (dessen erstes Bild dauert nur 10 ms).
    {"NERFGUN", 5, 1500, "", "GRUNTZ/SOUNDZ/NERFGUNGRUNT/NERFGUNZGRUNTP1B"},
    {"ROCK", 4, 1000, "GRUNTZ/SOUNDZ/ROCKGRUNT/ROCKZGRUNTI2", "GRUNTZ/SOUNDZ/ROCKGRUNT/ROCKZGRUNTPROJECTILE"},
    {"WELDER", 4, 1500, "GRUNTZ/SOUNDZ/WELDERGRUNT/WELDERZGRUNTA1S2",
     "GRUNTZ/SOUNDZ/WELDERGRUNT/WELDERGRUNTPROJIMPACT"},
    {"WINGZ", 4, 0, "", ""},
};
inline const RangedInfo* ranged_info(const std::string& tool) {
    for (const RangedInfo& r : kRanged)
        if (tool == r.tool) return &r;
    return nullptr;
}

// Dauer der Todesanimationen (DeathController DEATH_TIMES).
inline uint32_t death_time(const std::string& kind) {
    static const std::map<std::string, uint32_t> t = {
        {"BURN", 2260}, {"EXPLODE", 480},  {"ELECTROCUTE", 3250}, {"MELT", 600},   {"FALL", 7680},   {"GOO", kGooDeath},
        {"HOLE", 1300}, {"KAROKE", 13650}, {"SINK", 1850},        {"SQUASH", 600}, {"SHATTER", 2000}};
    const auto it = t.find(kind);
    return it == t.end() ? 2000 : it->second;
}

// Reihenfolge wie Dizgruntled data.ts DIRECTIONS (bestimmt bei Gleichstand die Wahl der Wegsuche).
struct Dir {
    int dx, dy;
};
inline const Dir kDirs[8] = {{0, -1}, {0, 1}, {1, 0}, {-1, 0}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};

inline Facing facing_of(int dx, int dy) {
    if (dx == 0 && dy < 0) return Facing::North;
    if (dx > 0 && dy < 0) return Facing::NorthEast;
    if (dx > 0 && dy == 0) return Facing::East;
    if (dx > 0 && dy > 0) return Facing::SouthEast;
    if (dx == 0 && dy > 0) return Facing::South;
    if (dx < 0 && dy > 0) return Facing::SouthWest;
    if (dx < 0 && dy == 0) return Facing::West;
    return Facing::NorthWest;
}

inline void facing_delta(Facing f, int& dx, int& dy) {
    static const int d[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
    dx = d[static_cast<int>(f)][0];
    dy = d[static_cast<int>(f)][1];
}

inline int chebyshev(TilePos a, TilePos b) {
    return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
}

inline bool starts_with(const std::string& s, const char* p) {
    return s.compare(0, std::char_traits<char>::length(p), p) == 0;
}

// Verknüpfung von Schaltern mit WWD-Rechtecken: jeder Wert ungleich 0 in move/hit/attack_rect ist
// x * 256 + y einer Kachel (Dizgruntled buildLogic.ts getLinks).
inline std::vector<TilePos> read_links(const WwdObject& o) {
    std::vector<TilePos> r;
    for (const WwdRect* rc : {&o.move_rect, &o.hit_rect, &o.attack_rect})
        for (const int32_t v : {rc->left, rc->top, rc->right, rc->bottom})
            if (v) r.push_back(TilePos{v / 256, v % 256});
    return r;
}

enum class TaskKind : uint8_t {
    FinishMove,
    FinishEntrance,
    FinishPickup,
    ToolBreak,
    ToolDig,
    FinishTool,
    Charge,
    Hurt,
    DeathDone,
    WalkRetry,
    Think,
    AttackHit,
    FinishAttack,
    FinishStruck,
    EndPowerup,
    ToyTick,
    ToyTravel,
    ToyBreak,
    FinishToy,
    Unfreeze,
    FinishUnfreeze,
    ConversionHurt,
    KnockBackDone,
    Megaphone,
    EnterWater,
    ExitWater,
    Fly,
    SpawnProjectile,
    FinishRanged,
    ProjectileImpact,
    ProjectileTick,
    LightFuse,
    StartRun,
    PlaceTimeBomb,
    TimeBombTick,
    TimeBombFast,
    TimeBombExplode,
    FinishSpy,
    FinishWand,
    FinishBrick,
    StartSuck,
    FinishSuck,
    CookGrunt,
    WormholeOpened,
    WormholeClose,
    WormholeGone,
    WormholeReopen,
    FinishTeleport,
    HazardEmit,
    HazardKill,
    HazardIdle,
    SpotCheck,
    SpotResume,
    MoverTick,
    UfoRotate,
    SlimeTick,
    BallMove,
    BallTick,
    BallGone,
    BallExplode,
    Resurrect,
    DropperTick,
    PoopSplat,
    PoopGone,
    TriggerDown,
    TriggerUp,
    TriggerLoop,
    SwitchEnable,
    Crumble,
    Tinkle,
    WinDone,
    DestructDone,
    BattleTick,
    BattleExit,
    BattleEnd,
    TimeUp,
};

struct Task {
    TaskKind kind;
    int32_t owner = 0;  // Grunt-Nummer oder Index von Auslöser/Schalter
    uint32_t gen = 0;   // veraltet, wenn ungleich der aktuellen Generation des Besitzers
    TilePos pos;
    int32_t value = 0;
};

// NOLINTNEXTLINE(clang-analyzer-optin.performance.Padding): wenige Dutzend je Level, Felder nach Sinn geordnet
struct Grunt {
    int32_t id = 0;
    int team = 0;
    int wwd_index = -1;
    std::string tool, toy, powerup, ai, color;
    TilePos tile;  // Kachel, auf der der Grunt steht (beim Laufen die Startkachel)
    TilePos move_to;
    bool moving = false;
    uint32_t move_start = 0;
    int move_rate = 600;
    bool sliding = false;  // Rutschen nach dem Handschuh statt eines Laufschritts
    int rate = 600;
    Facing facing = Facing::South;
    GruntAction action = GruntAction::Idle;
    uint32_t action_start = 0;
    int variant = 1;
    std::string death_kind, entrance_kind;
    int health = 20, stamina = 20;
    bool dying = false, removed = false, exiting = false;
    int32_t death_x = 0, death_y = 0;
    uint32_t gen = 0;  // Hauptaufgabe (Schritt, Werkzeug, Aufheben ...)
    uint32_t hurt_gen = 0;
    bool hurting = false;
    uint32_t charge_gen = 0;
    int charge_step = 0;
    uint32_t powerup_gen = 0;
    uint32_t safe_until = 0;  // Schutz nach dem Abwurf (kEntranceSafe)
    int attack_count = 0;
    // Laufauftrag
    bool walking = false;
    TilePos walk_target;
    bool walk_use_tool = false;
    bool strike_back = false;  // wehrt sich nur: schlägt aus dem Stand zu und folgt dem Gegner nicht
    int32_t enemy_id = 0;
    int walk_retries = 0;
    int alert_distance = 0;
    bool walk_use_toy = false;
    bool cast_wand = false;  // Zauberstab-Befehl: zaubert, sobald der laufende Schritt zu Ende ist
    // KI (Dizgruntled Grunt.guardPoint, FollowTask, FleeTask)
    TilePos guard;            // Startkachel, beim ObjectGuard das bewachte Objekt (minX, maxX)
    int32_t follow_id = 0;    // hat mich getroffen: zurückschlagen (Move.follow)
    int32_t provoked_id = 0;  // hat mich angegriffen: ein SmartChaser wehrt sich auch gegen ein stärkeres Werkzeug
    int32_t flee_id = 0;      // HitAndRun flieht vor diesem Grunt, bis die Ausdauer voll ist
    bool running = false;     // Bombe gezündet: rennt von run_from nach run_to und sprengt sich (MoveController.run)
    TilePos run_from, run_to;
    // Spielzeug (ToyController)
    int spell = 0;         // Zauber der Schriftrolle: 1 Frost, 2 Heilung (3 Auferstehen, 6 Rollkugeln fehlen)
    std::string play_toy;  // spielt gerade damit (Aktion Play)
    bool play_own = false, play_break = false;
    int play_distance = 0, toy_time = 0;
    uint32_t toy_gen = 0;  // Ticks und Fahrt des Spielzeugs
    bool frozen = false;   // Frostzauber (DeathController.freeze), kein Tod
    // Flügel (MoveController.startFlying): Flugzeit 20 Stufen zu 500 ms, nur über fly-Kacheln verbraucht
    int flight = 20;
    bool flying = false;
    uint32_t fly_gen = 0;
    int32_t suck_puddle = 0;  // Goober saugt diese Pfütze (ToolController.startSuck), 0 = keine
    int battle_target = -1;   // Battlez: Angreifer der KI marschieren zum Fort dieses Teams

    TilePos occupied() const { return moving ? move_to : tile; }
    bool alive() const { return !removed && !dying; }
};

struct ItemObj {
    int32_t id = 0;
    int wwd_index = -1;
    TilePos tile;
    std::string item;
    bool hidden = false;  // CoveredPowerup: liegt unter einer Kachel
    bool present = true;
    int32_t reveal_tile = 0;  // Kachel nach dem Aufdecken (smarts), 0 = umschalten
    bool help = false;        // InGameText (Hilfebuch)
    int32_t help_text = 0;
    std::string toy;         // TOYBOX: Spielzeug darin
    int spell = 0;           // Schriftrolle: Zauber
    uint32_t effect_ms = 0;  // Powerup: Dauer aus dem Level, 0 = Vorgabe
    int team = 0;            // TOYBOX: wem die Kiste gehört (ein anderes Team spielt sofort damit)
    int32_t peek = 0;        // TOYBOX: Symbol des ausspionierten Inhalts über der Kiste
};

struct TriggerObj {
    TilePos tile;
    int32_t delay = 0, duration = 0, release = 0, set_tile = 0;
    std::vector<TilePos> links;
    uint32_t gen_down = 0, gen_up = 0, gen_loop = 0;
};

struct SwitchObj {
    TilePos tile;
    bool disabled = false, pressed = false;
    int32_t item = 0;
    std::vector<TilePos> links;
    uint32_t gen_enable = 0;
};

struct CheckpointObj {
    int wwd_index = -1;
    int32_t visual = 0;  // wehende Fahne nach dem Erreichen
    TilePos tile;
    std::vector<TilePos> links;
    bool reached = false;
};

struct GiantRockObj {
    TilePos center;
    int32_t tiles[9] = {};
    std::string item;
    bool broken = false;
};

struct BrickzObj {
    TilePos tile;
    std::string value;  // Farben von unten nach oben: N, Y, R, B, K
};

struct FortObj {
    TilePos center;
    int team = 0;        // Team laut Level (smarts)
    int owner = 0;       // Battlez: wem das Fort gerade gehört (nach der Eroberung der Sieger)
    bool active = true;  // Battlez: kann noch erobert werden
    int wwd_index = -1;
};

struct LinkRef {
    bool checkpoint = false;
    size_t index = 0;
};

}  // namespace gruntz
