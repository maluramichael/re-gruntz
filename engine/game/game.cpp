// Spiellogik von Gruntz. Regeln nachgebaut nach Dizgruntled (MIT, Stand 301536c), client/src/controllers/
// (GruntController, grunt/MoveController, grunt/TileController, grunt/ToolController, grunt/DeathController,
// PickupController, SwitchController, TriggerController, FortController, BrickzController,
// GiantRockController, HiddenPickupController, CheckpointFlagController), client/src/logic/buildLogic.ts
// (WWD-Felder) und client/src/utils/Flood.ts (Wegsuche). Abweichungen und Vereinfachungen stehen in
// docs/module-game.md und an der jeweiligen Stelle.
#include "game/game.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <queue>
#include <set>
#include <stdexcept>

#include "assets/rez_archive.h"
#include "assets/world.h"
#include "game/items.h"

namespace gruntz {
namespace {

// Benannte Wahrheitswerte für Aufrufe (sauber: kein bool-Literal am Aufruf).
constexpr bool kAttackCost = true;     // charge_stamina: Kosten eines Angriffs
constexpr bool kBlockGrunts = true;    // Wegsuche: andere Gruntz versperren den Weg
constexpr bool kByExplosion = true;    // break_tile: durch eine Explosion
constexpr bool kEdgeBlast = false;     // Explosion: Rand
constexpr bool kEphemeral = true;      // Wurmloch: verschwindet nach der Dauer
constexpr bool kFastBomb = true;       // Zeitbombe: kurze Zündschnur
constexpr bool kForeignToy = false;    // play_toy: Spielzeug eines anderen
constexpr bool kIgnoreGrunts = false;  // Wegsuche: andere Gruntz stehen nicht im Weg
constexpr bool kMiddleBlast = true;    // Explosion: Mitte
constexpr bool kNoTool = false;        // Wegsuche, Befehl: ohne Werkzeug
constexpr bool kOwnToy = true;         // play_toy: eigenes Spielzeug
constexpr bool kPermanent = false;     // Wurmloch: bleibt bestehen
constexpr bool kPressed = true;        // Schalter: gedrückt
constexpr bool kReleased = false;      // Schalter: losgelassen
constexpr bool kSlowBomb = false;      // Zeitbombe: normale Zündschnur
constexpr bool kStepCost = false;      // charge_stamina: Kosten eines Schritts
constexpr bool kThrough = true;        // Wegsuche: durch Gruntz hindurch
constexpr bool kUntimed = false;       // Schalter: ohne Zeitschaltung
constexpr bool kUseTool = true;        // Wegsuche, Befehl: mit Werkzeug
constexpr bool kUseToy = true;         // Befehl: Spielzeug benutzen

// Zeiten in Millisekunden, Herkunft Dizgruntled (Datei in Klammern).
constexpr uint32_t kTeleportTime = 4600 + 1770;  // TELEPORT_SQUASH_TIME + TELEPORT_CLEANUP_TIME (GruntController)
constexpr uint32_t kPickupDelay = 1240;          // PICKUP_DELAY (PickupController)
constexpr uint32_t kHelpDelay = 1160;            // HELP_DELAY (PickupController)
// ATTRIBUTEZ [Powerupz] GhostTime, SuperSpeedTime, InvulnerabilityTime, DeathTouchTime, ReactiveArmorTime, RoidzTime.
// Ein Chip im Level kann eine eigene Dauer tragen (WWD face_dir, Dizgruntled effectTime).
constexpr uint32_t kPowerupDuration = 20000;
// ATTRIBUTEZ [Powerupz] ConversionTime: so oft kostet die Bekehrung Leben, 5 von 100 (Exe 0x45e14a), hier 1 von 20.
constexpr uint32_t kConversionTick = 500;
constexpr int kConversionDamage = 1;
// ATTRIBUTEZ [Grunt] EntranceSafeTime: Schutz nach dem Abwurf aus dem Ofen, gerechnet ab Abwurf (Startpunkt vermutet).
// Blinktakt eigene Wahl.
constexpr uint32_t kEntranceSafe = 7000;
constexpr uint32_t kSafeBlink = 150;
constexpr int kKnockBack = 150;  // ATTRIBUTEZ [Grunt] KnockBackTimePerTile
// ATTRIBUTEZ [Spellz] FreezeRadius, HealthRadius; Auferstehen ebenso (Exe-Schlüssel RessurectionRadius).
constexpr int kSpellRadius = 8;
constexpr int kSpellBallRate = 300;        // ATTRIBUTEZ [Spellz] RollingBallzSpeed
constexpr uint32_t kSpellBallTime = 5000;  // ATTRIBUTEZ [Spellz] RollingBallzTime
// ATTRIBUTEZ [Projectile] BoomerangProjectileTimePerTile 200: der ganze Kreis dauert 400 ms je Kachel Abstand.
constexpr int kBoomerangMsPerTile = 400;
// ATTRIBUTEZ [Projectile] WingzProjectileTimePerTile; dass der Wert hier wirklich je Kachel gilt, ist vermutet.
constexpr int kTornadoMsPerTile = 500;
constexpr int kHazardAniPad = 500;  // ATTRIBUTEZ [Hazardz] AniPad: Fallenfenster = Animation + AniPad (FUN_004fb8d0)
// ATTRIBUTEZ [Hazardz] ObjectDropperDelay, DroppedObjectYOffset, DroppedObjectTimePerTile (200 ms je 32 Pixel).
constexpr uint32_t kDropperDelay = 5000;
constexpr int kDropHeight = 160;
constexpr uint32_t kDropFall = kDropHeight / 32 * 200;
constexpr uint32_t kCloudFlashTime = 2000;  // ATTRIBUTEZ [Hazardz] RainCloudFlashTime
constexpr const char* kCloudImages = "AREA7/IMAGEZ/RAINCLOUD";
constexpr const char* kCloudAni = "AREA7/ANIZ/RAINCLOUD.ANI";  // one picture, asks for CLOUDHAZARDMOVE every 5 s
constexpr int kSlimeRate = 2000;            // ATTRIBUTEZ [Hazardz] KitchenSlimeTimePerTile, wenn das Level keine setzt
constexpr uint32_t kGauntletzDelay = 1200;  // GAUNTLETZ_DELAY (ToolController)
// Goober (ToolController): ansetzen, saugen, ausruhen; Kochen im Team (GOOBER_*_DELAY), Abwurf eines gekochten
// Grunts (GruntController.init: drop 1840 ms).
constexpr uint32_t kGooberStart = 800;
constexpr uint32_t kGooberFinish = 3300;
constexpr uint32_t kGooberIdle = 2000;
constexpr uint32_t kGooberCook = 5000;
constexpr uint32_t kDropEntrance = 1840;
// Wurmlöcher (WormholeController, GruntController.teleport): öffnen und schließen je 1000 ms, das kurze Wurmloch am
// Ziel steht 3370 ms, ein grünes öffnet sich danach neu (EPHEMERAL + OPEN + CLOSE); der Grunt landet nach 4600 ms
// (TELEPORT_SQUASH_TIME) und ist nach weiteren 1770 ms bereit.
constexpr uint32_t kWormholeOpen = 1000;
constexpr uint32_t kWormholeClose = 1000;
constexpr uint32_t kWormholeEphemeral = 3370;
constexpr uint32_t kWormholeGreenDelay = kWormholeEphemeral + kWormholeOpen + kWormholeClose;
constexpr uint32_t kTeleportSquash = 4600;
constexpr uint32_t kFinishDelay = 600;                         // FINISH_DELAY (ToolController)
constexpr uint32_t kShovelDelays[4] = {600, 1200, 1200, 800};  // SHOVEL_DIG1..3, SHOVEL_FINISH_DIG (ToolController)
constexpr uint32_t kSpikesHurtDelay = 1000;                    // SPIKES_HURT_DELAY (TileController)
constexpr int kSpikesDamage = 2;                               // SPIKES_DAMAGE (TileController)
constexpr uint32_t kCrumbleDelay = 1000;                       // CRUMBLE_DELAY (TileController)
constexpr uint32_t kTinkleDelay = 3200;                        // TINKLE_DELAY (FortController)
constexpr uint32_t kDestructDelay = 4460;                      // Dauer von WARLORDZ/KING/DEATH.ANI
constexpr uint32_t kWinDelay = 4960;                           // WIN_DELAY (FortController)
constexpr uint32_t kMegaphoneDelay = 1000;
constexpr uint32_t kStartSwimming = 1400;   // START_SWIMMING_DELAY (MoveController)
constexpr uint32_t kFinishSwimming = 1520;  // FINISH_SWIMMING_DELAY (MoveController)
constexpr uint32_t kFlyRate =
    500;  // FLY_RATE (MoveController), Flugzeit 20 Stufen        // MEGAPHONE_DELAY (PickupController)
constexpr uint32_t kFreezeDuration = 10000;   // FREEZE_DURATION (DeathController)
constexpr uint32_t kUnfreezeDuration = 2000;  // UNFREEZE_DURATION (DeathController)
constexpr uint32_t kGooDeath = 3500;          // DEATH_TIMES.GOO (DeathController)
// Eigene Werte (nicht aus einer Quelle): Warten auf einen blockierenden Grunt, KI-Takt.
constexpr uint32_t kWalkRetryDelay = 300;
constexpr int kWalkRetries = 5;
constexpr uint32_t kThinkDelay = 500;
constexpr uint32_t kAttackRetryDelay = 100;
constexpr uint32_t kSpyDelay = 1920;      // SPY_DELAY (ToolController)
constexpr uint32_t kWandDelay = 1120;     // WAND_DELAY
constexpr uint32_t kBrickDelay = 2400;    // BRICK_DELAY
constexpr uint32_t kBombDelay = 400;      // BOMB_DELAY (ToolController): anzünden, dann loslaufen
constexpr int kBombRunRate = 200;         // MoveController.run
constexpr uint32_t kTimeBombDelay = 800;  // TIMEBOMB_DELAY (ToolController)
constexpr uint32_t kTimeBombSlowTick = 1000,
                   kTimeBombSlow = 4000;  // SLOW_TICK, ATTRIBUTEZ [Projectile] TimeBombSlowTime
constexpr uint32_t kTimeBombFastTick = 200, kTimeBombFast = 1000;  // FAST_TICK, FAST_DURATION
constexpr uint32_t kTimeBombHidden = 2000;  // HIDDEN_DURATION: Zeitbombe unter einem Fels tickt gleich schnell
constexpr uint32_t kHitTick = 50;           // HIT_TICK (ProjectileController): Bumerang trifft unterwegs
constexpr int32_t kHitDistance = 16;        // HIT_DISTANCE (ProjectileController), Pixel
constexpr int kThrowArc = 60;               // Scheitelhöhe der Würfe, Pixel (draw_projectile)
constexpr int32_t kBoomerangLift = 10;      // Bumerang über seinem Schatten, Pixel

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
const RangedInfo kRanged[] = {
    {"BOOMERANG", 5, 500, "GRUNTZ/SOUNDZ/BOOMERANGGRUNT/BOOMERANGZGRUNTPS", ""},
    {"GUNHAT", 6, 1500, "GRUNTZ/SOUNDZ/GUNHATGRUNT/GUNHATGRUNTA1", "GRUNTZ/SOUNDZ/GUNHATGRUNT/GUNHATGRUNTPROJIMPACT"},
    // Nerf-Einschlag nach dem Ereignis in NERFGUNGRUNT/PROJECTILEIMPACT.ANI (dessen erstes Bild dauert nur 10 ms).
    {"NERFGUN", 5, 1500, "", "GRUNTZ/SOUNDZ/NERFGUNGRUNT/NERFGUNZGRUNTP1B"},
    {"ROCK", 4, 1000, "GRUNTZ/SOUNDZ/ROCKGRUNT/ROCKZGRUNTI2", "GRUNTZ/SOUNDZ/ROCKGRUNT/ROCKZGRUNTPROJECTILE"},
    {"WELDER", 4, 1500, "GRUNTZ/SOUNDZ/WELDERGRUNT/WELDERZGRUNTA1S2",
     "GRUNTZ/SOUNDZ/WELDERGRUNT/WELDERGRUNTPROJIMPACT"},
    {"WINGZ", 4, 0, "", ""},
};
const RangedInfo* ranged_info(const std::string& tool) {
    for (const RangedInfo& r : kRanged)
        if (tool == r.tool) return &r;
    return nullptr;
}

// Dauer der Todesanimationen (DeathController DEATH_TIMES).
uint32_t death_time(const std::string& kind) {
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
const Dir kDirs[8] = {{0, -1}, {0, 1}, {1, 0}, {-1, 0}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};

Facing facing_of(int dx, int dy) {
    if (dx == 0 && dy < 0) return Facing::North;
    if (dx > 0 && dy < 0) return Facing::NorthEast;
    if (dx > 0 && dy == 0) return Facing::East;
    if (dx > 0 && dy > 0) return Facing::SouthEast;
    if (dx == 0 && dy > 0) return Facing::South;
    if (dx < 0 && dy > 0) return Facing::SouthWest;
    if (dx < 0 && dy == 0) return Facing::West;
    return Facing::NorthWest;
}

void facing_delta(Facing f, int& dx, int& dy) {
    static const int d[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
    dx = d[static_cast<int>(f)][0];
    dy = d[static_cast<int>(f)][1];
}

int chebyshev(TilePos a, TilePos b) {
    return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
}

bool starts_with(const std::string& s, const char* p) {
    return s.compare(0, std::char_traits<char>::length(p), p) == 0;
}

// Verknüpfung von Schaltern mit WWD-Rechtecken: jeder Wert ungleich 0 in move/hit/attack_rect ist
// x * 256 + y einer Kachel (Dizgruntled buildLogic.ts getLinks).
std::vector<TilePos> read_links(const WwdObject& o) {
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

}  // namespace

struct Game::Impl {
    // Level
    int32_t w = 0, h = 0;
    std::vector<int32_t> tiles;
    std::shared_ptr<const TileRules> rules;  // geteilt: Schnappschüsse (Kontrollpunkt) kopieren Impl
    std::vector<int32_t> occ;                // Grunt-Nummer je Kachel, 0 = frei
    // Objekte
    std::vector<Grunt> grunts;
    // Geschosse der Fernwaffen (Dizgruntled Projectile): fliegen von from nach target, treffen beim Einschlag
    // (Bumerang auch unterwegs) jeden Grunt außer dem Werfer, der näher als 16 px ist.
    struct Projectile {
        int32_t id = 0, owner = 0;
        std::string type;
        int damage = 0;
        TilePos from, target;
        uint32_t start = 0, duration = 0;
        int dx = 0, dy = 0;  // Flugrichtung (für das Wegrutschen nach dem Nerf-Treffer)
        std::vector<int32_t> hit;
        int32_t visual = 0, shadow = 0;  // Nummern der gezeichneten Bilder (draw_projectile)
        int level = 0;                   // gezeigte Höhenstufe 1 bis 5, 0 = noch nicht gezeichnet
    };
    std::vector<Projectile> projectiles;
    int32_t next_projectile = 1;
    struct TimeBombObj {
        int32_t id = 0;
        TilePos tile;
    };
    std::vector<TimeBombObj> timebombs;  // TimeBombController
    int32_t next_timebomb = 1;
    // Grunt-Pfützen (GruntPuddleController), Erschaffungspunkte und Öfen der Teams (Team.gooCount, Team.ovens).
    struct PuddleObj {
        int32_t id = 0;
        int wwd_index = -1;  // aus dem Level, -1 = beim Tod entstanden
        TilePos tile;
        std::string color;
        bool sucking = false;
    };
    std::vector<PuddleObj> puddles;
    struct CreationPointObj {
        TilePos tile;
        int team = 0;
        int wwd_index = -1;
    };
    std::vector<CreationPointObj> creation_points;
    struct WormholeObj {
        int32_t id = 0;
        int wwd_index = -1;  // aus dem Level (Teleporter), sonst neu
        int32_t visual = 0;  // Nummer des gezeichneten Bilds (ObjectChange), 0 = WWD-Objekt
        TilePos tile, target, exit;
        bool has_exit = false;
        std::string type;  // Blue, Green, Red
        int state = 1;     // 0 öffnet, 1 offen, 2 schließt
        bool ephemeral = false;
        uint32_t duration = 0;  // offen nur so lange (0 = immer)
    };
    std::vector<WormholeObj> wormholes;
    int32_t next_wormhole = 1;
    struct WormholeTriggerObj {
        TilePos tile, enter, exit, target;
        uint32_t duration = 0;
    };
    std::vector<WormholeTriggerObj> wormhole_triggers;
    // SecretLevelTrigger (Karte 3262): je Level einer, powerup = Werkzeugnummer, damage = Pickup-Nummer eines
    // Spielzeugs (gelesen an allen 32 Leveln: Gebiet 1 Jo-Jo, Gebiet 2 Schwert ...). Ziel vermutet
    // AREA<n>/WORLDZ/LEVEL<100+n>.WWD; im Archiv liegt nur LEVEL101 (Gebiet 1), was zum Fanwissen passt, dass es
    // nur ein Geheimlevel ins Spiel geschafft hat (gooroosgruntz.info/secret_level.html).
    struct SecretLevelObj {
        TilePos tile;
        std::string tool, toy;
    };
    std::vector<SecretLevelObj> secret_levels;
    // Fallen (StaticHazardController) und Scheinwerfer (SpotLightController); visual = gezeichnetes Bild.
    struct HazardObj {
        int wwd_index = -1;
        int32_t visual = 0;
        TilePos tile;
        int32_t delay = 0, period = 0;
        bool idle = false;
    };
    std::vector<HazardObj> hazards;
    struct SpotObj {
        int wwd_index = -1;
        int32_t visual = 0;
        TilePos tile;
        int radius = 0, rate = 1000;
        bool clockwise = false;
        uint32_t action_time = 0, pause_time = 0;
        bool paused = false;
    };
    std::vector<SpotObj> spots;
    // Regenwolken und UFOs (RainCloudController, UFOController): fahren ihren Weg ab und töten unterwegs.
    struct MoverObj {
        bool ufo = false;
        int wwd_index = -1;
        int32_t visual = 0, light[2] = {0, 0};
        std::vector<TilePos> points;  // Start, dann die Punkte aus den Rechtecken
        size_t at = 0;                // fährt von points[at] zum nächsten
        int rate = 1000, delay = 0, rotate_rate = 3000;
        bool clockwise = false;
        uint32_t start = 0, rotate_start = 0;
        uint32_t flash_end = 0;  // cloud: flashes until then after a hit
        bool lit = false;        // cloud: drawn brightening instead of darkening
    };
    std::vector<MoverObj> movers;
    // Sprachauslöser (VoiceController): Kacheln im Rechteck um den Punkt (ohne ihn), einmal für einen eigenen Grunt.
    struct VoiceTriggerObj {
        TilePos tile;
        int left = 0, top = 0, right = 0, bottom = 0;
        std::string voice;  // VOICES/AREATRIGGER/<CONFUSED|SCARED|TIMING><A + variant>
        bool spoken = false;
    };
    std::vector<VoiceTriggerObj> voice_triggers;
    // Küchenschleim (SlimeController): läuft Kachel für Kachel am Rand des Rechtecks Start/Ende entlang.
    struct SlimeObj {
        int wwd_index = -1;
        int32_t visual = 0;
        TilePos lo, hi, at, next;
        int rate = kSlimeRate;
        bool clockwise = false;
        uint32_t start = 0;
        std::string dir;
    };
    std::vector<SlimeObj> slimes;
    // Rollkugeln (RollingBallController): rollen Kachel für Kachel, Pfeile lenken, zerquetschen bis 14 Pixel.
    struct BallObj {
        int wwd_index = -1;
        int32_t visual = 0;
        TilePos at, next;
        int dx = 1, dy = 0;
        int rate = 1000;
        uint32_t start = 0;
        uint32_t life = 0;  // blows up this many ms after loading (0 = never)
        bool dead = false;
        std::string dir;
    };
    std::vector<BallObj> balls;
    // Vogel und Flugzeug (ObjectDropperController) mit ihrer Fracht (PoopController).
    struct DropperObj {
        int wwd_index = -1;
        int32_t visual = 0;
        std::string dir;
        double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        uint32_t start = 0, duration = 1, cooldown = 0;
    };
    std::vector<DropperObj> droppers;
    struct PoopObj {
        int32_t id = 0, visual = 0, shadow = 0;
        TilePos tile;
        int32_t x = 0, y = 0;
        uint32_t start = 0;
        bool hit = false;
    };
    std::vector<PoopObj> poops;
    int32_t next_poop = 1;
    int goo_count[4] = {0, 0, 0, 0};  // Pfützen im Brunnen, 4 = voll
    bool cooking[4] = {};             // ein CookGrunt steht an
    bool ovens[4][Game::kOvens] = {};
    std::vector<ItemObj> items;
    std::vector<TriggerObj> triggers;
    std::vector<SwitchObj> switches;
    std::vector<CheckpointObj> checkpoints;
    std::vector<GiantRockObj> rocks;
    std::vector<BrickzObj> brickz;
    std::vector<FortObj> forts;
    std::map<int32_t, std::vector<LinkRef>> links;  // Kachelindex des Schalters -> Auslöser/Fahnen
    std::vector<TilePos> red_pyramids;
    std::set<int32_t> toob_spikes;  // Kachelindex der ToobSpikez
    std::set<int32_t> crumbling;
    // Mehrspieler (Karte 3440): Auswahl je Team. actor ist das Team des Befehls, der gerade läuft; die Spiellogik kennt
    // kein lokales Team (das steht nur in Game und dient der Anzeige).
    std::vector<int32_t> selection[4];
    int actor = 0;
    std::vector<int32_t>& sel() { return selection[actor]; }
    void unselect(int32_t id) {
        for (std::vector<int32_t>& v : selection) v.erase(std::remove(v.begin(), v.end(), id), v.end());
    }
    // Spielt ein Mensch dieses Team? Spielregel, auf allen Rechnern gleich.
    bool human(int team) const {
        if (!battle || !battle_started) return team == 0;
        return team >= 0 && team < 4 && bt[team].in_game && bt[team].difficulty < 0;
    }
    bool commandable(int32_t id, int team) const {
        const Grunt* g = find_grunt(id);
        return g && g->team == team && g->alive() && !g->exiting;
    }
    bool own_pad(TilePos p, int team) const {
        for (const CreationPointObj& c : creation_points)
            if (c.tile == p && c.team == team) return true;
        return false;
    }
    std::vector<GameCommand> commands;  // Befehle der Spieler (Speichern, Karte 3262)
    int32_t next_item_id = 1;
    // Zeit und Aufgaben
    uint32_t now = 0;
    uint32_t acc = 0;
    uint64_t seq = 0;
    std::multimap<std::pair<uint32_t, uint64_t>, Task> tasks;
    uint32_t rng = 0x1999u;
    // Ausgaben
    std::vector<TileChange> tile_changes;
    std::vector<ObjectChange> object_changes;
    std::vector<GameEvent> events;
    GameState state = GameState::Running;
    bool exit_started = false;
    int coins = 0;
    std::string letters;
    // Endstatistik (Karte 3456), hier in Impl, damit Kontrollpunkt und Spielstand sie mitführen.
    int found_tools = 0, found_toys = 0, found_powerups = 0, survivors = 0;
    std::set<int32_t> secret_switch_tiles;  // Schalter, die einen TileSecretTrigger auslösen
    bool has_secret_switch = false, has_secret_teleporter = false;
    bool found_secret_switch = false, found_secret_teleporter = false;
    bool destructing = false;  // Destruct gedrückt: verloren erst, wenn der König gesprungen ist
    // Grunt-Maschine je Team (TeamController): Megaphon-Gegenstände in Reihenfolge, 3 Reihen zu 4 Plätzen
    // (Werkzeuge, Spielzeuge, Rest).
    std::multimap<int32_t, std::string> megaphone_items;
    bool easy = false;  // Easy Mode (Gruntz.exe +0x118 in Questz)
    bool warpstone_lost = false;
    std::string slots[4][12];
    uint32_t slot_time[4][12] =
        {};  // Levelzeit, zu der der Gegenstand in den Platz kam (Seitenleiste lässt ihn fallen)
    // Archivwissen
    // Alle WAV-Pfade der Archive, nach dem Laden unveränderlich und deshalb geteilt wie rules: tausende Zeichenketten
    // je Schnappschuss kosteten sonst fast die ganze Zeit und den ganzen Speicher einer Kopie.
    std::shared_ptr<const std::set<std::string>> wav_paths = std::make_shared<std::set<std::string>>();
    std::map<std::string, std::string> item_images;
    size_t missing = 0;

    // ---- Grundlagen ----
    bool valid(TilePos p) const { return p.x >= 0 && p.y >= 0 && p.x < w && p.y < h; }
    int32_t index(TilePos p) const { return p.y * w + p.x; }
    int32_t tile_at(TilePos p) const { return valid(p) ? tiles[size_t(index(p))] : -1; }
    uint64_t traits_at(TilePos p) const { return valid(p) ? rules->traits(tile_at(p)) : 0; }
    bool has(TilePos p, uint64_t t) const { return (traits_at(p) & t) != 0; }

    int32_t next_grunt_id() const {
        int32_t n = 0;
        for (const Grunt& g : grunts) n = std::max(n, g.id);
        return n + 1;
    }
    Grunt* find_grunt(int32_t id) {
        for (Grunt& g : grunts)
            if (g.id == id && !g.removed) return &g;
        return nullptr;
    }
    const Grunt* find_grunt(int32_t id) const { return const_cast<Impl*>(this)->find_grunt(id); }
    Grunt* grunt_on(TilePos p) {
        if (!valid(p)) return nullptr;
        const int32_t id = occ[size_t(index(p))];
        return id ? find_grunt(id) : nullptr;
    }

    uint32_t random(uint32_t n) {
        // Lineare Kongruenz (Numerical Recipes), deterministisch je Ablauf.
        rng = rng * 1664525u + 1013904223u;
        return n ? (rng >> 8) % n : 0;
    }

    void schedule(uint32_t delay, const Task& t) { tasks.emplace(std::make_pair(now + delay, seq++), t); }
    void schedule_grunt(Grunt& g, uint32_t delay, TaskKind kind, TilePos pos = {}, int32_t value = 0) {
        const Task t{kind, g.id, g.gen, pos, value};
        schedule(delay, t);
    }

    // ---- Ereignisse ----
    GameEvent& push_event(GameEventKind kind, int32_t x, int32_t y, int32_t grunt_id = 0) {
        GameEvent e;
        e.kind = kind;
        e.time_ms = now;
        e.x = x;
        e.y = y;
        e.grunt_id = grunt_id;
        events.push_back(e);
        return events.back();
    }
    // Ton nur, wenn die Datei existiert (sonst zählt missing).
    bool wav_ok(const std::string& path) {
        if (wav_paths->count(path)) return true;
        ++missing;
        return false;
    }
    void sound(const std::string& base, int32_t x, int32_t y, const std::vector<const char*>& variants = {}) {
        std::string path = base;
        if (!variants.empty()) path += variants[random(uint32_t(variants.size()))];
        path += ".WAV";
        if (!wav_ok(path)) return;
        push_event(GameEventKind::Sound, x, y).sound = path;
    }
    void voice(const Grunt& g, const std::string& base, const std::vector<const char*>& variants) {
        std::string path = base;
        if (!variants.empty()) path += variants[random(uint32_t(variants.size()))];
        path += ".WAV";
        if (!wav_ok(path)) return;
        int32_t x = 0, y = 0;
        position(g, x, y);
        push_event(GameEventKind::Voice, x, y, g.id).sound = path;
    }
    void voice(const Grunt& g, const VoiceSet& v) { voice(g, v.prefix, v.variants); }
    void private_since(size_t first, int team) {
        for (size_t i = first; i < events.size(); ++i) events[i].only_team = team;
    }
    // Antwort auf einen Befehl: nur der Befehlende hört sie (der Zufall wird auf allen Rechnern gezogen).
    void reply(const Grunt& g, const VoiceSet& v) {
        const size_t first = events.size();
        voice(g, v);
        private_since(first, actor);
    }
    // ATTRIBUTEZ [GruntPercent] G8 (item): beim Werkzeugeinsatz spricht der Grunt nur jedes zweite Mal
    // (Bombe und Flügel immer, Exe 0x51b291).
    void item_voice(const Grunt& g, const std::string& base, const std::vector<const char*>& variants) {
        if (random(100) < 50) voice(g, base, variants);
    }
    void item_voice(const Grunt& g, const VoiceSet& v) { item_voice(g, v.prefix, v.variants); }
    void animate(const std::string& animation, const std::string& images, TilePos p, const std::string& snd = "",
                 bool on_top = false) {
        const int32_t x = tile_center(p.x), y = tile_center(p.y);
        GameEvent& e = push_event(GameEventKind::Animation, x, y);
        e.animation = animation;
        e.images = images;
        e.on_top = on_top;
        if (!snd.empty()) sound(snd, x, y);
    }

    // ---- Kacheln ----
    void set_tile(TilePos p, int32_t t) {
        if (!valid(p)) return;
        tiles[size_t(index(p))] = t;
        tile_changes.push_back(TileChange{p.x, p.y, t});
    }
    // Dizgruntled Registry.toggleTile: Gegenkachel nach TileToggles oder next, Animation und Ton nur mit Animation.
    void toggle_tile(TilePos p, int32_t next = 0) {
        if (!valid(p)) return;
        TileToggleEffect fx;
        const int32_t cur = tile_at(p);
        const int32_t t = rules->toggled(cur, &fx);
        if (!fx.animation.empty()) animate(fx.animation, fx.images, p, fx.sound);
        if (!next && t == cur) return;
        set_tile(p, next ? next : t);
    }
    // Dizgruntled TileController.updateTile: Grunt auf der Kachel prüft den Tod.
    void update_tile(TilePos p) {
        if (Grunt* g = grunt_on(p)) check_tile_death(*g);
        // GruntPuddleController.checkTile: auf Wand, Wasser, Tod oder Loch verschwindet die Pfütze.
        for (size_t i = 0; i < puddles.size(); ++i)
            if (puddles[i].tile == p && (traits_at(p) & (kTraitSolid | kTraitWater | kTraitDeath | kTraitHole))) {
                remove_puddle(i);
                break;
            }
    }
    PuddleObj* puddle_at(TilePos p) {
        for (PuddleObj& d : puddles)
            if (d.tile == p) return &d;
        return nullptr;
    }
    // GruntPuddleController.canPlacePuddle
    bool can_place_puddle(TilePos p) const {
        for (const PuddleObj& d : puddles)
            if (d.tile == p) return false;
        return valid(p) && !(traits_at(p) & (kTraitSolid | kTraitWater | kTraitDeath | kTraitHole));
    }
    void spawn_puddle(TilePos p, const std::string& color) {
        if (!can_place_puddle(p)) return;
        sound("GRUNTZ/SOUNDZ/NORMALGRUNT/GRUNTPUDDLE", tile_center(p.x), tile_center(p.y));
        PuddleObj d;
        d.id = next_item_id++;
        d.tile = p;
        d.color = color;
        puddles.push_back(d);
        ObjectChange c;
        c.kind = ObjectChange::Kind::Added;
        c.item_id = d.id;
        c.x = tile_center(p.x);
        c.y = tile_center(p.y);
        c.item = "GRUNTPUDDLE";
        c.image_set = "GRUNTZ/IMAGEZ/GRUNTPUDDLE";
        c.ani = "GRUNTZ/ANIZ/GRUNTPUDDLE/GRUNTPUDDLE2.ANI";
        c.color = color;
        object_changes.push_back(c);
    }
    void remove_puddle(size_t i) {
        const PuddleObj d = puddles[i];
        puddles.erase(puddles.begin() + std::ptrdiff_t(i));
        ObjectChange c;
        c.kind = ObjectChange::Kind::Removed;
        c.wwd_index = d.wwd_index;
        c.item_id = d.id;
        c.x = tile_center(d.tile.x);
        c.y = tile_center(d.tile.y);
        c.item = "GRUNTPUDDLE";
        object_changes.push_back(c);
    }

    // ---- Bewegung (MoveController) ----
    bool can_move_between(TilePos from, TilePos to) const {
        const int dx = to.x - from.x, dy = to.y - from.y;
        if (dx != 0 && dy != 0) {
            // Diagonale nur, wenn beide Nachbarn keine Wand (solid) sind; nogo (Hügelrand, Wasserkante) erlaubt.
            if (has(TilePos{from.x, from.y + dy}, kTraitSolid) || has(TilePos{from.x + dx, from.y}, kTraitSolid))
                return false;
        }
        return true;
    }
    // Kachel, über die die Feder springt (MoveController.isSpringable: Tod, Wasser, Loch, Stacheln, kein Grunt).
    bool springable(TilePos p) const {
        if (!valid(p) || occ[size_t(index(p))]) return false;
        return has(p, kTraitDeath | kTraitWater | kTraitHole | kTraitPain);
    }
    // Gruntz.exe: Wingz sperrt nichts, was in der Flugmaske 0xD02 steht (Wasser samt Rand, Tod, Loch, Stacheln).
    static bool flies_over(const Grunt& g, uint64_t tr) {
        return g.tool == "WINGZ" && g.flight > 0 && (tr & kTraitFly);
    }
    bool can_move_to(const Grunt& g, TilePos from, TilePos to) const {
        if (!valid(to)) return false;
        const int dist = chebyshev(from, to);
        if (dist == 2 && g.tool == "SPRING") {
            const TilePos mid{(from.x + to.x) / 2, (from.y + to.y) / 2};
            if ((to.x - from.x) % 2 || (to.y - from.y) % 2 || !springable(mid)) return false;
        } else if (dist != 1 || !can_move_between(from, to)) {
            return false;
        }
        const uint64_t tr = traits_at(to);
        if ((tr & (kTraitNogo | kTraitSolid)) && !flies_over(g, tr)) return false;
        if ((tr & kTraitWater) && !is_water_tool(g.tool)) return false;
        const int32_t o = occ[size_t(index(to))];
        return o == 0 || o == g.id;
    }
    // Gruntz.exe FUN_0045f1e0 (Karte 3537): Weg einer Achse nach t ms eines Schritts über d Pixel. Gezeigt wird die
    // Lage (Start + s +- 0,5) abgeschnitten, s = d * t / TimePerTile; +0,5 nach rechts/unten, -0,5 nach links/oben.
    static int32_t walk_offset(int32_t d, int64_t t, int rate) {
        if (d == 0 || t <= 0) return 0;
        const int64_t mag = std::abs(d), twice = 2 * mag * t + rate;
        const int64_t px = std::min<int64_t>(mag, d > 0 ? twice / (2 * rate) : (twice + 2 * rate - 1) / (2 * rate));
        return int32_t(d > 0 ? px : -px);
    }
    // Der Schritt endet im ersten 10-ms-Schritt, in dem beide Achsen die Mitte zeigen. Den Überhang verwirft das
    // Original; es rechnet je Bild, die Engine je Schritt.
    static uint32_t walk_duration(TilePos from, TilePos to, int rate) {
        const int32_t dx = tile_center(to.x) - tile_center(from.x), dy = tile_center(to.y) - tile_center(from.y);
        uint32_t t = kStepMs;
        while (walk_offset(dx, t, rate) != dx || walk_offset(dy, t, rate) != dy) t += kStepMs;
        return t;
    }
    void position(const Grunt& g, int32_t& x, int32_t& y) const {
        if (g.dying) {
            x = g.death_x;
            y = g.death_y;
            return;
        }
        x = tile_center(g.tile.x);
        y = tile_center(g.tile.y);
        if (g.moving && g.move_rate > 0) {
            const int64_t t = int64_t(now) - g.move_start;
            const int32_t dx = tile_center(g.move_to.x) - x, dy = tile_center(g.move_to.y) - y;
            if (g.sliding) {
                const int64_t slid = std::min<int64_t>(t, g.move_rate);
                x += int32_t(dx * slid / g.move_rate);
                y += int32_t(dy * slid / g.move_rate);
            } else {
                x += walk_offset(dx, t, g.move_rate);
                y += walk_offset(dy, t, g.move_rate);
            }
        }
    }
    static void face(Grunt& g, TilePos to) {
        const int dx = to.x - g.tile.x, dy = to.y - g.tile.y;
        if (dx || dy) g.facing = facing_of(dx > 0 ? 1 : dx < 0 ? -1 : 0, dy > 0 ? 1 : dy < 0 ? -1 : 0);
    }
    void set_action(Grunt& g, GruntAction a, int variant = 1) const {
        g.action = a;
        g.variant = variant;
        g.action_start = now;
    }
    void exit_tile(Grunt& g) {
        for (SwitchObj& s : switches)
            if (s.tile == g.tile) release_switch(s);
        if (valid(g.tile) && occ[size_t(index(g.tile))] == g.id) occ[size_t(index(g.tile))] = 0;
    }
    void enter_tile(Grunt& g, TilePos to, bool share = false) {
        if (Grunt* other = grunt_on(to))
            if (other->id != g.id && !share) squash(*other);
        occ[size_t(index(to))] = g.id;
    }
    // Dizgruntled MoveController.move: nur Nachbarkacheln, keine Prüfung der Kachel (Pfeile schieben auch in Wände).
    bool move(Grunt& g, TilePos to, bool forced = false) {
        const int dist = chebyshev(g.tile, to);
        if (g.exiting || !valid(to) || (dist != 1 && (dist != 2 || g.tool != "SPRING"))) return false;
        face(g, to);
        exit_tile(g);
        if (!g.alive()) return true;  // Loslassen eines Schalters hat die eigene Kachel umgeschaltet (z. B. Brücke)
        // Erzwungener Schritt auf Pfeil oder Kreuzung: beide teilen sich die Kachel, gequetscht wird erst am Ende der
        // Kette (Gruntz.exe FUN_0044c040, Kachelmerkmal 0x80).
        Facing f{};
        enter_tile(g, to,
                   forced && (TileRules::is_intersection(tile_at(to)) || TileRules::arrow_direction(tile_at(to), f)));
        const bool continuing = g.action == GruntAction::Walk;
        g.moving = true;
        g.sliding = false;
        g.move_to = to;
        g.move_start = now;
        g.move_rate = g.powerup == "SUPERSPEED" ? g.rate / 2 : g.rate;
        if (!continuing) set_action(g, GruntAction::Walk);
        schedule_grunt(g, walk_duration(g.tile, to, g.move_rate), TaskKind::FinishMove, to);
        int32_t x = 0, y = 0;
        position(g, x, y);
        push_event(GameEventKind::Step, x, y, g.id);
        return true;
    }
    void finish_move(Grunt& g) {
        g.tile = g.move_to;
        g.moving = false;
        check_idle(g);
    }

    // ---- Wegsuche (Dizgruntled Flood.ts, als A* von der Startkachel) ----
    // Kosten wie Dizgruntled math.ts getWalkDistance: gerade 1000, diagonal 1001; unter gleich teuren Wegen der, der
    // dem Ziel (Luftlinie) am nächsten bleibt, wie die Wege des Originals (Karte 3521).
    // Gesperrt: nogo, solid, Wasser (ohne Schwimmwerkzeug). Tod, Loch und Stacheln sperren und verteuern nur den Weg
    // der KI: Eigene Gruntz laufen im Original geradewegs hinein (Aufnahmen von 14, 25, 28 und 32, Karte 3521; wie
    // Flood.ts getFloodAllow). Pfeile kosten den Spieler 20 Kacheln Aufschlag (nicht am Original geprüft).
    // Stehende Gegner ohne Auftrag sperren (Flood.isValidPoint), mit block_grunts jeder andere Grunt.
    // through: Brechbares zählt als Weg, mit Aufschlag (nur für breaker).
    bool passable(const Grunt& g, TilePos p, bool block_grunts, int32_t& extra, bool through = false) const {
        extra = 0;
        if (!valid(p)) return false;
        const uint64_t tr = traits_at(p);
        if (through && (tr & kTraitBreak) && !gold_against_gauntletz(g, p)) {
            extra = 5000;
            return true;
        }
        const bool flies = flies_over(g, tr);
        if ((tr & (kTraitNogo | kTraitSolid)) && !flies) return false;
        if ((tr & kTraitWater) && !is_water_tool(g.tool)) return false;
        if ((tr & (kTraitDeath | kTraitHole)) && !flies && !human(g.team)) return false;
        if (tr & (kTraitPain | kTraitArrow)) {
            if (!human(g.team)) return false;
            if (tr & kTraitArrow) extra = 20000;
        }
        const int32_t o = occ[size_t(index(p))];
        if (o && o != g.id) {
            if (block_grunts) return false;
            const Grunt* other = find_grunt(o);
            if (other && other->team != g.team && !other->walking) return false;
        }
        return true;
    }
    // Spielhilfe "Gauntletz Gruntz" und "Timebomberz": sie brechen sich durch, was zwischen ihnen und dem Gegner steht.
    static bool breaker(const Grunt& g) {
        return (g.ai == "Gauntletz" && g.tool == "GAUNTLETZ") || (g.ai == "TimeBomb" && g.tool == "TIMEBOMB");
    }
    // Ein Goldziegel obenauf hält dem Handschuh stand: kein Weg für ihn.
    bool gold_against_gauntletz(const Grunt& g, TilePos p) const {
        if (g.tool != "GAUNTLETZ") return false;
        for (const BrickzObj& b : brickz)
            if (b.tile == p) return !b.value.empty() && b.value.back() == 'Y';
        return false;
    }
    bool goal_adjacent(const Grunt& g, TilePos target, bool use_tool) const {
        int32_t extra = 0;
        return use_tool || !passable(g, target, kIgnoreGrunts, extra);
    }
    // Weg ab der nächsten Kachel. found = false, wenn es keinen gibt. Ist from schon Ziel, ist der Weg leer.
    std::vector<TilePos> plan(const Grunt& g, TilePos from, TilePos target, bool use_tool, bool block_grunts,
                              bool& found, bool through = false) const {
        found = false;
        std::vector<TilePos> path;
        if (!valid(from) || !valid(target)) return path;
        const bool adjacent = goal_adjacent(g, target, use_tool);
        auto is_goal = [&](TilePos p) { return adjacent ? chebyshev(p, target) == 1 : p == target; };
        if (is_goal(from)) {
            found = true;
            return path;
        }
        const size_t n = size_t(w) * size_t(h);
        std::vector<int32_t> best(n, INT32_MAX);
        std::vector<int32_t> parent(n, -1);
        // Gleichstand: Summe der Quadrate der Luftlinien zum Ziel über alle Kacheln des Wegs. Wege gleicher Kosten
        // haben gleich viele Schritte, der mit der kleineren Summe nähert sich früher.
        std::vector<int32_t> off(n, 0);
        auto heuristic = [&](TilePos p) {
            const int dx = std::abs(p.x - target.x), dy = std::abs(p.y - target.y);
            int d = std::min(dx, dy), s = std::max(dx, dy) - d;
            if (adjacent && d + s > 0) {  // Ziel ist eine Nachbarkachel: einen Schritt weniger
                if (s > 0)
                    --s;
                else
                    --d;
            }
            return d * 1001 + s * 1000;
        };
        struct Open {
            int32_t f, off;
            uint64_t order;
            int32_t idx;
            bool operator<(const Open& o) const {
                if (f != o.f) return f > o.f;
                return off != o.off ? off > o.off : order > o.order;
            }
        };
        std::priority_queue<Open> open;
        uint64_t order = 0;
        const int32_t start = index(from);
        best[size_t(start)] = 0;
        open.push(Open{heuristic(from), 0, order++, start});
        int32_t goal = -1;
        while (!open.empty()) {
            const Open cur = open.top();
            open.pop();
            const TilePos p{cur.idx % w, cur.idx / w};
            const int32_t gcost = best[size_t(cur.idx)];
            if (cur.f > gcost + heuristic(p) || cur.off > off[size_t(cur.idx)]) continue;  // veralteter Eintrag
            if (is_goal(p)) {
                goal = cur.idx;
                break;
            }
            for (const Dir& d : kDirs) {
                TilePos q{p.x + d.dx, p.y + d.dy};
                int32_t extra = 0;
                int32_t step = (d.dx && d.dy) ? 1001 : 1000;
                if (g.tool == "SPRING" && springable(q)) {
                    // Flood.ts mit spring: über die Kachel auf die übernächste springen
                    q = TilePos{p.x + 2 * d.dx, p.y + 2 * d.dy};
                    step *= 2;
                    if (!passable(g, q, block_grunts, extra, through)) continue;
                } else {
                    if (!passable(g, q, block_grunts, extra, through)) continue;
                    if (!can_move_between(p, q)) continue;
                }
                const int32_t cost = gcost + step + extra;
                const size_t qi = size_t(index(q));
                const int ex = q.x - target.x, ey = q.y - target.y;
                const int32_t aside = off[size_t(cur.idx)] + ex * ex + ey * ey;
                if (cost > best[qi] || (cost == best[qi] && aside >= off[qi])) continue;
                best[qi] = cost;
                off[qi] = aside;
                parent[qi] = cur.idx;
                open.push(Open{cost + heuristic(q), aside, order++, int32_t(qi)});
            }
        }
        if (goal < 0) return path;
        found = true;
        for (int32_t i = goal; i != start; i = parent[size_t(i)]) path.push_back(TilePos{i % w, i / w});
        std::reverse(path.begin(), path.end());
        return path;
    }

    // Wer noch ankommt oder gerade aus dem Ofen abgeworfen wurde, ist im Kampf unverwundbar.
    bool untouchable(const Grunt& g) const { return g.action == GruntAction::Entrance || now < g.safe_until; }

    // ---- Ablauf eines Grunts (GruntController.checkIdle) ----
    static bool busy(const Grunt& g) {
        return g.moving || g.dying || g.exiting ||
               (g.action != GruntAction::Idle && g.action != GruntAction::AttackIdle);
    }
    void set_idle(Grunt& g) {
        if (g.action != GruntAction::Idle) set_action(g, GruntAction::Idle);
    }
    void check_idle(Grunt& g) {
        // Mitten im Schritt nichts Neues beginnen: ein zweiter Schritt ließe die erste Zielkachel belegt (Think und
        // FinishRanged eines fliehenden HitAndRun). FinishMove ruft check_idle selbst.
        if (!g.alive() || g.exiting || g.moving) return;
        if (check_tile(g)) return;
        if (g.health <= 0) {
            goo(g);
            return;
        }
        if (g.running) {
            run_step(g);
            return;
        }
        if (g.cast_wand) {
            g.cast_wand = false;
            if (g.tool == "WAND" && use_tool_on(g, g.tile)) return;
        }
        if (g.flee_id && continue_flee(g)) return;
        if (g.walking && continue_walk(g)) return;
        if (g.follow_id) {
            Grunt* f = find_grunt(g.follow_id);
            g.follow_id = 0;
            if (f && chase(g, *f)) return;
        }
        if (!g.ai.empty() && ai_think(g)) return;
        set_idle(g);
    }
    // Neue Hauptaufgabe ohne laufende: alte geplante Aufgaben (Warten, Denken) verwerfen.
    void restart(Grunt& g) {
        ++g.gen;
        check_idle(g);
    }

    // Spielhilfe "Bombz" und "Bomberz": der eigene Bomben-Grunt zündet auf den Befehl hin, ein Bomber sobald er
    // jemanden spürt, beide dort, wo sie stehen. Andere Gegnertypen mit Bombe zünden erst neben dem Ziel.
    bool lights_at_once(const Grunt& g) const {
        return g.tool == "BOMB" && (g.ai == "Bomber" || (human(g.team) && g.ai.empty()));
    }
    bool continue_walk(Grunt& g) {
        TilePos target = g.walk_target;
        bool use_tool = g.walk_use_tool;
        if (g.enemy_id) {
            Grunt* e = find_grunt(g.enemy_id);
            // Geister sind keine Bedrohung (AttackController.posesThreat, bei jedem Schritt neu geprüft).
            // Auch ein inzwischen bekehrter Gegner (jetzt im eigenen Team) wird nicht weiter angegriffen.
            if (!e || !e->alive() || e->powerup == "GHOST" || e->team == g.team) {
                g.walking = false;
                g.enemy_id = 0;
                return false;
            }
            target = e->occupied();
            // AIController.onWalk
            if ((g.ai == "Defender" || g.ai == "ObjectGuard") && chebyshev(g.guard, target) > alert_distance(g) + 2) {
                g.walking = false;
                g.enemy_id = 0;
                return g.ai == "Defender" ? walk_to(g, g.guard) : guard_object(g);
            }
            // Spielhilfe "Enemy Gruntz": Dumb Chaser, Smart Chaser und Hit & Runner lassen ab, wenn sie den Gegner
            // nicht mehr spüren. Ein Smart Chaser jagt kein stärkeres Werkzeug, wehrt sich aber aus seiner Reichweite,
            // wenn er angegriffen wurde. Ein Post Guard verlässt seinen Platz unter keinen Umständen.
            const bool reach = chebyshev(g.tile, target) == 1 || can_use_ranged(g, target);
            const bool chaser = g.ai == "DumbChaser" || g.ai == "SmartChaser" || g.ai == "HitAndRun";
            // strike_back: nach dem ersten Angriff (engaged) oder nach einem Treffer läuft ein eigener Grunt nicht mehr
            // nach, er greift nur an, was in Reichweite steht (Gruntz.exe FUN_0045b5c0).
            if ((chaser && !poses_threat(g, *e)) || (!reach && (g.ai == "PostGuard" || g.strike_back)) ||
                (g.ai == "SmartChaser" && is_weaker(g, *e) && (g.provoked_id != e->id || !reach))) {
                g.walking = false;
                g.enemy_id = 0;
                g.provoked_id = 0;
                return false;
            }
            // Nach dem Legen erst weg von der Zeitbombe (ai_think), dann weiter.
            if (g.ai == "TimeBomb" && time_bomb_near(g)) {
                g.walking = false;
                g.enemy_id = 0;
                return false;
            }
            // Spielhilfe "Toyz": wer ein Spielzeug übergibt, geht dafür neben den Gegner, statt zu schießen oder die
            // Bombe zu zünden (Dizgruntled AttackController.engage schießt zuerst).
            if (g.walk_use_toy && !g.toy.empty() && g.toy != "SCROLL") {
                if (chebyshev(g.tile, target) == 1) return use_toy(g, *e);
            } else {
                if (lights_at_once(g) && use_tool_on(g, target)) {
                    g.walking = false;
                    return true;
                }
                if (use_ranged(g, target, e)) return true;
                if (chebyshev(g.tile, target) == 1) {
                    if (g.tool == "BOMB" || g.tool == "TIMEBOMB") return use_tool_on(g, target);
                    return start_attack(g, *e);
                }
            }
            use_tool = true;  // neben den Gegner
        } else {
            if (g.tile == target) {
                g.walking = false;
                return false;
            }
            if (g.ai == "Defender" && find_enemy(g)) return true;  // AIController.onWalk: unterwegs Gegner suchen
            if (g.walk_use_toy && !g.toy.empty() && chebyshev(g.tile, target) == 1) {
                g.walking = false;
                return drop_toybox(g, target);
            }
            if (use_tool && (lights_at_once(g) ? use_tool_on(g, target) : use_ranged(g, target, nullptr))) {
                g.walking = false;
                return true;
            }
            if (use_tool && !g.tool.empty() && chebyshev(g.tile, target) == 1) {
                // Ohne Ausdauer wartet er neben einem passenden Ziel, bis der Balken weg ist, statt hinzulaufen: bei
                // einem Loch wäre das sein Tod (Karte 3757, Hilfe "Stamina": er muss warten, bis er wieder kann).
                if (g.stamina < 20 && tool_fits(g, target)) {
                    face(g, target);
                    set_idle(g);
                    schedule_grunt(g, kAttackRetryDelay, TaskKind::WalkRetry);
                    return true;
                }
                if (use_tool_on(g, target)) {
                    g.walking = false;
                    return true;
                }
                g.walk_use_tool = use_tool = false;  // Werkzeug passt nicht: hinlaufen (ToolController.useTool false)
            }
        }
        bool found = false;
        std::vector<TilePos> path = plan(g, g.tile, target, use_tool, kIgnoreGrunts, found);
        if (!found && g.enemy_id && breaker(g)) return break_through(g, target);
        if (!found || path.empty()) {
            g.walking = false;
            face(g, target);
            return false;
        }
        if (can_move_to(g, g.tile, path[0])) {
            g.walk_retries = 0;
            return move(g, path[0]);
        }
        path = plan(g, g.tile, target, use_tool, kBlockGrunts, found);
        if (found && !path.empty() && can_move_to(g, g.tile, path[0])) {
            g.walk_retries = 0;
            return move(g, path[0]);
        }
        face(g, path.empty() ? target : path[0]);
        if (g.walk_retries < kWalkRetries) {
            ++g.walk_retries;
            set_idle(g);
            schedule_grunt(g, kWalkRetryDelay, TaskKind::WalkRetry);
            return true;
        }
        g.walking = false;
        return false;
    }

    // Kein freier Weg zum Gegner: dem Weg durch das Brechbare folgen. Steht es vor ihm, bricht der Handschuh es auf;
    // der Zeitbomber legt die Bombe zu seinen Füßen und geht zurück (wo er sie legt, ist vermutet).
    bool break_through(Grunt& g, TilePos target) {
        bool found = false;
        const std::vector<TilePos> path = plan(g, g.tile, target, kUseTool, kIgnoreGrunts, found, kThrough);
        if (found && !path.empty()) {
            const TilePos next = path[0];
            if (!has(next, kTraitBreak)) {
                if (can_move_to(g, g.tile, next) && move(g, next)) return true;
            } else if (g.stamina < 20) {
                face(g, next);
                if (g.action != GruntAction::AttackIdle) set_action(g, GruntAction::AttackIdle);
                schedule_grunt(g, kAttackRetryDelay, TaskKind::WalkRetry);
                return true;
            } else if (use_tool_on(g, g.tool == "TIMEBOMB" ? g.tile : next)) {
                return true;
            }
        }
        g.walking = false;
        return false;
    }
    bool time_bomb_near(const Grunt& g) const {
        for (const TimeBombObj& b : timebombs)
            if (chebyshev(b.tile, g.tile) <= 1) return true;
        return false;
    }

    // ---- Kachel unter dem Grunt (TileController.checkTile, checkTileDeath) ----
    bool check_tile(Grunt& g) {
        // Gruntz.exe: der Gegenstand greift, sobald das Bild genau auf ihm steht (FUN_004759C0), und der Lauf prüft die
        // Ankunft vor dem Bewegen (FUN_0045F1E0), betritt die Kachel also erst einen Durchlauf später. Dass die Kachel
        // nach dem Aufheben doch noch bröckelt, ist vermutet.
        const ItemObj* found = item_for(g, g.tile);
        if (check_tile_death(g, found && !found->help)) {
            // Tipps (Teleporterz): Liegt der Auslöser unter einem Loch, löst ihn auch ein Grunt aus, der hineinfällt
            // (Level 17 und 32; vermutet, dass das Original ihn vor dem Tod prüft).
            if (traits_at(g.tile) & kTraitHole) fire_wormhole_trigger(g, g.tile);
            return true;
        }
        const TilePos p = g.tile;
        if (ItemObj* it = item_for(g, p)) {
            if (it->help)
                pickup_help(g, *it);
            else
                pickup(g, *it);
            return true;
        }
        for (SwitchObj& s : switches)
            if (s.tile == p) press_switch(s, &g);
        if (!g.alive()) return true;
        if (check_wormholes(g, p)) return true;
        if (human(g.team))
            for (VoiceTriggerObj& v : voice_triggers) {
                const int dx = p.x - v.tile.x, dy = p.y - v.tile.y;
                if (v.spoken || (dx == 0 && dy == 0) || dx < -v.left || dx > v.right || dy < -v.top || dy > v.bottom)
                    continue;
                v.spoken = true;
                voice(g, v.voice, {});
            }
        if (battle) {
            if (try_conquer(g, p)) return true;
        } else {
            for (const FortObj& f : forts)
                if (chebyshev(f.center, p) <= 1 && starts_with(g.tool, "WARPSTONE")) {
                    win(g);
                    return true;
                }
        }
        Facing dir = g.facing;
        const bool cross = TileRules::is_intersection(tile_at(p));
        if (cross || TileRules::arrow_direction(tile_at(p), dir)) {
            int dx = 0, dy = 0;
            facing_delta(dir, dx, dy);
            const TilePos to{p.x + dx, p.y + dy};
            // Anders als ein Pfeil drückt die Kreuzung niemanden in eine Wand (vermutet).
            if (cross && (!valid(to) || has(to, kTraitSolid | kTraitNogo))) return false;
            g.walking = false;
            const bool forced = true;
            if (valid(to)) return move(g, to, forced);
        }
        return false;
    }

    // Was der Grunt auf p aufhebt. In Questz nimmt der Gegner nur Spielzeugkisten (Gruntz.exe FUN_004996E0 und
    // FUN_004985D0, Art 0x55), in Battlez jeder
    // außer bei Hilfebüchern (Computerspieler dort nicht untersucht). Der Warpstein-Träger nimmt kein Werkzeug, sonst
    // wäre der Stein weg (Spielhilfe: er kann ihn nur tragen; dass er darüber läuft, ist vermutet).
    ItemObj* item_for(const Grunt& g, TilePos p) {
        for (ItemObj& it : items) {
            if (!it.present || it.hidden || it.tile != p) continue;
            if (it.item != "TOYBOX" && (it.help || !battle) && !human(g.team)) continue;
            if (starts_with(g.tool, "WARPSTONE") && item_type(it.item) == ItemType::Tool) continue;
            return &it;
        }
        return nullptr;
    }
    // picking: der Grunt hebt hier gerade auf, die Kachel bröckelt erst danach.
    bool check_tile_death(Grunt& g, bool picking = false) {
        if (!g.alive() || g.exiting) return false;
        const TilePos p = g.occupied();
        const uint64_t tr = traits_at(p);
        if ((tr & kTraitCrumble) && !crumbling.count(index(p))) {
            crumbling.insert(index(p));
            const Task t{TaskKind::Crumble, 0, 0, p, 0};
            schedule(kCrumbleDelay + (picking ? kPickupDelay : 0), t);
        }
        // Spielhilfe "Toob Spikez": der Reifen platzt, sonst sind sie harmlos. Dizgruntled nimmt auch Wingz (vermutet,
        // dass nicht).
        if (starts_with(g.tool, "TOOB") && toob_spikes.count(index(p))) lose_tool(g);
        if (tr & kTraitPain) {
            if (!g.hurting) hurt(g, 0);
            if (starts_with(g.tool, "TOOB") || g.tool == "SPRING") lose_tool(g);  // TileController.loseToob/loseSpring
        } else if (g.hurting) {
            g.hurting = false;
            ++g.hurt_gen;
        }
        if ((tr & (kTraitSolid | kTraitNogo)) && !flies_over(g, tr)) {
            explode(g);
            return true;
        }
        if (g.tool == "WINGZ" && g.flight > 0) {
            // TileController: Flügel über fly-Kacheln fliegen statt zu sterben, sonst landen.
            if (tr & kTraitFly)
                start_flying(g);
            else
                stop_flying(g);
            if (g.flying) return false;
        }
        int32_t x = 0, y = 0;
        position(g, x, y);
        if (tr & kTraitHole) {
            set_death(g, "HOLE");
            voice(g, "VOICES/DEATHZ/HOLE", {"A", "B", "C", "D"});
            sound("GRUNTZ/SOUNDZ/DEATHZ/DEATHZHOLEZ1", x, y, {"A", "B"});
            return true;
        }
        if (tr & kTraitWater) {
            if (g.tool == "TOOB") {
                // MoveController.startSwimming: 1400 ms einsteigen, dann TOOBWATER (Schritt 1000 ms).
                sound("GRUNTZ/SOUNDZ/TOOBGRUNT/TOOBZGRUNTUI1B", x, y);
                set_action(g, GruntAction::UseItem);
                schedule_grunt(g, kStartSwimming, TaskKind::EnterWater);
                return true;
            }
            if (!is_water_tool(g.tool)) {
                set_death(g, "SINK");
                sound("GRUNTZ/SOUNDZ/DEATHZ/DEATHZSINK1", x, y, {"A", "B", "C"});
                return true;
            }
        } else if (g.tool == "TOOBWATER") {
            // MoveController.endSwimming: 1520 ms aussteigen, dann wieder TOOB.
            sound("GRUNTZ/SOUNDZ/TOOBGRUNT/TOOBZGRUNTUI1B", x, y);
            set_action(g, GruntAction::UseItem);
            schedule_grunt(g, kFinishSwimming, TaskKind::ExitWater);
            return true;
        }
        if (tr & kTraitDeath) {
            const std::string kind = rules->area_info().death;
            set_death(g, kind);
            // Dizgruntled spielt hier immer DEATHZSINK1; der Ton zur Todesart ist vermutet.
            if (kind == "SINK")
                sound("GRUNTZ/SOUNDZ/DEATHZ/DEATHZSINK1", x, y, {"A", "B", "C"});
            else
                sound("GRUNTZ/SOUNDZ/DEATHZ/DEATHZ" + kind + "1A", x, y);
            return true;
        }
        return false;
    }

    void lose_tool(Grunt& g) {
        const std::string t = g.tool == "TOOBWATER" ? "TOOB" : g.tool;
        animate("GRUNTZ/ANIZ/" + t + "GRUNT/LOSEITEM", "GRUNTZ/IMAGEZ/" + t + "GRUNT/LOSEITEM", g.tile,
                "GRUNTZ/SOUNDZ/" + t + "GRUNT/LOSEITEM");
        g.tool.clear();
        g.rate = 600;
    }
    void start_flying(Grunt& g) {
        if (g.flying) return;
        g.flying = true;
        schedule(kFlyRate, Task{TaskKind::Fly, g.id, ++g.fly_gen, {}, 0});
    }
    static void stop_flying(Grunt& g) {
        if (!g.flying) return;
        g.flying = false;
        ++g.fly_gen;
    }
    void hurt(Grunt& g, int count) {
        g.hurting = true;
        // Gruntz.exe FUN_0045D0E0: auch Unverwundbare verschonen die Stacheln.
        const bool can_hurt = g.tool != "GRAVITYBOOTZ" && g.tool != "WINGZ" && g.powerup != "INVULNERABILITY";
        if (can_hurt) g.health = std::max(0, g.health - (easy ? kSpikesDamage / 2 : kSpikesDamage));
        if (g.health == 0) {
            g.hurting = false;
            goo(g);
            return;
        }
        if (can_hurt && count % 3 == 0) voice(g, voices_spikez());
        const Task t{TaskKind::Hurt, g.id, ++g.hurt_gen, {}, count + 1};
        schedule(kSpikesHurtDelay, t);
    }

    // ---- Spielzeug (Dizgruntled ToyController) ----
    // Gegner neben dem Grunt bekommt das Spielzeug und spielt, der Geber ist es los.
    bool use_toy(Grunt& giver, Grunt& target) {
        if (giver.toy.empty() || giver.toy == "SCROLL" || !target.alive()) return false;  // Spielhilfe "Scrollz"
        const std::string toy = giver.toy;
        const int spell = giver.spell;
        face(giver, target.tile);
        giver.toy.clear();
        giver.spell = 0;
        giver.walking = false;
        target.walking = false;
        target.enemy_id = 0;
        interrupt(target);
        play_toy(target, toy, spell, kForeignToy);
        check_idle(giver);
        return true;
    }
    // Kein Gegner am Ziel: Spielzeugkiste auf die Nachbarkachel legen (GruntController.checkToy legt sie auf die
    // Zielkachel, auf der der Grunt dann steht; hier von nebenan, damit er sie nicht gleich wieder aufhebt).
    // Freie Kachel für eine Kiste. Verdeckte Gegenstände zählen hier nicht, sonst verriete sie der Mauszeiger.
    bool box_fits(const Grunt& g, TilePos p) const {
        int32_t extra = 0;
        if (!passable(g, p, kBlockGrunts, extra) || (traits_at(p) & (kTraitDeath | kTraitHole | kTraitWater)))
            return false;
        for (const ItemObj& it : items)
            if (it.present && !it.hidden && it.tile == p) return false;
        return true;
    }
    bool drop_toybox(Grunt& g, TilePos p) {
        if (g.toy == "SCROLL") return false;  // Spielhilfe "Scrollz": nicht weitergeben, nicht ablegen
        if (!box_fits(g, p) || hidden_item_at(p)) return false;
        face(g, p);
        ItemObj& box = add_item(p, "TOYBOX", g.team);
        box.toy = g.toy;
        box.spell = g.spell;
        g.toy.clear();
        g.spell = 0;
        return false;  // kein Auftrag mehr: Leerlauf
    }
    void play_toy(Grunt& g, const std::string& toy, int spell, bool own) {
        const ToyInfo* info = toy_info(toy);
        if (!info) return;
        set_action(g, GruntAction::Play, info->rate ? 3 : 1);
        g.play_toy = toy;
        g.play_own = own;
        g.play_break = false;
        g.play_distance = 1;
        g.toy_time = 20;
        g.spell = spell;
        const uint32_t tg = ++g.toy_gen;
        if (info->rate) travel_toy(g);
        if (!own || toy == "SCROLL") {
            const uint32_t tick = uint32_t(info->duration / 20);
            schedule(tick, Task{TaskKind::ToyTick, g.id, tg, {}, int32_t(tick)});
            schedule(uint32_t(info->duration), Task{TaskKind::ToyBreak, g.id, tg, {}, 0});
        }
    }
    // Fahrendes Spielzeug: nach tiles Kacheln (oder vor einem Hindernis) zufällig eine freie Nachbarkachel.
    void travel_toy(Grunt& g) {
        if (g.action != GruntAction::Play || g.play_break) return;
        const ToyInfo* info = toy_info(g.play_toy);
        const TilePos prev = g.tile;
        if (g.moving) {
            g.tile = g.move_to;
            g.moving = false;
        }
        if (check_tile_death(g)) return;
        int next_distance = g.play_distance - 1;
        bool have = false;
        TilePos target;
        if (next_distance > 0 && prev != g.tile) {
            const TilePos ahead{g.tile.x + (g.tile.x - prev.x), g.tile.y + (g.tile.y - prev.y)};
            if (can_move_to(g, g.tile, ahead)) {
                target = ahead;
                have = true;
            }
        }
        if (!have) {
            next_distance = info->tiles;
            static const Dir kAdjacent[] = {{1, -1}, {-1, -1}, {1, 1}, {-1, 1}, {0, -1}, {1, 0}, {0, 1}, {-1, 0}};
            std::vector<TilePos> options;
            for (const Dir& d : kAdjacent) {
                const TilePos q{g.tile.x + d.dx, g.tile.y + d.dy};
                if (can_move_to(g, g.tile, q)) options.push_back(q);
            }
            if (options.empty()) {
                break_toy(g);
                return;
            }
            target = options[random(uint32_t(options.size()))];
        }
        face(g, target);
        exit_tile(g);
        if (!g.alive()) return;
        enter_tile(g, target);
        g.moving = true;
        g.sliding = false;
        g.move_to = target;
        g.move_start = now;
        g.move_rate = info->rate;
        g.play_distance = next_distance;
        // Die Fahrt läuft im Original durch dieselbe Bewegung wie das Laufen (FUN_00451ad0, dann FUN_0045f1e0).
        schedule(walk_duration(g.tile, target, info->rate), Task{TaskKind::ToyTravel, g.id, g.toy_gen, {}, 0});
    }
    void break_toy(Grunt& g) {
        if (g.action != GruntAction::Play || g.play_break) return;
        const ToyInfo* info = toy_info(g.play_toy);
        if (g.moving) {  // fertig fahren: auf der Zielkachel abstellen
            g.tile = g.move_to;
            g.moving = false;
        }
        ++g.toy_gen;
        if (g.play_toy == "SCROLL") cast_spell(g, g.spell);
        g.play_break = true;
        set_action(g, GruntAction::Play, 2);
        schedule(uint32_t(info ? info->break_duration : 2080), Task{TaskKind::FinishToy, g.id, g.toy_gen, {}, 0});
    }
    // Gruntz.exe: nach dem Spielen legt FUN_0044DC20 das gemerkte Werkzeug neu an, Wingz dabei mit voller Flugzeit.
    static void refill_wings(Grunt& g) {
        if (g.tool == "WINGZ") g.flight = 20;
    }
    void finish_toy(Grunt& g) {
        if (g.play_own && g.play_toy == "SCROLL") g.toy.clear();
        g.play_toy.clear();
        g.play_break = false;
        g.play_own = false;
        refill_wings(g);
        set_idle(g);
        check_idle(g);
    }
    // Eigenes Spiel abbrechen (neuer Befehl, GruntController.canWalk erlaubt das bei eigenem Spielzeug).
    void stop_toy(Grunt& g) {
        ++g.toy_gen;
        if (g.moving) {
            g.tile = g.move_to;
            g.moving = false;
        }
        g.play_toy.clear();
        g.play_own = g.play_break = false;
        refill_wings(g);
        set_idle(g);
    }
    // ToyController.castSpell: Quadrat von kSpellRadius Kacheln um den Grunt, Blitz GAME/ANIZ/FLASH.
    // Battlez: Stab und Rolle wirken einen zufälligen der sechs Zauber (Spielhilfe "Spellz"); 4 ist Random Toyz, 5
    // Teleport.
    void cast_spell(Grunt& caster, int spell) {
        if (battle) spell = 1 + int(random(6));
        animate("GAME/ANIZ/FLASH", "GAME/IMAGEZ/LIGHTING/FLASH", caster.tile);
        if (spell == 3)
            resurrect(caster);
        else if (spell == 6)
            spell_balls(caster.tile);
        for (Grunt& o : grunts) {
            if (o.id == caster.id || !o.alive() || chebyshev(o.tile, caster.tile) > kSpellRadius) continue;
            if (spell == 1)
                freeze(o);
            else if (spell == 2)
                o.health = 20;
            else if (spell == 4)
                play_toy(o, random_toy(), 0, false);
            else if (spell == 5)
                teleport_random(o);
            else
                continue;
            animate("GAME/ANIZ/FLASH", "GAME/IMAGEZ/LIGHTING/FLASH", o.tile);
        }
    }
    // Random Toyz: irgendein Spielzeug außer der Rolle (sie würde zaubern).
    std::string random_toy() {
        std::string toy;
        do toy = toy_from_index(23 + int32_t(random(10)));
        while (toy.empty() || toy == "SCROLL");
        return toy;
    }
    // Teleport: der Grunt landet auf einer zufälligen freien, ungefährlichen Kachel der Karte (Spielhilfe "Teleport
    // Spellz").
    void teleport_random(Grunt& g) {
        constexpr uint64_t kBad = kTraitNogo | kTraitSolid | kTraitWater | kTraitDeath | kTraitHole | kTraitPain |
                                  kTraitArrow | kTraitSwitch | kTraitHill;
        for (int i = 0; i < 400; ++i) {
            const TilePos p{int(random(uint32_t(w))), int(random(uint32_t(h)))};
            if (occ[size_t(index(p))] || (traits_at(p) & kBad)) continue;
            teleport(g, p);
            return;
        }
    }
    // ToyController.castResurrect: jede Grunt-Pfütze im Umkreis wird ein Grunt des Zaubernden (5 Lebenspunkte). Der
    // Grunt entsteht erst im nächsten Schritt: der Aufrufer hält noch einen Verweis in grunts.
    void resurrect(const Grunt& caster) {
        for (size_t i = puddles.size(); i-- > 0;) {
            const PuddleObj d = puddles[i];
            if (d.sucking || chebyshev(d.tile, caster.tile) > kSpellRadius || occ[size_t(index(d.tile))]) continue;
            remove_puddle(i);
            animate("GAME/ANIZ/FLASH", "GAME/IMAGEZ/LIGHTING/FLASH", d.tile);
            schedule(Game::kStepMs, Task{TaskKind::Resurrect, caster.team, 0, d.tile, 0});
        }
    }
    void spawn_resurrected(int team, TilePos p) {
        if (occ[size_t(index(p))]) return;
        Grunt g;
        g.id = next_grunt_id();
        g.team = team;
        g.color = team_color_name(team);
        g.tile = g.guard = p;
        g.rate = tool_info(g.tool).rate;
        g.health = 5;
        occ[size_t(index(p))] = g.id;
        grunts.push_back(g);
        set_idle(grunts.back());
    }
    // ToyController.castRollingBalls: vier Kugeln vom Zaubernden weg, kSpellBallRate je Kachel, nach kSpellBallTime
    // platzen sie.
    void spell_balls(TilePos from) {
        static const struct {
            int dx, dy;
            const char* dir;
        } kWays[] = {{0, -1, "NORTH"}, {1, 0, "EAST"}, {0, 1, "SOUTH"}, {-1, 0, "WEST"}};
        for (const auto& way : kWays) {
            BallObj b;
            b.at = TilePos{from.x + way.dx, from.y + way.dy};
            if (!valid(b.at) || has(b.at, kTraitSolid | kTraitNogo)) continue;
            b.dx = way.dx;
            b.dy = way.dy;
            b.dir = way.dir;
            b.rate = kSpellBallRate;
            b.start = now;
            b.next = TilePos{b.at.x + b.dx, b.at.y + b.dy};
            balls.push_back(b);
            const size_t i = balls.size() - 1;
            ball_visual(balls[i], "", area_dir() + "/IMAGEZ/ROLLINGBALL/" + way.dir);
            animate("GAME/ANIZ/FLASH", "GAME/IMAGEZ/LIGHTING/FLASH", b.at);
            ball_tick(i);
            schedule(uint32_t(b.rate), Task{TaskKind::BallMove, int32_t(i), 0, {}, 0});
            schedule(kSpellBallTime, Task{TaskKind::BallExplode, int32_t(i), 0, {}, 0});
        }
    }
    // DeathController.freeze: 10000 ms starr (Death FREEZE, aber kein Tod), dann 2000 ms UNFREEZE.
    void freeze(Grunt& g) {
        if (g.action == GruntAction::Death) return;
        interrupt(g);
        ++g.toy_gen;
        if (g.moving) {
            g.tile = g.move_to;
            g.moving = false;
        }
        g.walking = false;
        g.frozen = true;
        g.play_toy.clear();
        g.death_kind = "FREEZE";
        set_action(g, GruntAction::Death);
        schedule_grunt(g, kFreezeDuration, TaskKind::Unfreeze);
    }

    // ---- Tod (DeathController) ----
    void interrupt(Grunt& g) {
        ++g.gen;
        // ToolController.cancelSuck: die Pfütze ist wieder frei.
        if (g.suck_puddle) {
            for (PuddleObj& d : puddles)
                if (d.id == g.suck_puddle) d.sucking = false;
            g.suck_puddle = 0;
        }
    }
    void set_death(Grunt& g, const std::string& kind, uint32_t duration = 0) {
        if (g.dying || g.removed) return;
        // Spielhilfe: geht der Warpstein verloren, ist die Mission gescheitert (check_lost nach der Todesanimation).
        if (!battle && g.team == 0 && starts_with(g.tool, "WARPSTONE")) warpstone_lost = true;
        if (g.ai == "ToolThief" && !g.tool.empty() && valid(g.tile)) add_item(g.tile, g.tool);
        position(g, g.death_x, g.death_y);
        interrupt(g);
        if (valid(g.tile) && occ[size_t(index(g.tile))] == g.id) occ[size_t(index(g.tile))] = 0;
        if (g.moving && occ[size_t(index(g.move_to))] == g.id) occ[size_t(index(g.move_to))] = 0;
        const bool standing = !g.moving;  // beim Laufen ist die alte Kachel schon losgelassen (exit_tile)
        g.moving = false;
        g.walking = false;
        g.hurting = false;
        g.dying = true;
        g.death_kind = kind == "DEATH" ? "" : kind;
        set_action(g, GruntAction::Death);
        unselect(g.id);
        // Wer tot ist, steht nicht mehr auf dem Schalter: Halte- und Mehrfachschalter gehen hoch. Die Level rechnen
        // damit (Gegner starten auf gedrückten Halteschaltern, Level 8: erst sein Tod dreht den Doppelpfeil).
        if (standing)
            for (SwitchObj& s : switches)
                if (s.tile == g.tile) release_switch(s);
        push_event(GameEventKind::Death, g.death_x, g.death_y, g.id).detail = kind;
        const Task t{TaskKind::DeathDone, g.id, g.gen, {}, 0};
        schedule(duration ? duration : death_time(kind), t);
    }
    void explode(Grunt& g) {
        if (g.dying) return;
        int32_t x = 0, y = 0;
        position(g, x, y);
        set_death(g, "EXPLODE");
        sound("GRUNTZ/SOUNDZ/DEATHZ/DEATHZEXPLODE1A", x, y);
        voice(g, "VOICES/DEATHZ/EXPLODE", {"A", "B", "C", "D", "E", "F"});
    }
    void squash(Grunt& g) {
        if (g.dying) return;
        int32_t x = 0, y = 0;
        position(g, x, y);
        set_death(g, "SQUASH");
        sound("GRUNTZ/SOUNDZ/DEATHZ/DEATHZSQUASH1A", x, y);
    }
    // Lebenspunkte 0: Todesanimation des Werkzeugs (GruntPose.death_kind leer = DEATH.ANI).
    void goo(Grunt& g) {
        if (g.dying) return;
        if (g.tool == "BOMB") {  // DeathController.goo: mit Bombe explodiert der Grunt
            explode_bomb(g);
            return;
        }
        int32_t x = 0, y = 0;
        position(g, x, y);
        voice(g, voices_goo_death());
        sound("GRUNTZ/SOUNDZ/NORMALGRUNT/NORMALGRUNTD1A", x, y);
        const ToolInfo& info = tool_info(g.tool);
        set_death(g, "DEATH", info.death_duration ? uint32_t(info.death_duration) : kGooDeath);
    }
    void death_done(Grunt& g) {
        // DeathController.spawnPuddle: nach dem Glibber-Tod bleibt eine Pfütze, außer mit Schweißgerät oder
        // Schwerkraftstiefeln (noPuddle).
        if (g.death_kind.empty() && g.tool != "WELDER" && g.tool != "GRAVITYBOOTZ" && g.action == GruntAction::Death)
            spawn_puddle(gruntz::tile_at(g.death_x, g.death_y), g.color);
        g.removed = true;
        g.dying = false;
        check_lost();
    }
    void check_lost() {
        if (state != GameState::Running || exit_started || destructing) return;
        if (battle) {
            battle_check_no_grunts();
            return;
        }
        if (!warpstone_lost)
            for (const Grunt& g : grunts)
                if (g.team == 0 && (!g.removed)) return;
        state = GameState::Lost;
        push_event(GameEventKind::Lost, 0, 0);
    }

    // ---- Aufheben (PickupController) ----
    static std::string pickup_animation_name(const std::string& item) {
        if (item == "MEGAPHONEZ") return "MEGAPHONE";
        if (starts_with(item, "WARPSTONEZ")) return "WARPSTONE";
        if (starts_with(item, "SECRET") && item.size() == 7) return item.substr(6);
        return item;
    }
    void remove_item(ItemObj& it) {
        remove_visual(it.peek);
        it.present = false;
        ObjectChange c;
        c.kind = ObjectChange::Kind::Removed;
        c.wwd_index = it.wwd_index;
        c.item_id = it.id;
        c.x = tile_center(it.tile.x);
        c.y = tile_center(it.tile.y);
        c.item = it.item;
        object_changes.push_back(c);
    }
    void pickup(Grunt& g, ItemObj& it) {
        interrupt(g);
        remove_item(it);
        if (it.item == "TOYBOX" && it.team != g.team && !it.toy.empty()) {
            // PickupController: Kiste eines anderen Teams -> der Grunt spielt sofort damit.
            g.walking = false;
            play_toy(g, it.toy, it.spell, kForeignToy);
            return;
        }
        const ItemType type = item_type(it.item);
        // Spielhilfe "Completing a Questz Level": gefundene Werkzeuge, Spielzeuge und Powerups. Was aus der
        // Grunt-Maschine kommt (ohne Gegenstandsnummer), ist nicht gefunden (vermutet).
        if (g.team == 0 && it.id) {
            if (type == ItemType::Tool)
                ++found_tools;
            else if (type == ItemType::Toy)
                ++found_toys;
            else if (type == ItemType::Powerup)
                ++found_powerups;
        }
        if (battle && g.team >= 0 && g.team < 4) {
            if (type == ItemType::Tool)
                ++bt[g.team].tools;
            else if (type == ItemType::Toy)
                ++bt[g.team].toys;
            else if (type == ItemType::Powerup)
                ++bt[g.team].powerups;
            else if (type == ItemType::Curse)
                apply_curse(g, it.item);
        }
        switch (type) {
            case ItemType::Tool:
                g.tool = it.item;
                g.rate = tool_info(it.item).rate;
                g.walk_use_tool = false;
                if (it.item == "WINGZ") g.flight = 20;
                if (it.spell) g.spell = it.spell;  // PickupController: spell geht an den Grunt
                break;
            case ItemType::Toy:
                g.toy = it.item;
                if (it.spell) g.spell = it.spell;
                break;
            case ItemType::Powerup: {
                g.powerup = it.item;
                if (it.item == "DEATHTOUCH") g.rate = 800;
                ++g.powerup_gen;
                // Die Bekehrung hat keine Vorgabedauer, sie zehrt bis zum Tod. Dass eine Dauer am Chip (Battlez-Karten)
                // auch sie beendet, ist vermutet.
                const bool conversion = it.item == "CONVERSION";
                if (conversion) {
                    g.rate = tool_info(g.tool).rate;  // ein abgelöstes DEATHTOUCH endet sonst nie
                    schedule(kConversionTick, Task{TaskKind::ConversionHurt, g.id, g.powerup_gen, {}, 0});
                }
                if (!conversion || it.effect_ms)
                    schedule(it.effect_ms ? it.effect_ms : kPowerupDuration,
                             Task{TaskKind::EndPowerup, g.id, g.powerup_gen, {}, 0});
                break;
            }
            case ItemType::Utility:
                if (it.item == "TOYBOX" && !it.toy.empty()) {
                    g.toy = it.toy;
                    g.spell = it.spell;
                } else if (it.item == "STOPWATCH") {
                    add_time(easy ? 2 * kStopwatchMs : kStopwatchMs);  // FUN_0044DC20
                } else if (it.item == "MEGAPHONEZ" && human(g.team)) {
                    schedule(kMegaphoneDelay, Task{TaskKind::Megaphone, g.team, 0, {}, 0});
                } else if (it.item == "HEALTH1")
                    g.health = std::min(20, g.health + 5);
                else if (it.item == "HEALTH2")
                    g.health = std::min(20, g.health + 10);
                else if (it.item == "HEALTH3")
                    g.health = 20;
                break;
            case ItemType::Reward:
                if (g.team == 0) {
                    if (it.item == "COIN")
                        ++coins;
                    else if (starts_with(it.item, "SECRET"))
                        letters += it.item.substr(6);
                }
                break;
            default:
                break;
        }
        set_action(g, GruntAction::Item);
        const int32_t x = tile_center(g.tile.x), y = tile_center(g.tile.y);
        GameEvent& e = push_event(GameEventKind::Pickup, x, y, g.id);
        e.detail = it.item;
        e.animation = "GRUNTZ/ANIZ/PICKUPS/" + pickup_animation_name(it.item);
        e.images = "GRUNTZ/IMAGEZ/PICKUPS";
        sound(type == ItemType::Powerup || starts_with(it.item, "SECRET") ? "GAME/SOUNDZ/POWERUP"
                                                                          : "GAME/SOUNDZ/TREASURE",
              x, y);
        if (it.item == "MEGAPHONEZ") {
            const std::string next = next_megaphone_item();
            if (!next.empty()) voice(g, "VOICES/MEGAPHONEZ/" + pickup_voice_name(next) + "PHONEZ", {"A", "B"});
        } else if (item_type(it.item) != ItemType::Reward || it.item == "COIN") {
            voice(g, "VOICES/PICKUPZ/" + pickup_voice_name(it.item) + "PICKUP", {"A", "B"});
        }
        schedule_grunt(g, kPickupDelay, TaskKind::FinishPickup);
    }
    // Gruntz.exe FUN_004D5400: unter Kachel und Fels zählt nur ein Megaphon (powerup 0x32), die Reste in points
    // anderer Gegenstände nicht. Gegenstand = points, Reihenfolge = score.
    void add_megaphone_item(const WwdObject& o) {
        if (pickup_item(o.powerup) == "MEGAPHONEZ" && !pickup_item(o.points).empty())
            megaphone_items.emplace(o.score, pickup_item(o.points));
    }

    // TeamController.megaphone: nächster Gegenstand der Liste kommt in die erste freie Zeile seiner Art.
    std::string next_megaphone_item() const {
        return megaphone_items.empty() ? std::string() : megaphone_items.begin()->second;
    }
    void megaphone(int team) {
        if (megaphone_items.empty() || team < 0 || team > 3) return;
        const std::string item = megaphone_items.begin()->second;
        megaphone_items.erase(megaphone_items.begin());
        const ItemType type = item_type(item);
        const int row = type == ItemType::Tool ? 0 : type == ItemType::Toy ? 1 : 2;
        for (int s = 0; s < 4; ++s)
            if (slots[team][row * 4 + s].empty()) {
                slots[team][row * 4 + s] = item;
                slot_time[team][row * 4 + s] = now;
                return;
            }
    }
    void pickup_help(Grunt& g, ItemObj& it) {
        interrupt(g);
        remove_item(it);
        set_action(g, GruntAction::Item);
        GameEvent& e = push_event(GameEventKind::Help, tile_center(g.tile.x), tile_center(g.tile.y), g.id);
        e.detail = std::to_string(it.help_text);
        e.animation = "GRUNTZ/ANIZ/PICKUPS/HELPBOX";
        e.images = "GRUNTZ/IMAGEZ/PICKUPS";
        e.only_team = g.team;
        voice(g, "VOICES/PICKUPZ/HELPBOOKPICKUPA", {});
        schedule_grunt(g, kHelpDelay, TaskKind::FinishPickup);
    }
    void finish_pickup(Grunt& g) {
        if (starts_with(g.tool, "WARPSTONE") && g.action == GruntAction::Item)
            sound("GAME/SOUNDZ/WARPSTONEFLY", tile_center(g.tile.x), tile_center(g.tile.y));
        set_idle(g);
        check_idle(g);
    }
    // team gilt nur für Spielzeugkisten (Besitzer und Farbe), spell für die Farbe von Stab und Rolle.
    ItemObj& add_item(TilePos p, const std::string& item, int team = 0, int spell = 0) {
        ItemObj it;
        it.id = next_item_id++;
        it.tile = p;
        it.item = item;
        it.team = team;
        it.spell = spell;
        items.push_back(it);
        show_item(it);
        return items.back();
    }
    // Die Spielzeugkiste hat eigene Bilder außerhalb der Symbole und trägt die Farbe ihres Teams (Spielhilfe "Toy
    // Boxez").
    void show_item(const ItemObj& it) {
        ObjectChange c;
        c.kind = ObjectChange::Kind::Added;
        c.item_id = it.id;
        c.x = tile_center(it.tile.x);
        c.y = tile_center(it.tile.y);
        c.item = it.item;
        const auto img = item_images.find(it.item);
        if (it.item == "TOYBOX") {
            c.image_set = "GAME/IMAGEZ/TOYBOX";
            c.color = team_color_name(it.team);
        } else if (img != item_images.end()) {
            c.image_set = img->second;
            if (!battle && (it.item == "WAND" || it.item == "SCROLL")) c.color = spell_color_name(it.spell);
        } else {
            ++missing;
        }
        object_changes.push_back(c);
    }
    // HiddenPickupController.reveal: Gegenstand erscheint, Kachel wird umgeschaltet (oder auf reveal_tile gesetzt).
    void reveal(ItemObj& it) {
        if (!it.hidden || !it.present) return;
        it.present = false;
        const TilePos p = it.tile;
        const std::string item =
            it.item == "WARPSTONE" ? "WARPSTONEZ1" : it.item;  // ohne Levelnummer: Stufe 1 (vermutet)
        const int32_t next = it.reveal_tile;
        if (item == "TIMEBOMB") spawn_time_bomb(p, kFastBomb);
        if (!item.empty() && item != "TIMEBOMB") {
            const std::string toy = it.toy;
            const int team = it.team, spell = it.spell;
            const uint32_t effect = it.effect_ms;
            ItemObj& added = add_item(p, item, team, spell);  // it kann danach ungültig sein (Vektor wächst)
            added.toy = toy;
            added.effect_ms = effect;
        }
        toggle_tile(p, next);
        update_tile(p);
    }
    ItemObj* hidden_item_at(TilePos p) {
        for (ItemObj& it : items)
            if (it.hidden && it.present && it.tile == p) return &it;
        return nullptr;
    }

    // ---- Werkzeuge (ToolController) ----
    // Werkzeug im Kampf (ToolController.getTool): Bekehrung kämpft als HAREKRISHNA, Todesberührung als REAPER.
    static std::string combat_tool(const Grunt& g) {
        if (g.powerup == "CONVERSION") return "HAREKRISHNA";
        if (g.powerup == "DEATHTOUCH") return "REAPER";
        return g.tool;
    }
    void charge_stamina(Grunt& g, bool attack) {
        const ToolInfo& info = tool_info(combat_tool(g));
        if (info.recharge == 0 || g.powerup == "ROIDZ") return;
        g.stamina = 0;
        const int total = attack || info.item_recharge == 0 ? info.recharge : info.item_recharge;
        g.charge_step = std::max(1, (total + 10) / 20);
        const Task t{TaskKind::Charge, g.id, ++g.charge_gen, {}, 0};
        schedule(uint32_t(g.charge_step), t);
    }
    // Passt das Werkzeug auf die Kachel? Nur die Werkzeuge mit einer Bedingung; use_tool_on und der Mauszeiger
    // (can_act) fragen hier. Ändert nichts.
    bool tool_fits(const Grunt& g, TilePos p) {
        const uint64_t tr = traits_at(p);
        if (g.tool == "GAUNTLETZ") return (tr & kTraitBreak) != 0;
        if (g.tool == "SHOVEL") return (tr & kTraitDig) != 0;
        if (g.tool == "TIMEBOMB") return !(tr & (kTraitSolid | kTraitNogo | kTraitWater | kTraitHole));
        if (g.tool == "BRICK") {
            // ToolController.useBrick: nur auf Ziegelboden, höchstens 3 Ziegel, nicht unter sich selbst
            if (!(tr & kTraitBrickz) || p == g.tile) return false;
            const BrickzObj* b = brickz_at(p);
            return !b || b->value.size() < 3;
        }
        if (g.tool == "GOOBER") {
            // ToolController.useGoober: nur auf eine Pfütze, die noch niemand aussaugt.
            const PuddleObj* d = puddle_at(p);
            return d && !d->sucking;
        }
        return false;
    }
    // Spielhilfe "Toolz": Zauberstab und Warpstein taugen nicht zum Angriff. Gilt hier für die Gruntz des Spielers;
    // Computergegner schlagen damit weiter zu (Schaden 0, Dizgruntled).
    bool harmless(const Grunt& g) const {
        if (!human(g.team) || !g.ai.empty()) return false;
        const std::string tool = combat_tool(g);
        return tool == "WAND" || starts_with(tool, "WARPSTONE");
    }
    // Siehe Game::can_act.
    bool can_act(const Grunt& g, TilePos p, Game::Aim aim) {
        if (state != GameState::Running || !g.alive() || g.exiting || !valid(p)) return false;
        const Grunt* o = grunt_on(p);
        const bool enemy = o && o->team != g.team && o->alive() && o->powerup != "GHOST";
        if (aim == Game::Aim::Toy) {
            if (g.toy.empty() || g.toy == "SCROLL") return false;
            if (p == g.tile) return !busy(g);  // selbst spielen (Dizgruntled InputController.useDragItem)
            return o ? enemy : box_fits(g, p);
        }
        // Eigene Gruntz sind kein Ziel: ein Klick auf sie wählt sie.
        if (g.tool.empty() || harmless(g) || p == g.tile || (o && !enemy)) return false;
        const std::string tool = combat_tool(g);
        if (aim == Game::Aim::Tool) {
            // Fernwaffe: nur in Reichweite (Spielhilfe "Weapon Range Line"), Tornados nur auf Gegner ("Wingz").
            if (ranged_info(tool)) return can_use_ranged(g, p) && (enemy || tool != "WINGZ");
            if (enemy || g.tool == "BOMB" || g.tool == "SPY")
                return true;  // Spion überall: er leuchtet ringsum (vermutet)
            if (g.tool == "SPRING") {
                int32_t extra = 0;
                return passable(g, p, kIgnoreGrunts, extra);
            }
            return tool_fits(g, p);
        }
        // Ohne Vormerkung: Gegner mit jedem Werkzeug (vermutet), sonst nur die fünf Werkzeuge, bei denen die Hilfe
        // "left-click when the dynamic mouse pointer changes" sagt.
        if (enemy) return true;
        if (g.tool == "SPY") {
            // Spielhilfe "Spyz": Ziegel, Brechbares, Erdhügel und Spielzeugkisten (Zuordnung zu den Kacheln vermutet).
            if (brickz_at(p) || has(p, kTraitBreak | kTraitDig)) return true;
            for (const ItemObj& it : items)
                if (it.present && !it.hidden && it.item == "TOYBOX" && it.tile == p) return true;
            return false;
        }
        return g.tool != "TIMEBOMB" && tool_fits(g, p);
    }
    bool use_tool_on(Grunt& g, TilePos target) {
        face(g, target);
        if (g.stamina < 20) return false;
        if (g.tool == "GAUNTLETZ") {
            if (!tool_fits(g, target)) return false;
            set_action(g, GruntAction::UseItem);
            item_voice(g, voices_gauntletz());
            // Schwungton USEGAUNTLETSWING kommt aus dem ANI-Ereignis von GAUNTLETZGRUNT/ITEM.ANI (Integration,
            // engine/flow), sonst klänge er doppelt.
            schedule_grunt(g, kGauntletzDelay, TaskKind::ToolBreak, target);
        } else if (g.tool == "SHOVEL") {
            if (!tool_fits(g, target)) return false;
            set_action(g, GruntAction::UseItem);
            item_voice(g, voices_shovel());
            schedule_grunt(g, kShovelDelays[0], TaskKind::ToolDig, target, 1);
        } else if (g.tool == "BOMB") {
            // ToolController.useBomb: anzünden (400 ms), Lunte (400 ms), dann losrennen
            set_action(g, GruntAction::UseItem);
            int32_t x = 0, y = 0;
            position(g, x, y);
            sound("GRUNTZ/SOUNDZ/BOMBGRUNT/BOMBZGRUNTI3A", x, y);
            schedule_grunt(g, kBombDelay, TaskKind::LightFuse, target);
        } else if (g.tool == "TIMEBOMB") {
            if (!tool_fits(g, target)) return false;
            set_action(g, GruntAction::Attack, 1);
            int32_t x = 0, y = 0;
            position(g, x, y);
            sound("GRUNTZ/SOUNDZ/TIMEBOMBGRUNT/TIMEBOMBZGRUNTA1A", x, y);
            schedule_grunt(g, kTimeBombDelay, TaskKind::PlaceTimeBomb, target);
        } else if (g.tool == "SPY") {
            set_action(g, GruntAction::UseItem);
            item_voice(g, "VOICES/GRUNTZ/SPYGRUNT/ITEM",
                       {"L", "M", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K"});
            int32_t x = 0, y = 0;
            position(g, x, y);
            sound("GRUNTZ/SOUNDZ/SPYGRUNT/SPYZGRUNTUI1", x, y);
            schedule_grunt(g, kSpyDelay, TaskKind::FinishSpy);
        } else if (g.tool == "WAND") {
            set_action(g, GruntAction::UseItem, 1);
            item_voice(g, "VOICES/GRUNTZ/WANDGRUNT/ITEM",
                       {"1D", "1D1", "1E",  "1E1", "1F",  "1F1", "2A", "2A2", "2A3", "2B", "2B1", "2C",  "2C1",
                        "1A", "2D",  "1A2", "2D1", "1A3", "2E",  "1B", "2E1", "1B1", "2F", "1C",  "2F2", "1C1"});
            schedule_grunt(g, kWandDelay, TaskKind::FinishWand);
        } else if (g.tool == "BRICK") {
            if (!tool_fits(g, target)) return false;
            set_action(g, GruntAction::UseItem);
            item_voice(g, "VOICES/GRUNTZ/BRICKGRUNT/ITEM",
                       {"J", "K", "L", "M", "N", "O", "P", "Q", "R", "A", "B", "C", "D", "E", "F", "G", "H", "I"});
            int32_t x = 0, y = 0;
            position(g, x, y);
            sound("GRUNTZ/SOUNDZ/BRICKGRUNT/BRICKZGRUNTUI1B", x, y);
            schedule_grunt(g, kBrickDelay, TaskKind::FinishBrick, target);
        } else if (g.tool == "GOOBER") {
            if (!tool_fits(g, target)) return false;
            const PuddleObj* d = puddle_at(target);
            set_action(g, GruntAction::UseItem);
            item_voice(
                g, "VOICES/GRUNTZ/GOOBERGRUNT/ITEM",
                {"N1", "N3", "O2", "O3", "P1", "P2", "P3", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "M"});
            schedule_grunt(g, kGooberStart, TaskKind::StartSuck, target, d->id);
        } else {
            return false;
        }
        GameEvent& e = push_event(GameEventKind::ToolUse, tile_center(target.x), tile_center(target.y), g.id);
        e.detail = g.tool;
        return true;
    }
    // ---- Wurmlöcher (WormholeController, WormholeTriggerController, GruntController.teleport) ----
    static const char* wormhole_color(const std::string& type) {
        return type == "Blue" ? "#0088FF" : type == "Red" ? "#FF0000" : "#00FF00";  // WormholeView.ts COLORS
    }
    WormholeObj* wormhole(int32_t id) {
        for (WormholeObj& wh : wormholes)
            if (wh.id == id) return &wh;
        return nullptr;
    }
    void hide_wormhole(WormholeObj& wh) {
        if (!wh.visual && wh.wwd_index < 0) return;
        ObjectChange c;
        c.kind = ObjectChange::Kind::Removed;
        c.wwd_index = wh.visual ? -1 : wh.wwd_index;
        c.item_id = wh.visual;
        c.item = "WORMHOLE";
        object_changes.push_back(c);
        wh.visual = 0;
        wh.wwd_index = -1;
    }
    // Bild je Zustand: TELEPORTEROPEN, TELEPORTER, TELEPORTERCLOSE (WormholeView.ts ANI), Lichtfarbe nach Typ.
    void show_wormhole(WormholeObj& wh) {
        hide_wormhole(wh);
        ObjectChange c;
        c.kind = ObjectChange::Kind::Added;
        c.item_id = next_item_id++;
        c.x = tile_center(wh.tile.x);
        c.y = tile_center(wh.tile.y);
        c.item = "WORMHOLE";
        c.image_set = "GAME/IMAGEZ/WORMHOLE";
        c.ani = std::string("GAME/ANIZ/") +
                (wh.state == 0   ? "TELEPORTEROPEN"
                 : wh.state == 2 ? "TELEPORTERCLOSE"
                                 : "TELEPORTER") +
                ".ANI";
        c.color = wormhole_color(wh.type);
        object_changes.push_back(c);
        wh.visual = c.item_id;
    }
    void spawn_wormhole(TilePos tile, TilePos target, const std::string& type, bool ephemeral, uint32_t duration,
                        const TilePos* exit = nullptr) {
        WormholeObj wh;
        wh.id = next_wormhole++;
        wh.tile = tile;
        wh.target = target;
        if (exit) wh.exit = *exit, wh.has_exit = true;
        wh.type = type;
        wh.state = 0;
        wh.ephemeral = ephemeral;
        wh.duration = duration;
        show_wormhole(wh);
        wormholes.push_back(wh);
        sound("GAME/SOUNDZ/TELEPORTEROPEN", tile_center(tile.x), tile_center(tile.y));
        schedule(kWormholeOpen, Task{TaskKind::WormholeOpened, wh.id, 0, {}, 0});
    }
    void wormhole_opened(int32_t id) {
        WormholeObj* wh = wormhole(id);
        if (!wh) return;
        wh->state = 1;
        show_wormhole(*wh);
        if (wh->duration) schedule(wh->duration, Task{TaskKind::WormholeClose, id, 0, {}, 0});
        if (wh->ephemeral) return;
        if (Grunt* g = grunt_on(wh->tile)) {
            if (g->alive() && !g->moving) {
                const TilePos target = wh->target;
                use_wormhole(id);
                teleport(*g, target);
            }
        }
    }
    // WormholeController.use: schließen, am Ziel ein kurzes Wurmloch, am Ausgang eines zurück, grüne öffnen neu.
    void use_wormhole(int32_t id) {
        WormholeObj* wh = wormhole(id);
        if (!wh) return;
        const WormholeObj copy = *wh;
        close_wormhole(id);
        spawn_wormhole(copy.target, copy.target, copy.type, kEphemeral, kWormholeEphemeral);
        if (copy.has_exit) spawn_wormhole(copy.exit, copy.tile, copy.type, kPermanent, 0);
        if (copy.type == "Green")
            schedule(kWormholeGreenDelay, Task{TaskKind::WormholeReopen, 0, 0, copy.tile, index(copy.target)});
    }
    void close_wormhole(int32_t id) {
        WormholeObj* wh = wormhole(id);
        if (!wh || wh->state == 2) return;
        wh->state = 2;
        show_wormhole(*wh);
        sound("GAME/SOUNDZ/TELEPORTERCLOSE", tile_center(wh->tile.x), tile_center(wh->tile.y));
        schedule(kWormholeClose, Task{TaskKind::WormholeGone, id, 0, {}, 0});
    }
    void wormhole_gone(int32_t id) {
        for (size_t i = 0; i < wormholes.size(); ++i)
            if (wormholes[i].id == id) {
                hide_wormhole(wormholes[i]);
                wormholes.erase(wormholes.begin() + std::ptrdiff_t(i));
                return;
            }
    }
    // GruntController.teleport: Grunt verschwindet, erscheint am Ziel (Eintritt), landet nach 4600 ms.
    void teleport(Grunt& g, TilePos target) {
        interrupt(g);
        if (valid(g.tile) && occ[size_t(index(g.tile))] == g.id) occ[size_t(index(g.tile))] = 0;
        g.walking = false;
        g.tile = target;
        set_action(g, GruntAction::Entrance);
        g.entrance_kind = "ONE";
        if (human(g.team)) voice(g, voices_entry());
        schedule_grunt(g, kTeleportSquash, TaskKind::FinishTeleport, target);
    }
    void finish_teleport(Grunt& g, TilePos target) {
        if (Grunt* there = grunt_on(target))
            if (there->id != g.id) squash(*there);
        occ[size_t(index(target))] = g.id;
        schedule_grunt(g, kTeleportTime - kTeleportSquash, TaskKind::FinishEntrance);
    }
    // TileController.checkTile für Wurmloch und geheimen Auslöser. true, wenn der Grunt teleportiert wird.
    // Geheimer Teleporter-Auslöser (SecretTeleporterTrigger): der erste Grunt auf der Kachel öffnet das Wurmloch.
    void fire_wormhole_trigger(Grunt& g, TilePos p) {
        for (size_t i = 0; i < wormhole_triggers.size(); ++i)
            if (wormhole_triggers[i].tile == p) {
                const WormholeTriggerObj t = wormhole_triggers[i];
                wormhole_triggers.erase(wormhole_triggers.begin() + std::ptrdiff_t(i));
                if (g.team == 0) found_secret_teleporter = true;  // gefunden = ausgelöst (vermutet)
                spawn_wormhole(t.enter, t.target, "Red", kPermanent, t.duration, &t.exit);
                voice(g, "VOICES/SECRETSPOT/SECRETSPOT", {"A", "B", "C", "D", "E", "F", "G"});
                break;
            }
    }
    bool check_wormholes(Grunt& g, TilePos p) {
        for (size_t i = 0; i < secret_levels.size(); ++i) {
            const SecretLevelObj& s = secret_levels[i];
            if (!(s.tile == p) || g.team != 0 || (!s.tool.empty() && g.tool != s.tool) ||
                (!s.toy.empty() && g.toy != s.toy))
                continue;
            const int area = rules->area();
            GameEvent& e = push_event(GameEventKind::SecretLevel, tile_center(p.x), tile_center(p.y), g.id);
            e.detail = "AREA" + std::to_string(area) + "/WORLDZ/LEVEL" + std::to_string(100 + area) + ".WWD";
            voice(g, "VOICES/SECRETSPOT/SECRETSPOT", {"A", "B", "C", "D", "E", "F", "G"});
            secret_levels.erase(secret_levels.begin() + std::ptrdiff_t(i));
            break;
        }
        fire_wormhole_trigger(g, p);
        for (const WormholeObj& wh : wormholes)
            if (wh.tile == p && !wh.ephemeral && wh.state == 1) {
                const int32_t id = wh.id;
                const TilePos target = wh.target;
                use_wormhole(id);
                teleport(g, target);
                return true;
            }
        return false;
    }

    // Bild eines Objekts ersetzen: das WWD-Bild bzw. das zuletzt gezeigte verschwindet, ein neues erscheint.
    void replace_visual(int& wwd_index, int32_t& visual, int x, int y, const std::string& images,
                        const std::string& ani, const std::string& color, int layer) {
        if (visual || wwd_index >= 0) {
            ObjectChange r;
            r.kind = ObjectChange::Kind::Removed;
            r.wwd_index = visual ? -1 : wwd_index;
            r.item_id = visual;
            object_changes.push_back(r);
            wwd_index = -1;
        }
        ObjectChange c;
        c.kind = ObjectChange::Kind::Added;
        c.item_id = visual = next_item_id++;
        c.x = x;
        c.y = y;
        c.image_set = images;
        c.ani = ani;
        c.color = color;
        c.layer = layer;
        object_changes.push_back(c);
    }
    std::string area_dir() const { return "AREA" + std::to_string(rules->area()); }

    // ---- Fallen (StaticHazardController): ausbrechen, in Abständen töten, ruhen ----
    void show_hazard(HazardObj& hz) {
        replace_visual(hz.wwd_index, hz.visual, tile_center(hz.tile.x), tile_center(hz.tile.y),
                       area_dir() + "/IMAGEZ/STATICHAZARD",
                       area_dir() + "/ANIZ/STATICHAZARD" + (hz.idle ? "IDLE" : "GO") + ".ANI", "", 1);
    }
    int hazard_time() const {
        const int time = rules->area_info().static_hazard_time;
        return time ? time : 1000;
    }
    // Ausbruch von length ms, der nächste beginnt next ms nach diesem Anfang.
    void hazard_emit(size_t i, int length, int next) {
        HazardObj& hz = hazards[i];
        hz.idle = false;
        show_hazard(hz);
        const AreaInfo& a = rules->area_info();
        const int kill = a.static_hazard_kill_time ? a.static_hazard_kill_time : 250;
        for (int t = kill; t < hazard_time() - 250 && t < length; t += 100)
            schedule(uint32_t(t), Task{TaskKind::HazardKill, int32_t(i), 0, {}, 0});
        schedule(uint32_t(length), Task{TaskKind::HazardIdle, int32_t(i), 0, {}, next - length});
        if (*a.static_hazard_sound)
            sound(area_dir() + "/SOUNDZ/" + a.static_hazard_sound, tile_center(hz.tile.x), tile_center(hz.tile.y));
    }
    void hazard_emit(size_t i) { hazard_emit(i, hazard_time(), hazard_time() + kHazardAniPad + hazards[i].period); }
    void hazard_idle(size_t i, int wait) {
        HazardObj& hz = hazards[i];
        hz.idle = true;
        show_hazard(hz);
        schedule(uint32_t(wait), Task{TaskKind::HazardEmit, int32_t(i), 0, {}, 0});
    }
    // Gruntz.exe FUN_004fc1e0/FUN_004fc2d0: ab points ms nach dem Laden ein Takt aus Fenster (Animation + AniPad) und
    // Pause (damage; ohne damage so lang wie das Fenster, die Animation läuft dann in beiden Hälften). Ein Ausbruch
    // beginnt, sobald die Falle im Fenster rechnet, und endet spätestens mit ihm.
    void hazard_start(size_t i, uint32_t lead) {
        HazardObj& hz = hazards[i];
        const int on = hazard_time() + kHazardAniPad;
        const int cycle = on + (hz.period ? hz.period : on);
        int wait = hz.delay - int(lead);
        if (wait <= 0) {
            const int phase = int((lead - uint32_t(hz.delay)) % uint32_t(cycle));
            if (phase < on) {
                hazard_emit(i, std::min(hazard_time(), on - phase), (hz.period ? cycle : on) - phase);
                return;
            }
            wait = cycle - phase;
        }
        hz.idle = true;
        show_hazard(hz);
        schedule(uint32_t(wait), Task{TaskKind::HazardEmit, int32_t(i), 0, {}, 0});
    }
    void hazard_kill(size_t i) {
        const HazardObj& hz = hazards[i];
        const char* death = *rules->area_info().static_hazard_death ? rules->area_info().static_hazard_death : "SINK";
        for (Grunt& g : grunts) {
            if (!g.alive() || chebyshev(g.occupied(), hz.tile) > 1) continue;
            int32_t x = 0, y = 0;
            position(g, x, y);
            if (std::hypot(double(x - tile_center(hz.tile.x)), double(y - tile_center(hz.tile.y))) < 14)
                set_death(g, death);
        }
    }

    // ---- Scheinwerfer (SpotLightController): kreist um die Mitte, wer im Licht steht, muss singen ----
    // Beim Levelstart steht das Licht links der Mitte, nicht rechts wie in Dizgruntled: an Aufnahmen des Originals
    // gemessen (LEVEL17, beide Drehrichtungen, 8 s je Umlauf; Karte 3530).
    static void spot_position(const SpotObj& s, uint32_t t, int32_t& x, int32_t& y) {
        constexpr double kPi = 3.14159265358979;
        const double turn = double(t - s.action_time) / double(s.rate * 2);
        const double angle = kPi + turn * 2 * kPi * (s.clockwise ? 1 : -1);
        x = tile_center(s.tile.x) + int32_t(std::lround(std::cos(angle) * s.radius * kTileSize));
        y = tile_center(s.tile.y) + int32_t(std::lround(std::sin(angle) * s.radius * kTileSize));
    }
    // Hit rule of the lights, the rain cloud and the kitchen slime (Gruntz.exe FindHitGrunt 0x00475b30, called by
    // SpotLight::Update 0x004b1ae0, RainCloud::Strike 0x004b43e0, KitchenSlime::Update 0x004b2c90). Light, slime and
    // grunt are squares of 7 pixels to each side, so a reach of 14 pixels per axis. The search takes the first grunt
    // column by column and skips dying, arriving and leaving ones. Only that first grunt counts: if it is
    // invulnerable, or not of team 0 in game mode 1 (assumed: single player), nobody is hit. The slime takes all teams.
    Grunt* hazard_target(int32_t lx, int32_t ly, int reach = 14, bool all_teams = false) {
        if (easy) return nullptr;
        Grunt* first = nullptr;
        for (Grunt& g : grunts) {
            if (!g.alive() || g.exiting || g.action == GruntAction::Entrance) continue;
            int32_t x = 0, y = 0;
            position(g, x, y);
            if (std::abs(x - lx) > reach || std::abs(y - ly) > reach) continue;
            const TilePos p = g.occupied(), q = first ? first->occupied() : p;
            if (!first || p.x < q.x || (p.x == q.x && p.y < q.y)) first = &g;
        }
        if (!first || first->powerup == "INVULNERABILITY") return nullptr;
        return all_teams || battle || first->team == 0 ? first : nullptr;
    }
    void spot_check(size_t i) {
        SpotObj& s = spots[i];
        schedule(100, Task{TaskKind::SpotCheck, int32_t(i), 0, {}, 0});  // KILL_TICK
        if (s.paused) return;
        int32_t sx = 0, sy = 0;
        spot_position(s, now, sx, sy);
        Grunt* g = hazard_target(sx, sy);
        if (!g) {
            move_visual(s.visual, sx, sy);
            return;
        }
        // The light jumps onto the grunt and stays there until it is gone (FUN_004b1ed0), then it goes on from where it
        // left its circle.
        position(*g, sx, sy);
        move_visual(s.visual, sx, sy);
        set_death(*g, "KAROKE");
        s.paused = true;
        s.pause_time = now;
        schedule(death_time("KAROKE"), Task{TaskKind::SpotResume, int32_t(i), 0, {}, 0});
    }

    // ---- Regenwolke und UFO ----
    // Lage auf dem Weg zur Zeit t: von points[at] zum nächsten Punkt mit rate ms je Kachel (getLinearPosition).
    static void mover_position(const MoverObj& m, uint32_t t, double& x, double& y) {
        const TilePos a = m.points[m.at], b = m.points[(m.at + 1) % m.points.size()];
        const double ax = tile_center(a.x), ay = tile_center(a.y), bx = tile_center(b.x), by = tile_center(b.y);
        const double seg = m.rate * std::hypot(bx - ax, by - ay) / kTileSize;
        const double f = seg > 0 ? std::min(1.0, std::max(0.0, double(t - m.start) / seg)) : 1.0;
        x = ax + (bx - ax) * f;
        y = ay + (by - ay) * f;
    }
    // UFOController.getSpotLightPosition: 64 Pixel links und rechts, dreht in 2 * rotateRate, neu ab je rotateRate.
    void ufo_light(const MoverObj& m, int parity, double& x, double& y) const {
        mover_position(m, now, x, y);
        const double turn = std::min(1.0, std::max(0.0, double(now - m.rotate_start) / (m.rotate_rate * 2.0)));
        const double angle =
            (parity > 0 ? 0.0 : 3.14159265358979) + turn * 2 * 3.14159265358979 * (m.clockwise ? 1 : -1);
        x += std::cos(angle) * 64;
        y += std::sin(angle) * 64;
    }
    void move_visual(int32_t id, double x, double y) {
        ObjectChange c;
        c.kind = ObjectChange::Kind::Moved;
        c.item_id = id;
        c.x = int32_t(std::lround(x));
        c.y = int32_t(std::lround(y));
        object_changes.push_back(c);
    }
    // DeathController.melt: Tod MELT, Pfütze sofort.
    void melt(Grunt& g) {
        if (g.dying) return;
        int32_t x = 0, y = 0;
        position(g, x, y);
        set_death(g, "MELT");
        sound("GRUNTZ/SOUNDZ/DEATHZ/DEATHZMELT1A", x, y);
        spawn_puddle(g.tile, g.color);
    }
    // Lightning of the rain cloud (Gruntz.exe RainCloud::Strike 0x004b43e0, on the way PathHazard::Update 0x004b4010):
    // the area is half the picture (84x84, meaning of the picture fields assumed, seen on the original in level 25).
    void cloud_hit(MoverObj& m, int32_t x, int32_t y) {
        Grunt* g = hazard_target(x, y, 42);
        if (!g) return;
        set_death(*g, "ELECTROCUTE");
        sound(area_dir() + "/SOUNDZ/CLOUDHAZARDKILL", x, y);  // 0x004b4630
        m.flash_end = now + kCloudFlashTime;
    }
    // Flash after a hit (Gruntz.exe FUN_004b4340 and RainCloud::Strike 0x004b43e0): a clock of 200 ms shared by all
    // clouds swaps the darkening table for the one of the spot lights in its first half.
    void cloud_flash(MoverObj& m) {
        const bool lit = now < m.flash_end && now % 200 < 100;
        if (lit == m.lit) return;
        m.lit = lit;
        ObjectChange c;
        c.kind = ObjectChange::Kind::Recolor;
        c.item_id = m.visual;
        c.image_set = kCloudImages;
        c.ani = kCloudAni;
        c.color = lit ? "brighten" : "darken";
        object_changes.push_back(c);
    }

    void mover_tick(size_t i) {
        MoverObj& m = movers[i];
        schedule(m.ufo ? 50 : 100, Task{TaskKind::MoverTick, int32_t(i), 0, {}, 0});  // MELT_TICK, ZAP_TICK
        if (m.points.size() > 1) {
            // move: am Ziel delay ms warten, dann weiter zum nächsten Punkt.
            for (;;) {
                const TilePos a = m.points[m.at], b = m.points[(m.at + 1) % m.points.size()];
                const uint32_t seg =
                    uint32_t(m.rate * std::hypot(double(b.x - a.x), double(b.y - a.y))) + uint32_t(m.delay);
                if (seg == 0 || now - m.start < seg) break;
                m.start += seg;
                m.at = (m.at + 1) % m.points.size();
                if (m.delay > 0) m.flash_end = 0;  // leaving a point after a wait ends the flash (0x004b43e0)
            }
        }
        double x = 0, y = 0;
        mover_position(m, now, x, y);
        move_visual(m.visual, x, y);
        if (!m.ufo) {
            cloud_hit(m, int32_t(std::lround(x)), int32_t(std::lround(y)));
            cloud_flash(m);
            return;
        }
        for (int k = 0; k < 2; ++k) {
            double lx = 0, ly = 0;
            ufo_light(m, k == 0 ? 1 : -1, lx, ly);
            Grunt* g = hazard_target(int32_t(std::lround(lx)), int32_t(std::lround(ly)));
            if (g) {
                // The light jumps onto the grunt too, but a melting grunt is gone at once (0x00460020) and the circle
                // runs on meanwhile (FUN_004b1ed0): the next tick shows the light back on its way.
                int32_t gx = 0, gy = 0;
                position(*g, gx, gy);
                lx = gx, ly = gy;
                melt(*g);
                // The original draws 1 or 2 from a generator of its own. Not random() here: that would shift the rules.
                sound(area_dir() + "/SOUNDZ/UFOHAZARDLASER" + ((now / 50 + uint32_t(k)) % 2 ? "2" : "1"), gx, gy);
            }
            move_visual(m.light[k], lx, ly);
        }
    }

    // SlimeController.updateTarget: Richtung am Rand des Rechtecks.
    void slime_target(SlimeObj& s) {
        const TilePos c = s.at;
        int dx = -1, dy = 0;  // WEST
        if (s.clockwise) {
            if (c.x == s.lo.x && c.y != s.lo.y)
                dx = 0, dy = -1;
            else if (c.y == s.lo.y && c.x != s.hi.x)
                dx = 1, dy = 0;
            else if (c.x == s.hi.x && c.y != s.hi.y)
                dx = 0, dy = 1;
        } else {
            if (c.x == s.lo.x && c.y != s.hi.y)
                dx = 0, dy = 1;
            else if (c.y == s.lo.y && c.x != s.lo.x)
                dx = -1, dy = 0;
            else if (c.x == s.hi.x && c.y != s.lo.y)
                dx = 0, dy = -1;
            else
                dx = 1, dy = 0;
        }
        s.next = TilePos{c.x + dx, c.y + dy};
        const char* dir = dy < 0 ? "NORTH" : dy > 0 ? "SOUTH" : dx > 0 ? "EAST" : "WEST";
        if (s.dir != dir) {
            s.dir = dir;
            replace_visual(s.wwd_index, s.visual, tile_center(c.x), tile_center(c.y),
                           "AREA6/IMAGEZ/KITCHENSLIME/" + s.dir, "", "", 1);
        }
    }
    void slime_tick(size_t i) {
        SlimeObj& s = slimes[i];
        schedule(50, Task{TaskKind::SlimeTick, int32_t(i), 0, {}, 0});
        while (now - s.start >= uint32_t(s.rate)) {
            s.start += uint32_t(s.rate);
            s.at = s.next;
            slime_target(s);
        }
        const double f = double(now - s.start) / s.rate;
        const double x = tile_center(s.at.x) + (tile_center(s.next.x) - tile_center(s.at.x)) * f;
        const double y = tile_center(s.at.y) + (tile_center(s.next.y) - tile_center(s.at.y)) * f;
        move_visual(s.visual, x, y);
        Grunt* g = hazard_target(int32_t(std::lround(x)), int32_t(std::lround(y)), 14, true);
        if (g) melt(*g);
    }

    // ---- Rollkugel ----
    void ball_visual(BallObj& b, const std::string& ani, const std::string& images) {
        replace_visual(b.wwd_index, b.visual, tile_center(b.at.x), tile_center(b.at.y), images, ani, "", 1);
    }
    // RollingBallController.checkTile: Wand/nogo explodiert, Loch, Tod, Wasser versenken; Schalter drücken.
    bool ball_check_tile(size_t i, TilePos p) {
        BallObj& b = balls[i];
        const uint64_t tr = valid(p) ? traits_at(p) : kTraitSolid;
        std::string death, snd;
        if (tr & (kTraitSolid | kTraitNogo))
            death = "EXPLOSION", snd = "ROLLINGBALLEXPLOSION";
        else if (tr & kTraitHole)
            death = "SINKHOLE", snd = "ROLLINGBALLWATER";
        else if (tr & kTraitDeath) {
            death = "SINKDEATH", snd = "ROLLINGBALLDEATH";
            animate(area_dir() + "/ANIZ/DEATHSPLASH", area_dir() + "/IMAGEZ/DEATHSPLASH", p);
        } else if (tr & kTraitWater)
            death = "SINKWATER", snd = "ROLLINGBALLWATER";
        if (death.empty()) {
            for (SwitchObj& s : switches)
                if (s.tile == p) {
                    press_switch(s, nullptr);
                    schedule(100, Task{TaskKind::BallTick, int32_t(i), 1, p, 0});  // releaseSwitch nach SQUASH_TICK
                }
            return false;
        }
        b.dead = true;
        sound(area_dir() + "/SOUNDZ/" + snd, tile_center(b.at.x), tile_center(b.at.y));
        ball_visual(b, area_dir() + "/ANIZ/ROLLINGBALL" + death + ".ANI",
                    area_dir() + "/IMAGEZ/ROLLINGBALL/" + (death == "EXPLOSION" ? "EXPLOSION" : "SINK"));
        move_visual(b.visual, tile_center(p.x), tile_center(p.y));
        schedule(1000, Task{TaskKind::BallGone, int32_t(i), 0, {}, 0});  // DEATH_DURATION
        return true;
    }
    void ball_aim(BallObj& b) const {
        Facing f = Facing::South;
        if (TileRules::arrow_direction(tile_at(b.at), f)) facing_delta(f, b.dx, b.dy);
        b.next = TilePos{b.at.x + b.dx, b.at.y + b.dy};
    }
    void ball_move(size_t i) {
        BallObj& b = balls[i];
        if (b.dead) return;
        if (ball_check_tile(i, b.next)) return;
        b.at = b.next;
        b.start = now;
        ball_aim(b);
        sound(area_dir() + "/SOUNDZ/ROLLINGBALL", tile_center(b.at.x), tile_center(b.at.y));
        schedule(uint32_t(b.rate), Task{TaskKind::BallMove, int32_t(i), 0, {}, 0});
    }
    void ball_position(const BallObj& b, double& x, double& y) const {
        const double f = std::min(1.0, double(now - b.start) / b.rate);
        x = tile_center(b.at.x) + b.dx * kTileSize * f;
        y = tile_center(b.at.y) + b.dy * kTileSize * f;
    }
    // End of the ball's lifetime: it blows up where it is, also between two tiles (Gruntz.exe FUN_004b0130).
    void ball_explode(size_t i) {
        BallObj& b = balls[i];
        if (b.dead) return;
        b.dead = true;
        double x = 0, y = 0;
        ball_position(b, x, y);
        sound(area_dir() + "/SOUNDZ/ROLLINGBALLEXPLOSION", int32_t(std::lround(x)), int32_t(std::lround(y)));
        ball_visual(b, area_dir() + "/ANIZ/ROLLINGBALLEXPLOSION.ANI", area_dir() + "/IMAGEZ/ROLLINGBALL/EXPLOSION");
        move_visual(b.visual, x, y);
        schedule(1000, Task{TaskKind::BallGone, int32_t(i), 0, {}, 0});
    }
    void ball_tick(size_t i) {
        const BallObj& b = balls[i];
        if (b.dead) return;
        schedule(100, Task{TaskKind::BallTick, int32_t(i), 0, {}, 0});  // SQUASH_TICK
        double x = 0, y = 0;
        ball_position(b, x, y);
        move_visual(b.visual, x, y);
        for (Grunt& g : grunts) {
            if (!g.alive() || chebyshev(g.occupied(), b.at) > 1) continue;
            // Gruntz.exe: die Treffersuche (0x475B30) überspringt Grunts im Auftritt. Belegt ist das für den
            // Abwurf; der Levelstart (dort auch geschützt) heißt hier wie der Teleporter und bleibt, wie er war.
            if (g.action == GruntAction::Entrance && g.entrance_kind == "DROP") continue;
            int32_t gx = 0, gy = 0;
            position(g, gx, gy);
            // Rechteck gegen Rechteck, je ±7 (Gruntz.exe FUN_00475b30): höchstens 14 Pixel je Achse.
            if (std::abs(gx - x) <= 14 && std::abs(gy - y) <= 14) squash(g);
        }
    }

    // ---- Vogel und Flugzeug, Fracht ----
    // ObjectDropperController.checkPoop: alle 50 ms, eigene Grunts bis 50 Pixel unter dem Flieger bekommen etwas ab.
    void dropper_tick(size_t i) {
        DropperObj& d = droppers[i];
        schedule(50, Task{TaskKind::DropperTick, int32_t(i), 0, {}, 0});
        while (now - d.start >= d.duration) d.start += d.duration;
        const double f = double(now - d.start) / d.duration;
        const double x = d.x0 + (d.x1 - d.x0) * f, y = d.y0 + (d.y1 - d.y0) * f;
        move_visual(d.visual, x, y);
        for (const PoopObj& p : poops)
            if (!p.hit)
                move_visual(p.visual, p.x,
                            p.y - kDropHeight * (1.0 - std::min(1.0, double(now - p.start) / kDropFall)));
        if (d.cooldown > now || easy) return;  // Easy Mode: die Flieger werfen nichts ab (FUN_004C6310)
        for (const Grunt& g : grunts) {
            if (!g.alive() || !human(g.team)) continue;
            int32_t gx = 0, gy = 0;
            position(g, gx, gy);
            if (std::hypot(gx - x, gy - y) > 50) continue;  // TRIGGER_DISTANCE
            PoopObj p;
            p.id = next_poop++;
            p.tile = g.occupied();
            p.x = gx;
            p.y = gy;
            p.start = now;
            int none = -1;
            replace_visual(none, p.shadow, gx, gy, area_dir() + "/IMAGEZ/OBJECTDROPPER/SHADOW",
                           area_dir() + "/ANIZ/DROPPEDOBJECTSHADOW.ANI", "@50", 1);
            none = -1;
            replace_visual(none, p.visual, gx, gy - kDropHeight, area_dir() + "/IMAGEZ/OBJECTDROPPER/OBJECT",
                           area_dir() + "/ANIZ/DROPPEDOBJECT.ANI", "", 2);
            poops.push_back(p);
            schedule(kDropFall, Task{TaskKind::PoopSplat, p.id, 0, {}, 0});
            d.cooldown = now + kDropperDelay;
            break;
        }
    }
    PoopObj* poop(int32_t id) {
        for (PoopObj& p : poops)
            if (p.id == id) return &p;
        return nullptr;
    }
    void poop_splat(int32_t id) {
        PoopObj* p = poop(id);
        if (!p) return;
        p->hit = true;
        int none = -1;
        replace_visual(none, p->visual, p->x, p->y, area_dir() + "/IMAGEZ/OBJECTDROPPER/OBJECT",
                       area_dir() + "/ANIZ/DROPPEDOBJECTHIT.ANI", "", 2);
        for (Grunt& g : grunts) {
            if (!g.alive() || chebyshev(g.occupied(), p->tile) > 1) continue;
            int32_t gx = 0, gy = 0;
            position(g, gx, gy);
            if (std::hypot(double(gx - p->x), double(gy - p->y)) <= 16) squash(g);  // KILL_DISTANCE
        }
        schedule(800, Task{TaskKind::PoopGone, id, 0, {}, 0});  // HIT_DURATION
    }
    void remove_visual(int32_t& visual) {
        if (!visual) return;
        ObjectChange r;
        r.kind = ObjectChange::Kind::Removed;
        r.item_id = visual;
        object_changes.push_back(r);
        visual = 0;
    }

    // ToolController.startSuck, finishSuck, cookGrunt
    void start_suck(Grunt& g, int32_t puddle_id) {
        for (PuddleObj& d : puddles)
            if (d.id == puddle_id) {
                d.sucking = true;
                g.suck_puddle = puddle_id;
                int32_t x = 0, y = 0;
                position(g, x, y);
                sound("GRUNTZ/SOUNDZ/GOOBERGRUNT/GOOBERGRUNTUI1", x, y);
                schedule_grunt(g, kGooberFinish, TaskKind::FinishSuck, d.tile, puddle_id);
                return;
            }
    }
    void finish_suck(Grunt& g, int32_t puddle_id) {
        g.suck_puddle = 0;
        for (size_t i = 0; i < puddles.size(); ++i)
            if (puddles[i].id == puddle_id) {
                remove_puddle(i);
                charge_stamina(g, kStepCost);
                const int team = g.team & 3;
                // Voller Brunnen ohne freien Ofen: er bleibt voll, mehr passt nicht hinein (Überlauf verfällt,
                // vermutet). Während des Kochens zählt neues Goo für den nächsten Grunt.
                ++goo_count[team];
                if (!free_oven(team)) goo_count[team] = std::min(goo_count[team], 4);
                start_cooking(team, g.tile);
                break;
            }
        schedule_grunt(g, kGooberIdle, TaskKind::FinishTool);
    }
    bool* free_oven(int team) {
        for (bool& oven : ovens[team])
            if (!oven) return &oven;
        return nullptr;
    }
    // Der volle Brunnen kocht, sobald ein Ofen frei ist: Spielhilfe "Goober Strawz" ("your first available Grunt
    // oven"), Gruntz.exe FUN_005055b0.
    void start_cooking(int team, TilePos at) {
        if (cooking[team] || goo_count[team] < 4 || !free_oven(team)) return;
        cooking[team] = true;
        sound("GAME/SOUNDZ/GOOCOOKING1", tile_center(at.x), tile_center(at.y));
        schedule(kGooberCook, Task{TaskKind::CookGrunt, team, 0, at, 0});
    }
    void cook_grunt(int team, TilePos at) {
        cooking[team] = false;
        bool* oven = free_oven(team);
        if (!oven) {  // Battlez hat den letzten Ofen inzwischen selbst gefüllt
            goo_count[team] = 4;
            return;
        }
        sound("GAME/SOUNDZ/COOKINGCOMPLETE", tile_center(at.x), tile_center(at.y));
        *oven = true;
        goo_count[team] -= 4;
        if (!free_oven(team)) goo_count[team] = std::min(goo_count[team], 4);
        start_cooking(team, at);
    }
    BrickzObj* brickz_at(TilePos p) {
        for (BrickzObj& b : brickz)
            if (b.tile == p) return &b;
        return nullptr;
    }
    // ToolController.finishSpy: zeigt 5 x 5 Kacheln um den Spion versteckte Gegenstände und Ziegel (HIDDENITEM).
    // Spielzeugkisten dort gehören danach dem Team des Spions und tragen dessen Farbe (Spielhilfe "Toy Boxez"; dass es
    // alle Kisten im Feld sind, ist vermutet). Welches Spielzeug drin ist, zeigt die Engine noch nicht.
    // ponytail: ohne die Lichtfarbe (rot für Zeitbomben, sonst grün), GameEvent trägt keine Farbe.
    void finish_spy(Grunt& g) {
        charge_stamina(g, kStepCost);
        for (int dx = -2; dx <= 2; ++dx)
            for (int dy = -2; dy <= 2; ++dy) {
                const TilePos p{g.tile.x + dx, g.tile.y + dy};
                if (!valid(p)) continue;
                bool box = false;
                for (ItemObj& it : items)
                    if (it.present && !it.hidden && it.item == "TOYBOX" && it.tile == p) {
                        claim_box(it, g.team);
                        box = true;
                    }
                if (box || brickz_at(p) || hidden_item_at(p))
                    animate("GAME/ANIZ/HIDDENITEM", "GAME/IMAGEZ/LIGHTING/HIDDENITEM", p);
            }
        set_idle(g);
        check_idle(g);
    }
    void claim_box(ItemObj& it, int team) {
        it.team = team;
        ObjectChange c;  // Kisten liegen nie als WWD-Objekt am Boden, nur als hier erzeugte Gegenstände
        c.kind = ObjectChange::Kind::Removed;
        c.item_id = it.id;
        c.item = it.item;
        object_changes.push_back(c);
        show_item(it);
        // Spielhilfe "Spyz": der eigene Spion sieht, was in der Kiste ist. Wie das Original es zeigt, ist nicht belegt;
        // hier steht das kleine Symbol des Spielzeugs über der Kiste, bis sie weg ist.
        remove_visual(it.peek);
        if (!human(team) || it.toy.empty()) return;
        char image[80];
        std::snprintf(image, sizeof(image), "GAME/IMAGEZ/STATUSBAR/TABZ/STATZTAB/SMALLICONZ/FRAME%03d",
                      int(pickup_index(it.toy)));
        int none = -1;
        const size_t first = object_changes.size();
        replace_visual(none, it.peek, tile_center(it.tile.x), tile_center(it.tile.y) - 24, image, "", "", 2);
        for (size_t i = first; i < object_changes.size(); ++i) object_changes[i].only_team = team;
    }
    // ToolController.finishWand: Zauber des Stabs, kostet 5 Lebenspunkte.
    void finish_wand(Grunt& g) {
        if (g.spell || battle) cast_spell(g, g.spell);
        charge_stamina(g, kStepCost);
        g.health = std::max(0, g.health - 5);
        set_idle(g);
        check_idle(g);
    }
    // ToolController.finishBrick, BrickzController.addBrick: ein normaler Ziegel (N) oben drauf.
    void finish_brick(Grunt& g, TilePos target) {
        charge_stamina(g, kStepCost);
        BrickzObj* b = brickz_at(target);
        if (!b) {
            brickz.push_back(BrickzObj{target, ""});
            b = &brickz.back();
        }
        b->value += 'N';
        const int32_t t = rules->first_tile_of("BRICKZ_" + b->value);
        if (t > 0) set_tile(target, t);
        update_tile(target);
        set_idle(g);
        check_idle(g);
    }
    // MoveController.run mit 200 ms je Kachel, aber mit Ziel (Spielhilfe): der eigene Grunt rennt zum befohlenen Ort
    // und sprengt sich dort. Ein Bomber rennt in gerader Linie auf die Stelle zu, an der der Gegner beim Loslaufen
    // stand, und darüber hinaus, bis ihn etwas aufhält (Spielhilfe "Bomberz": kamikaze run in a straight line, man
    // weicht aus; Hilfebuch Level 23 (27,54): zwischen Bomber und Ziel stellen, dann weggehen; Dizgruntled
    // MoveController.run läuft ebenso bis zum Hindernis). Dass der eigene Grunt um Hindernisse herumläuft und ein
    // Hindernis zur Explosion führt, ist vermutet.
    void run_step(Grunt& g) {
        g.rate = kBombRunRate;
        if (g.ai == "Bomber") {
            const int n = chebyshev(g.run_from, g.run_to), k = chebyshev(g.run_from, g.tile) + 1;
            if (n && k <= w + h) {
                const auto along = [&](int a, int b) { return a + int(std::lround(double(b - a) * k / n)); };
                const TilePos next{along(g.run_from.x, g.run_to.x), along(g.run_from.y, g.run_to.y)};
                if (valid(next) && can_move_to(g, g.tile, next) && move(g, next)) return;
            }
        } else if (g.tile != g.run_to) {
            for (const bool block : {false, true}) {  // zweiter Versuch um stehende Grunts herum
                bool found = false;
                const std::vector<TilePos> path = plan(g, g.tile, g.run_to, kNoTool, block, found);
                if (!path.empty() && can_move_to(g, g.tile, path[0]) && move(g, path[0])) return;
            }
        }
        explode_bomb(g);
        if (g.alive()) set_idle(g);  // unverwundbar: er übersteht die eigene Bombe
    }
    void explode_bomb(Grunt& g) {
        int32_t x = 0, y = 0;
        position(g, x, y);
        g.running = false;
        sound("GRUNTZ/SOUNDZ/BOMBGRUNT/BOMBZGRUNTD1", x, y);
        explode_tile(g.tile, kMiddleBlast);
    }
    // TileController.explodeTile: 3 x 3 Kacheln, Brechbares bricht, Grunts explodieren (außer unverwundbar).
    void explode_tile(TilePos p, bool middle) {
        for (int dx = -1; dx <= 1; ++dx)
            for (int dy = -1; dy <= 1; ++dy) {
                if (!middle && !dx && !dy) continue;
                const TilePos t{p.x + dx, p.y + dy};
                if (!valid(t)) continue;
                if (has(t, kTraitBreak)) break_tile(t, nullptr, kByExplosion);
                if (Grunt* o = find_grunt(occ[size_t(index(t))]))
                    if (o->powerup != "INVULNERABILITY") explode(*o);
            }
        animate("GAME/ANIZ/EXPLOSION3", "GAME/IMAGEZ/EXPLOSION", p, "GAME/SOUNDZ/EXPLOSION1");
    }
    // TimeBombController: 4000 ms langsam (Ticks alle 1000 ms), dann 1000 ms schnell (alle 200 ms), Explosion.
    void spawn_time_bomb(TilePos p, bool fast) {
        TimeBombObj b;
        b.id = next_timebomb++;
        b.tile = p;
        timebombs.push_back(b);
        if (fast) {
            time_bomb_fast(b.id, kTimeBombHidden);
            return;
        }
        sound("GAME/SOUNDZ/TIMEBOMB1", tile_center(p.x), tile_center(p.y));
        for (uint32_t i = 1; i < kTimeBombSlow / kTimeBombSlowTick; ++i)
            schedule(i * kTimeBombSlowTick, Task{TaskKind::TimeBombTick, b.id, 0, p, 0});
        schedule(kTimeBombSlow, Task{TaskKind::TimeBombFast, b.id, 0, p, int32_t(kTimeBombFast)});
    }
    void time_bomb_fast(int32_t id, uint32_t duration) {
        for (const TimeBombObj& b : timebombs)
            if (b.id == id) {
                sound("GAME/SOUNDZ/TIMEBOMB1", tile_center(b.tile.x), tile_center(b.tile.y));
                for (uint32_t i = 1; i <= duration / kTimeBombFastTick; ++i)
                    schedule(i * kTimeBombFastTick, Task{TaskKind::TimeBombTick, id, 0, b.tile, 0});
                schedule(duration, Task{TaskKind::TimeBombExplode, id, 0, b.tile, 0});
                return;
            }
    }
    void time_bomb_explode(int32_t id) {
        for (size_t i = 0; i < timebombs.size(); ++i)
            if (timebombs[i].id == id) {
                const TilePos p = timebombs[i].tile;
                timebombs.erase(timebombs.begin() + std::ptrdiff_t(i));
                explode_tile(p, kMiddleBlast);
                return;
            }
    }
    void tool_break(Grunt& g, TilePos target) {
        break_tile(target, &g);
        if (!g.tool.empty()) charge_stamina(g, kStepCost);
        schedule_grunt(g, kFinishDelay, TaskKind::FinishTool);
    }
    void tool_dig(Grunt& g, TilePos target, int step) {
        if (step <= 3) {
            // Grabton SHOVELGRUNTUI1 kommt aus dem ANI-Ereignis von SHOVELGRUNT/ITEM.ANI (Integration, engine/flow).
            animate("GAME/ANIZ/DIRT", "AREA" + std::to_string(rules->area()) + "/IMAGEZ/DIRT", target);
            schedule_grunt(g, kShovelDelays[step], TaskKind::ToolDig, target, step + 1);
            return;
        }
        if (ItemObj* it = hidden_item_at(target)) {
            reveal(*it);
        } else {
            toggle_tile(target);
            update_tile(target);
        }
        charge_stamina(g, kStepCost);
        set_idle(g);
        check_idle(g);
    }
    // TileController.breakTile
    void break_tile(TilePos target, Grunt* by, bool explosion = false) {
        for (GiantRockObj& r : rocks)
            if (!r.broken && chebyshev(r.center, target) <= 1) {
                break_rock(r);
                return;
            }
        for (BrickzObj& b : brickz)
            if (b.tile == target && !b.value.empty()) {
                break_brick(b, by, explosion);
                return;
            }
        if (ItemObj* it = hidden_item_at(target)) {
            reveal(*it);
            return;
        }
        toggle_tile(target);
        update_tile(target);
    }
    void break_rock(GiantRockObj& r) {
        r.broken = true;
        const std::string area = "AREA" + std::to_string(rules->area());
        sound(area + "/SOUNDZ/ROCKBREAK", tile_center(r.center.x), tile_center(r.center.y));
        if (!r.item.empty()) add_item(r.center, r.item);
        int n = 0;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx, ++n) {
                const TilePos p{r.center.x + dx, r.center.y + dy};
                set_tile(p, r.tiles[n] ? r.tiles[n] : 1);
                animate(area + "/ANIZ/ROCKBREAK", area + "/IMAGEZ/ROCKBREAK", p);
                if (ItemObj* it = hidden_item_at(p)) reveal(*it);
                update_tile(p);
            }
    }
    // BrickzController.break: schwarzer Ziegel sprengt die Nachbarn, Gold widersteht dem Handschuh, Rot kostet ihn.
    void break_brick(BrickzObj& b, Grunt* by, bool explosion = false) {
        static const std::map<char, std::string> colors = {
            {'N', ""}, {'Y', "GOLD"}, {'R', "RED"}, {'B', "BLUE"}, {'K', "BLACK"}};
        const char c = b.value.back();
        if (!explosion && c == 'K') explode_tile(b.tile, kEdgeBlast);  // schwarzer Ziegel: Sprengsatz
        if (by && by->tool == "GAUNTLETZ") {
            if (c == 'Y') {  // Gold hält dem Handschuh stand (BrickzController.break: reveal statt brechen)
                sound("GRUNTZ/SOUNDZ/NORMALGRUNT/IMPACTMM1", tile_center(b.tile.x), tile_center(b.tile.y));
                return;
            }
            if (c == 'R') by->tool.clear();  // roter Ziegel kostet den Handschuh
        }
        const auto col = colors.find(c);
        animate("GAME/ANIZ/BRICKBREAK",
                "GAME/IMAGEZ/" + (col == colors.end() ? std::string() : col->second) + "BRICKBREAK", b.tile,
                "GAME/SOUNDZ/BRICKBREAK");
        b.value.pop_back();
        const int32_t t = rules->first_tile_of(b.value.empty() ? "METAL_TILE" : "BRICKZ_" + b.value);
        if (t > 0) set_tile(b.tile, t);
        if (b.value.empty())
            if (ItemObj* it = hidden_item_at(b.tile)) reveal(*it);
        update_tile(b.tile);
    }

    // ---- Fernkampf (AttackController.canUseRangedTool, useRangedTool, spawnProjectile, finishRangedAttack) ----
    static bool can_use_ranged(const Grunt& g, TilePos target) {
        const RangedInfo* r = ranged_info(combat_tool(g));
        const int d = chebyshev(g.tile, target);
        return r && d >= 1 && d <= r->range;
    }
    bool use_ranged(Grunt& g, TilePos target, Grunt* enemy) {
        if (!can_use_ranged(g, target)) return false;
        if (enemy) engaged(g);
        // Tornados nur auf Gegner: ein Klick auf Boden lässt den Wingz-Grunt dorthin fliegen (Spielhilfe "Wingz").
        if (!enemy && combat_tool(g) == "WINGZ") return false;
        face(g, target);
        if (g.stamina < 20) {
            if (!enemy) return false;
            if (g.action != GruntAction::AttackIdle) set_action(g, GruntAction::AttackIdle);
            schedule_grunt(g, kAttackRetryDelay, TaskKind::WalkRetry);
            return true;
        }
        const std::string tool = combat_tool(g);
        const RangedInfo* r = ranged_info(tool);
        int32_t x = 0, y = 0;
        position(g, x, y);
        if (*r->sound) {
            if (tool == "BOOMERANG")
                sound(r->sound, x, y, {"1", "2"});
            else
                sound(r->sound, x, y);
        }
        set_action(g, GruntAction::Attack, 1);
        schedule_grunt(g, uint32_t(tool_info(tool).attack_delay), TaskKind::SpawnProjectile, target,
                       enemy ? enemy->id : 0);
        return true;
    }
    void spawn_projectile(Grunt& g, TilePos target, int32_t enemy) {
        const std::string tool = combat_tool(g);
        const RangedInfo* r = ranged_info(tool);
        if (!r) return;
        const ToolInfo& info = tool_info(tool);
        Projectile p;
        p.id = next_projectile++;
        p.owner = g.id;
        p.type = tool;
        p.damage = info.damage;
        p.from = g.tile;
        p.target = target;
        p.start = now;
        p.dx = (target.x > g.tile.x) - (target.x < g.tile.x);
        p.dy = (target.y > g.tile.y) - (target.y < g.tile.y);
        p.duration = r->throw_ms;
        if (tool == "BOOMERANG")
            p.duration =
                uint32_t(kBoomerangMsPerTile * std::hypot(double(target.x - g.tile.x), double(target.y - g.tile.y)));
        if (tool == "WINGZ")
            p.duration =
                uint32_t(kTornadoMsPerTile * std::hypot(double(target.x - g.tile.x), double(target.y - g.tile.y)));
        projectiles.push_back(p);  // gezeichnet wird in step (draw_projectile)
        schedule(p.duration, Task{TaskKind::ProjectileImpact, p.id, 0, {}, 0});
        if (tool == "BOOMERANG" || tool == "WINGZ") schedule(kHitTick, Task{TaskKind::ProjectileTick, p.id, 0, {}, 0});
        charge_stamina(g, kAttackCost);
        schedule_grunt(g, uint32_t(info.attack_delay), TaskKind::FinishRanged, {}, enemy);
    }
    void finish_ranged(Grunt& g, int32_t enemy) {
        set_action(g, GruntAction::AttackIdle);
        flee(g, enemy);
        if (g.tool == "BOOMERANG") {  // fliegt, bis er zurückkommt
            g.tool.clear();
            g.rate = tool_info(g.tool).rate;
        }
        check_idle(g);
    }
    Projectile* find_projectile(int32_t id) {
        for (Projectile& p : projectiles)
            if (p.id == id) return &p;
        return nullptr;
    }
    void remove_projectile(int32_t id) {
        projectiles.erase(
            std::remove_if(projectiles.begin(), projectiles.end(), [&](const Projectile& p) { return p.id == id; }),
            projectiles.end());
    }
    // Bumerang: Kreis durch Start und Ziel, gegen den Uhrzeigersinn (getBoomerangPosition, getRadialPosition).
    static void boomerang_position(const Projectile& p, double t, int32_t& x, int32_t& y) {
        const double sx = tile_center(p.from.x), sy = tile_center(p.from.y);
        const double cx = (sx + tile_center(p.target.x)) / 2, cy = (sy + tile_center(p.target.y)) / 2;
        const double a = std::atan2(sy - cy, sx - cx) - t * 2 * 3.14159265358979;
        const double radius = std::hypot(sx - cx, sy - cy);
        x = int32_t(std::lround(cx + std::cos(a) * radius));
        y = int32_t(std::lround(cy + std::sin(a) * radius));
    }
    void projectile_hit(Projectile& p, int32_t x, int32_t y) {
        for (Grunt& o : grunts) {
            if (o.id == p.owner || !o.alive() || o.exiting || untouchable(o)) continue;
            if (std::find(p.hit.begin(), p.hit.end(), o.id) != p.hit.end()) continue;
            int32_t gx = 0, gy = 0;
            position(o, gx, gy);  // getMovePosition: mitten im Schritt zählt die Zwischenposition
            if (std::hypot(double(gx - x), double(gy - y)) >= kHitDistance) continue;
            p.hit.push_back(o.id);
            struck_by_projectile(o, p);
        }
    }
    // Spielhilfe "Reactive Armor": 75 % des Schadens trägt der Angreifer, 25 % der Träger, im Nahkampf und bei
    // Geschossen. Ein unverwundbarer Angreifer bleibt heil (vermutet). Liefert den Rest für den Träger.
    static int reflect_damage(const Grunt& e, Grunt* by, int damage) {
        if (e.powerup != "REACTIVEARMOR") return damage;
        const int own = int(std::lround(damage * 0.75));
        if (by && by->alive() && by->powerup != "INVULNERABILITY") by->health = std::max(0, by->health - own);
        return damage - own;
    }
    // AttackController.struckByProjectile: Schweißer verbrennt (außer Gun-Hat-Träger), Gun-Hat-Träger nehmen halben
    // Schaden, Nerf-Treffer stoßen eine Kachel in Flugrichtung weg. Unverwundbare verbrennen nicht (Spielhilfe), und
    // mit reaktiver Rüstung wird auch der Schweißerschaden geteilt statt zu verbrennen (vermutet).
    void struck_by_projectile(Grunt& e, const Projectile& p) {
        int32_t x = 0, y = 0;
        position(e, x, y);
        const bool gunhat = e.tool == "GUNHAT";
        if (p.type == "WELDER" && !gunhat && e.powerup != "INVULNERABILITY" && e.powerup != "REACTIVEARMOR") {
            sound("GRUNTZ/SOUNDZ/DEATHZ/DEATHZBURN1A", x, y);
            set_death(e, "BURN");
            return;
        }
        sound("GRUNTZ/SOUNDZ/NORMALGRUNT/IMPACTMM", x, y, {"1", "2", "3", "4"});
        Grunt* by = find_grunt(p.owner);
        const int damage = reflect_damage(e, by, gunhat ? p.damage / 2 : p.damage);
        // Der Werfer steht vielleicht schon still: dann prüft niemand mehr seine Lebenspunkte.
        if (by && by->alive() && by->health == 0) goo(*by);
        struck_for_damage(e, damage, p.from, p.owner);
        if (p.type == "NERFGUN" && e.alive()) slide(e, p.dx, p.dy);
        if (p.type == "WINGZ" && e.alive()) {
            const Dir& d = kDirs[random(8)];
            slide(e, d.dx, d.dy);
        }
    }
    void projectile_impact(int32_t id) {
        Projectile* p = find_projectile(id);
        if (!p) return;
        if (p->type == "BOOMERANG") {
            // returnBoomerang: der Werfer bekommt ihn zurück, wenn er noch dort steht und nichts in der Hand hat.
            Grunt* g = find_grunt(p->owner);
            if (g && g->alive() && !g->exiting && g->occupied() == p->from && g->tool.empty() &&
                g->action != GruntAction::Play) {
                g->tool = "BOOMERANG";
                g->rate = tool_info(g->tool).rate;
            }
        } else {
            const RangedInfo* r = ranged_info(p->type);
            const int32_t x = tile_center(p->target.x), y = tile_center(p->target.y);
            if (r && *r->impact) sound(r->impact, x, y);
            projectile_hit(*p, x, y);
            // Ein geworfenes Geschoss, das nichts trifft und in Wasser, Loch oder Todeskachel landet, versinkt
            // (PROJECTILEFALL; wann das Original dieses Bild nimmt, ist vermutet).
            const bool fell =
                lobbed(p->type) && p->hit.empty() && has(p->target, kTraitWater | kTraitHole | kTraitDeath);
            animate("GRUNTZ/ANIZ/" + p->type + "GRUNT/" + (fell ? "PROJECTILEFALL" : "PROJECTILEIMPACT"),
                    "GRUNTZ/IMAGEZ/" + p->type + "GRUNT/PROJECTILE/OBJECT", p->target, "", true);
        }
        remove_visual(p->visual);
        remove_visual(p->shadow);
        remove_projectile(id);
    }
    // Stein, Gun Hat, Nerfgun und Schweißgerät fliegen im Bogen, Bumerang und Tornado auf gleicher Höhe.
    static bool lobbed(const std::string& type) { return type != "BOOMERANG" && type != "WINGZ"; }
    double flight(const Projectile& p) const {
        return std::max(0.0, std::min(1.0, double(now - p.start) / p.duration));
    }
    // Punkt am Boden: Bumerang im Kreis, sonst gerade vom Werfer zum Ziel.
    void projectile_position(const Projectile& p, double t, int32_t& x, int32_t& y) const {
        if (p.type == "BOOMERANG") {
            boomerang_position(p, t, x, y);
            return;
        }
        x = tile_center(p.from.x) + int32_t(std::lround((tile_center(p.target.x) - tile_center(p.from.x)) * t));
        y = tile_center(p.from.y) + int32_t(std::lround((tile_center(p.target.y) - tile_center(p.from.y)) * t));
    }
    // Geschoss und Schatten aus <WERKZEUG>GRUNT/PROJECTILE/OBJECT und SHADOW. PROJECTILE1.ANI bis 5 (nur die vier
    // geworfenen) zeigen mit steigender Nummer das Geschoss größer und den Schatten kleiner: fünf Höhenstufen (an den
    // Bildern gelesen; wann das Original wechselt, ist vermutet). Bogen 60 px, Bumerang 10 px über dem Boden:
    // Dizgruntled views/ProjectileView.ts (vermutet).
    void draw_projectile(Projectile& p) {
        const double t = flight(p);
        int32_t x = 0, y = 0;
        projectile_position(p, t, x, y);
        const double high = lobbed(p.type) ? 4 * t * (1 - t) : 0;  // 0 am Boden, 1 im Scheitel
        const int32_t lift = p.type == "BOOMERANG" ? kBoomerangLift : int32_t(std::lround(high * kThrowArc));
        const int level = 1 + std::min(4, int(high * 5));
        if (level == p.level) {
            move_visual(p.shadow, x, y);
            move_visual(p.visual, x, y - lift);
            return;
        }
        p.level = level;
        const std::string ani = "GRUNTZ/ANIZ/" + p.type + "GRUNT/PROJECTILE" + std::to_string(level) + ".ANI";
        const std::string images = "GRUNTZ/IMAGEZ/" + p.type + "GRUNT/PROJECTILE/";
        // Die Schatten sind Lichtbilder (Farbindex = Deckkraft), nur der des Schweißgeräts hat eine eigene Palette.
        int none = -1;
        replace_visual(none, p.shadow, x, y, images + "SHADOW", ani, p.type == "WELDER" ? "@50" : "#000000", 1);
        replace_visual(none, p.visual, x, y - lift, images + "OBJECT", ani, "", 2);
    }
    void projectile_tick(int32_t id) {
        Projectile* p = find_projectile(id);
        if (!p) return;
        int32_t x = 0, y = 0;
        projectile_position(*p, flight(*p), x, y);
        projectile_hit(*p, x, y);
        schedule(kHitTick, Task{TaskKind::ProjectileTick, id, 0, {}, 0});
    }

    // ---- Kampf (stark vereinfacht nach AttackController) ----
    // Der Angriffsbefehl verfolgt das Ziel nur, bis es das erste Mal in Reichweite ist: Gruntz.exe setzt ihn in
    // FUN_0044b290 (+0x450 = 2), sucht in FUN_0045f1e0 je Kachel den Weg neu und löscht ihn in FUN_0046d9b0.
    void engaged(Grunt& g) const {
        if (human(g.team) && g.ai.empty()) g.strike_back = true;
    }
    bool start_attack(Grunt& g, Grunt& e) {
        if (harmless(g)) {
            g.walking = false;
            g.enemy_id = 0;
            return false;
        }
        engaged(g);
        if (use_ranged(g, e.occupied(), &e)) return true;
        face(g, e.occupied());
        if (g.stamina < 20) {
            if (g.action != GruntAction::AttackIdle) set_action(g, GruntAction::AttackIdle);
            schedule_grunt(g, kAttackRetryDelay, TaskKind::WalkRetry);
            return true;
        }
        const ToolInfo& info = tool_info(combat_tool(g));
        if (g.ai == "ToolThief" && g.tool.empty() && !e.tool.empty()) {
            // ponytail: Dizgruntled schlägt danach mit den Werten von NORMAL zu, hier mit dem gestohlenen Werkzeug
            g.tool = e.tool;
            g.rate = tool_info(g.tool).rate;
            e.tool.clear();
            e.rate = tool_info(e.tool).rate;
        }
        set_action(g, GruntAction::Attack, 1 + (g.attack_count++ % 2));
        schedule_grunt(g, uint32_t(info.attack_delay), TaskKind::AttackHit, {}, e.id);
        return true;
    }
    void attack_hit(Grunt& g, int32_t enemy_id) {
        const ToolInfo& info = tool_info(combat_tool(g));
        Grunt* e = find_grunt(enemy_id);
        charge_stamina(g, kAttackCost);
        if (e && e->alive() && chebyshev(g.tile, e->occupied()) == 1) {
            sound("GAME/SOUNDZ/STRIKE", tile_center(e->tile.x), tile_center(e->tile.y));
            struck_by_grunt(*e, g, info.damage);
        }
        schedule_grunt(g, uint32_t(info.attack_idle_delay), TaskKind::FinishAttack, {}, enemy_id);
    }
    // Spielhilfe "Conversion": der Bekehrte gehört auf Dauer dem Spieler des Bekehrers. Er handelt nicht mehr nach
    // seinem Gegnertyp; bekehrt ein Computergegner, übernimmt der Grunt dessen Typ (vermutet).
    void convert(Grunt& e, const Grunt& by) {
        const bool lost = human(e.team);
        if (lost && !battle && starts_with(e.tool, "WARPSTONE")) warpstone_lost = true;
        const bool stopped = stop_hit_toy(e);
        e.team = by.team;
        e.color = by.color;
        e.ai = by.ai;
        e.alert_distance = by.alert_distance;
        e.guard = e.tile;
        e.walking = e.walk_use_tool = e.walk_use_toy = false;
        e.enemy_id = e.follow_id = e.flee_id = e.provoked_id = 0;
        e.battle_target = -1;
        // Laufende Schritte und Werkzeuge enden normal (ihre Aufgaben hängen an gen); nur Angriffe brechen ab.
        if (!e.moving && !e.frozen &&
            (stopped || e.action == GruntAction::Idle || e.action == GruntAction::Attack ||
             e.action == GruntAction::AttackIdle)) {
            ++e.gen;
            set_idle(e);
            if (!e.ai.empty()) schedule_grunt(e, kThinkDelay, TaskKind::Think);
        }
        if (lost) {
            unselect(e.id);
            check_lost();
        }
    }
    // AttackController.struckByGrunt: Schild halbiert, reaktive Rüstung gibt 75 % an den Angreifer zurück,
    // Bekehrung macht den Getroffenen zum Teamkameraden (Angreifer +5 Lebenspunkte).
    void struck_by_grunt(Grunt& e, Grunt& by, int damage) {
        if (e.dying || untouchable(e)) return;
        if (e.tool == "SHIELD") damage /= 2;
        damage = reflect_damage(e, &by, damage);
        if (by.powerup == "CONVERSION" && e.team != by.team) {
            by.health = std::min(20, by.health + 5);
            face(e, by.tile);
            convert(e, by);
            return;
        }
        struck_for_damage(e, damage, by.tile, by.id);
        if (by.tool == "GLOVEZ" && e.alive()) {
            const int dx = e.tile.x - by.tile.x, dy = e.tile.y - by.tile.y;
            slide(e, (dx > 0) - (dx < 0), (dy > 0) - (dy < 0));
        }
    }
    // Wohin ein Stoß einen Grunt von from aus bringen kann: wie ein Schritt, aber Wasser hält nicht auf (Spielhilfe
    // "Boxing Glovez": von Brücken, in Löcher, auf Stacheln). Gilt für alle Stöße (Handschuh, Schwammpistole, Tornado).
    bool knockable(const Grunt& e, TilePos from, TilePos to) const {
        if (!valid(to) || !can_move_between(from, to) || has(to, kTraitNogo | kTraitSolid)) return false;
        const int32_t o = occ[size_t(index(to))];
        return o == 0 || o == e.id;
    }
    // AttackController.getSlideTarget: eine Kachel weg, nicht mit Schwerkraftstiefeln. Wen ein Pfeil gerade schiebt,
    // stößt es vom Pfeil aus zurück (Hilfebuch Level 29 bei (77,64), Karte 3584: "when he is on an arrow, he will still
    // be knocked back"). Andere Gruntz mitten im Schritt werden nicht gestoßen: ob das Original das tut, ist nicht
    // belegt (nur Dizgruntled tut es). Wer schon rutscht, rutscht erst zu Ende (vermutet).
    void slide(Grunt& e, int dx, int dy) {
        if (e.tool == "GRAVITYBOOTZ" || (e.moving && e.sliding)) return;
        // Mitten im Schritt gilt die Zielkachel als Standort (Gruntz.exe: +17C/+180 steht schon beim Schrittbeginn,
        // der Treffer in FUN_00459670 prüft nur Werkzeug und Rutschen).
        const bool stepping = e.moving;
        const TilePos from = stepping ? e.move_to : e.tile;
        const TilePos to{from.x + dx, from.y + dy};
        if (!knockable(e, from, to)) return;
        if (stepping) {
            // Der Schritt hat die Startkachel schon verlassen: nur die Belegung zurücknehmen.
            if (occ[size_t(index(e.move_to))] == e.id) occ[size_t(index(e.move_to))] = 0;
            e.tile =
                from;  // ponytail: das Bild springt höchstens eine Kachel vor, statt von der Zwischenlage zu rutschen
            e.moving = false;
        } else {
            exit_tile(e);
            if (!e.alive()) return;
        }
        enter_tile(e, to);
        e.moving = true;
        e.sliding = true;
        e.move_to = to;
        e.move_start = now;
        e.move_rate = kKnockBack;
        schedule(kKnockBack, Task{TaskKind::KnockBackDone, e.id, 0, to, 0});
        if (e.action != GruntAction::Struck) {  // war beschäftigt: Rutschen trotzdem zu Ende bringen
            ++e.gen;
            set_action(e, GruntAction::Struck, 1);
            schedule_grunt(e, uint32_t(tool_info(e.tool).struck_delay), TaskKind::FinishStruck);
        }
    }
    // Spielhilfe "Toyz": ein Treffer beendet das Spielen. Ein bekommenes Spielzeug ist damit weg, die eigene, noch
    // nicht gelesene Schriftrolle bleibt in der Hand (vermutet). Beim Zerbrechen ist nichts mehr zu beenden.
    bool stop_hit_toy(Grunt& e) {
        if (e.action != GruntAction::Play || e.play_break) return false;
        stop_toy(e);
        return true;
    }
    // AttackController.struckForDamage: Unverwundbar nimmt keinen Schaden (Spielhilfe: durch keinen Angriff), ein
    // eingefrorener Grunt zerspringt (DeathController.shatter).
    void struck_for_damage(Grunt& e, int damage, TilePos from, int32_t by_id) {
        if (e.tool == "BOMB" && e.powerup != "INVULNERABILITY") {  // AttackController.struckForDamage
            explode_tile(e.tile, kMiddleBlast);
            return;
        }
        const bool stopped = stop_hit_toy(e);
        if (!e.ai.empty()) e.provoked_id = by_id;
        if (e.powerup == "INVULNERABILITY") {
            face(e, from);
            if (stopped) {  // wieder denken lassen: das Spielzeug hatte alle Aufgaben abgelöst
                ++e.gen;
                schedule_grunt(e, kThinkDelay, TaskKind::Think);
            }
            return;
        }
        if (e.frozen) {
            e.frozen = false;
            set_death(e, "SHATTER");
            return;
        }
        // Gruntz.exe FUN_00459670: h = d / 2, dann h + h % 5 auf 100 Lebenspunkten.
        // ponytail: auf unserer 20er-Skala aufgerundet (1, 3, 5 geben 1, 2, 3 statt 0,8, 1,8, 2,8).
        if (easy && human(e.team)) damage = (damage + 1) / 2;
        e.health = std::max(0, e.health - damage);
        if (e.health == 0) {
            if (battle) {
                const Grunt* killer = find_grunt(by_id);
                if (killer && killer->team != e.team && killer->team >= 0 && killer->team < 4) ++bt[killer->team].kills;
            }
            goo(e);
        } else if (!busy(e)) {
            // Getroffen: kurz zucken, danach wehrt sich der Grunt (Spieler) oder die KI denkt neu.
            face(e, from);
            ++e.gen;
            set_action(e, GruntAction::Struck, 1);
            const Grunt* by = find_grunt(by_id);
            if (!e.ai.empty() && by && by->alive()) e.follow_id = by_id;
            if (human(e.team) && !e.walking && by && by->alive() && !harmless(e)) {
                e.walking = true;
                e.enemy_id = by->id;
                e.walk_target = by->tile;
                e.walk_use_tool = true;
                e.walk_use_toy = false;
                e.strike_back = true;
            }
            schedule_grunt(e, uint32_t(tool_info(e.tool).struck_delay), TaskKind::FinishStruck);
        }
    }

    // ---- KI (stark vereinfacht: stehen, Nachbarn angreifen, Jäger verfolgen) ----
    // ---- KI (Dizgruntled AIController, AttackController.chase, posesThreat, getAlertDistance) ----
    // Dizgruntled reagiert auf Ereignisse (checkAlert beim Betreten einer Kachel), hier denkt die KI alle 500 ms.
    static int alert_distance(const Grunt& g) {
        int d = g.alert_distance;
        if (const RangedInfo* r = ranged_info(combat_tool(g))) d += r->range - 2;
        return d;
    }
    bool poses_threat(const Grunt& g, const Grunt& e) const {
        if (e.team == g.team || (!battle && g.team > 0 && e.team > 0))
            return false;  // Questz: Computer-Teams lassen sich in Ruhe
        if (!e.alive() || e.exiting || e.health == 0 || e.powerup == "GHOST") return false;
        if (untouchable(e)) return false;  // IGNORE_ACTIONS und Schutz nach dem Abwurf
        // Gruntz.exe FUN_004679d0 (statisch): DumbChaser, Bomber, Brick, Gauntletz und HitAndRun sehen im Kreis
        // dx² + dy² < (Alarmweite + 1 + ToolAA)². ToolAA aus ATTRIBUTEZ: Fernwaffe = Reichweite, sonst 1.
        if (g.ai == "DumbChaser" || g.ai == "Bomber" || g.ai == "Brick" || g.ai == "Gauntletz" || g.ai == "HitAndRun") {
            const RangedInfo* r = ranged_info(combat_tool(g));
            const int reach = g.alert_distance + 1 + (r ? r->range : 1);
            const int dx = e.occupied().x - g.tile.x, dy = e.occupied().y - g.tile.y;
            return dx * dx + dy * dy < reach * reach;
        }
        return chebyshev(e.occupied(), g.tile) <= alert_distance(g) + 2;
    }
    static bool is_weaker(const Grunt& g, const Grunt& e) {
        return tool_info(combat_tool(e)).damage > tool_info(combat_tool(g)).damage;
    }
    bool chase(Grunt& g, Grunt& e) {
        if (!poses_threat(g, e)) return false;
        const TilePos target = e.occupied();
        // AIController.onChase: ein PostGuard verfolgt nicht, er wehrt sich nur von seinem Platz aus (Fernwaffe
        // inklusive)
        if (g.ai == "PostGuard" && chebyshev(g.tile, target) > 1 && !can_use_ranged(g, target)) return false;
        bool found = false;
        plan(g, g.tile, target, kUseTool, kIgnoreGrunts, found);
        if (!found && !can_use_ranged(g, target)) {
            bool through = false;
            if (breaker(g)) plan(g, g.tile, target, kUseTool, kIgnoreGrunts, through, kThrough);
            if (!through) return false;
        }
        if (!g.ai.empty() && g.action == GruntAction::Idle && found)
            voice(g, "VOICES/ENEMYDETECT/ENEMYSEES", {"A", "B", "C", "E", "F", "G", "H", "I", "J", "K"});
        g.walking = true;
        g.strike_back = false;
        g.enemy_id = e.id;
        g.walk_target = target;
        g.walk_use_tool = true;
        g.walk_use_toy = g.ai == "Toyer" && !g.toy.empty() && g.toy != "SCROLL";
        g.walk_retries = 0;
        g.flee_id = 0;
        return continue_walk(g);
    }
    bool find_enemy(Grunt& g) {
        std::vector<Grunt*> near;
        for (Grunt& o : grunts)
            if (poses_threat(g, o)) near.push_back(&o);
        std::stable_sort(near.begin(), near.end(), [&](const Grunt* a, const Grunt* b) {
            return chebyshev(a->occupied(), g.tile) < chebyshev(b->occupied(), g.tile);
        });
        for (Grunt* e : near) {
            if (g.ai == "SmartChaser" && is_weaker(g, *e)) continue;
            if (g.ai == "Toyer" && (g.toy.empty() || g.toy == "SCROLL")) continue;
            // Spielhilfe "Tool Thievez": wird erst auf einen Grunt mit Werkzeug aufmerksam. Hat der Dieb schon eines,
            // greift er jeden an (vermutet).
            if (g.ai == "ToolThief" && g.tool.empty() && e->tool.empty()) continue;
            // Leine (onWalk): Defender und ObjectGuard jagen niemanden, der zu weit vom bewachten Punkt steht
            if ((g.ai == "Defender" || g.ai == "ObjectGuard") &&
                chebyshev(g.guard, e->occupied()) > alert_distance(g) + 2)
                continue;
            if (chase(g, *e)) return true;
        }
        return false;
    }
    bool walk_to(Grunt& g, TilePos target, bool use_tool = false) {
        if (g.tile == target) return false;
        bool found = false;
        plan(g, g.tile, target, use_tool, kIgnoreGrunts, found);
        if (!found) return false;
        g.walking = true;
        g.strike_back = false;
        g.walk_target = target;
        g.walk_use_tool = use_tool;
        g.walk_use_toy = false;
        g.enemy_id = 0;
        g.walk_retries = 0;
        return continue_walk(g);
    }
    // breakRocks, digHoles: zufällige Kachel mit dem Merkmal in Alarmweite + 1, hinlaufen und Werkzeug benutzen.
    // Dizgruntled nimmt nach dem Tausch immer tiles[0] (vermutlich ein Versehen), hier die getauschte Kachel.
    bool work_tiles(Grunt& g, uint64_t trait) {
        if (g.stamina < 20) return false;
        const int r = alert_distance(g) + 1;
        std::vector<TilePos> cand;
        for (int x = -r; x <= r; ++x)
            for (int y = -r; y <= r; ++y) {
                const TilePos p{g.tile.x + x, g.tile.y + y};
                if (valid(p) && has(p, trait)) cand.push_back(p);
            }
        for (size_t i = 0; i < cand.size(); ++i) {
            std::swap(cand[i], cand[i + random(uint32_t(cand.size() - i))]);
            if (walk_to(g, cand[i], kUseTool)) return true;
        }
        return false;
    }
    // AIController.suckGoo: zufällige freie Pfütze in Alarmweite + 1, hingehen und aussaugen.
    bool suck_goo(Grunt& g) {
        if (g.stamina < 20) return false;
        const int r = alert_distance(g) + 1;
        std::vector<TilePos> cand;
        for (const PuddleObj& d : puddles)
            if (!d.sucking && chebyshev(d.tile, g.tile) <= r) cand.push_back(d.tile);
        for (size_t i = 0; i < cand.size(); ++i) {
            std::swap(cand[i], cand[i + random(uint32_t(cand.size() - i))]);
            if (walk_to(g, cand[i], kUseTool)) return true;
        }
        return false;
    }
    // guardObject: im Uhrzeigersinn um das Objekt, sonst zur nächsten Nachbarkachel.
    bool guard_object(Grunt& g) {
        static const TilePos kRing[8] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
        std::vector<TilePos> ring;
        for (const TilePos& d : kRing) ring.push_back(TilePos{g.guard.x + d.x, g.guard.y + d.y});
        for (size_t i = 0; i < ring.size(); ++i)
            if (ring[i] == g.tile) return walk_to(g, ring[(i + 1) % ring.size()]);
        std::stable_sort(ring.begin(), ring.end(), [&](TilePos a, TilePos b) {
            return std::hypot(double(a.x - g.tile.x), double(a.y - g.tile.y)) <
                   std::hypot(double(b.x - g.tile.x), double(b.y - g.tile.y));
        });
        for (const TilePos& p : ring)
            if (walk_to(g, p)) return true;
        return false;
    }
    // HitAndRun (AIController.onAttack, onRangedAttack, onStruck): weg vom Gegner, bis die Ausdauer voll ist.
    static void flee(Grunt& g, int32_t enemy_id) {
        if (g.ai != "HitAndRun" || !enemy_id) return;
        g.walking = false;
        g.enemy_id = 0;
        g.follow_id = 0;
        g.flee_id = enemy_id;
    }
    // HitAndRun-Flucht (Gruntz.exe FUN_004EDB20, Zustand 5): solange die Ausdauer lädt und kein Weg läuft, ein
    // zufälliges Ziel -2..+1 um sich selbst. Im 5x5-Feld um den Gegner verfällt es, ebenso ein Weg über Loch,
    // Stacheln, Tod oder Pfeil (Gegnermaske 0x1C000D83). Steht der Gegner westlich oder nördlich daneben, liegt jedes
    // Ziel im Feld und er bleibt stehen. Die Exe würfelt jeden Takt neu, hier nach kAttackRetryDelay.
    bool continue_flee(Grunt& g) {
        if (g.walking && continue_walk(g)) return true;
        const Grunt* e = find_grunt(g.flee_id);
        const TilePos to{g.tile.x + int(random(4)) - 2, g.tile.y + int(random(4)) - 2};
        const bool near_foe = e && e->alive() && chebyshev(e->occupied(), to) <= 2;
        if (valid(to) && !near_foe) {
            bool found = false;
            const bool use_tool = false, block_grunts = false;
            const std::vector<TilePos> path = plan(g, g.tile, to, use_tool, block_grunts, found);
            const bool safe = std::none_of(path.begin(), path.end(), [&](TilePos p) {
                return has(p, kTraitHole | kTraitPain | kTraitDeath | kTraitArrow);
            });
            if (found && safe && walk_to(g, to)) return true;
        }
        set_idle(g);
        schedule_grunt(g, kAttackRetryDelay, TaskKind::Think);
        return true;
    }
    // AIController.think (TimeBomb): weg von der Zeitbombe, am liebsten genau in die Gegenrichtung. Liegt sie unter ihm
    // oder ist dort zu, die nächstgelegene Kachel mit zwei Feldern Abstand.
    bool flee_time_bomb(Grunt& g) {
        for (const auto& bomb : timebombs) {
            const TilePos b = bomb.tile;
            if (chebyshev(b, g.tile) > 1) continue;
            int32_t extra = 0;
            const TilePos away{2 * g.tile.x - b.x, 2 * g.tile.y - b.y};
            if (passable(g, away, kIgnoreGrunts, extra) && walk_to(g, away)) return true;
            TilePos best;
            size_t steps = SIZE_MAX;
            for (int dx = -2; dx <= 2; ++dx)
                for (int dy = -2; dy <= 2; ++dy) {
                    const TilePos p{b.x + dx, b.y + dy};
                    if (chebyshev(p, b) != 2 || !passable(g, p, kIgnoreGrunts, extra)) continue;
                    bool found = false;
                    const size_t n = plan(g, g.tile, p, kNoTool, kIgnoreGrunts, found).size();
                    if (found && n && n < steps) {
                        steps = n;
                        best = p;
                    }
                }
            if (steps != SIZE_MAX && walk_to(g, best)) return true;
        }
        return false;
    }
    bool ai_think(Grunt& g) {
        if (g.ai != "PostGuard" && g.stamina == 20 && find_enemy(g)) return true;
        // Gauntletz-Gegner warten, bis sie jemanden spüren (Spielhilfe); Dizgruntled lässt sie ungefragt Felsen
        // brechen.
        if (g.ai == "Shovel" && work_tiles(g, kTraitMound)) return true;
        if (g.ai == "Brick" && work_tiles(g, kTraitLay)) return true;
        if (g.ai == "Goober" && suck_goo(g)) return true;
        if (g.ai == "ObjectGuard" && guard_object(g)) return true;
        if (g.ai == "Defender" && walk_to(g, g.guard)) return true;
        if (battle && battle_ai(g)) return true;
        if (g.ai == "TimeBomb" && flee_time_bomb(g)) return true;
        set_idle(g);
        schedule_grunt(g, kThinkDelay, TaskKind::Think);
        return true;
    }

    // ---- Schalter und Auslöser (SwitchController, TriggerController) ----
    std::vector<LinkRef>* links_of(TilePos p) {
        const auto it = links.find(index(p));
        return it == links.end() ? nullptr : &it->second;
    }
    // Verzögerung und Dauer eines Auslösers gelten nur für Zeit- und geheime Schalter. Alle anderen Schalter schalten
    // sofort und bleibend, auch wenn im Level Werte stehen (Gruntz.exe 1.01, FUN_0046c000: die Schalterarten rufen den
    // Auslöser direkt auf, nur Zeit und geheim hängen ihn an die Zeitliste, FUN_005129b0; Level 8: Todesbrücken am
    // blauen Trittschalter mit Dauer 2500).
    void trigger_toggle(size_t ti, bool timed) {
        TriggerObj& t = triggers[ti];
        const int32_t current = tile_at(t.tile);
        if (!timed) {
            trigger_down(t);
            return;
        }
        if (t.delay)
            schedule(uint32_t(t.delay), Task{TaskKind::TriggerDown, int32_t(ti), ++t.gen_down, {}, 0});
        else
            trigger_down(t);
        if (t.duration)
            schedule(uint32_t(t.duration + t.delay), Task{TaskKind::TriggerUp, int32_t(ti), ++t.gen_up, {}, current});
    }
    void trigger_down(TriggerObj& t) {
        if (t.set_tile)
            set_tile(t.tile, t.set_tile);
        else
            toggle_tile(t.tile);
        update_tile(t.tile);
    }
    void trigger_up(TriggerObj& t, int32_t previous) {
        if (t.set_tile)
            set_tile(t.tile, previous);
        else
            toggle_tile(t.tile);
        update_tile(t.tile);
    }
    // elapsed: so viel dieses Umlaufs ist schon vorbei (nur beim Laden mit Vorlauf).
    void trigger_loop(size_t ti, uint32_t elapsed = 0) {
        TriggerObj& t = triggers[ti];
        const bool down = !t.duration || elapsed < uint32_t(t.duration);  // noch in der umgeschalteten Hälfte
        if (down) {
            toggle_tile(t.tile);
            update_tile(t.tile);
        }
        if (t.duration) {
            if (down)
                schedule(uint32_t(t.duration) - elapsed, Task{TaskKind::TriggerDown, int32_t(ti), ++t.gen_down, {}, 0});
            if (t.release)
                schedule(uint32_t(t.duration + t.release) - elapsed,
                         Task{TaskKind::TriggerLoop, int32_t(ti), ++t.gen_loop, {}, 0});
        }
    }
    // Rote Pyramiden wechseln alle gemeinsam (SwitchController.toggleRedPyramids).
    void toggle_red_pyramids() {
        for (const TilePos& p : red_pyramids) {
            toggle_tile(p);
            update_tile(p);
        }
    }
    void reach_checkpoint(CheckpointObj& c) {
        // Spielhilfe "Pressure Platez": die karierte Fahne geht hoch. Bild 1 liegt unten, die Bilder 2 bis 5 wehen
        // (CHECKPOINTFLAGSET.ANI).
        if (!c.reached)
            replace_visual(c.wwd_index, c.visual, tile_center(c.tile.x), tile_center(c.tile.y),
                           "GAME/IMAGEZ/CHECKPOINTFLAG", "GAME/ANIZ/CHECKPOINTFLAGSET.ANI", "", 1);
        c.reached = true;
        sound("GAME/SOUNDZ/FLAGRISE", tile_center(c.tile.x), tile_center(c.tile.y));
        push_event(GameEventKind::Checkpoint, tile_center(c.tile.x), tile_center(c.tile.y));
    }
    void set_pressed(SwitchObj& s, bool pressed) {
        if (s.pressed == pressed) return;
        toggle_tile(s.tile);
        s.pressed = pressed;
    }
    SwitchObj* switch_at(TilePos p) {
        for (SwitchObj& s : switches)
            if (s.tile == p) return &s;
        return nullptr;
    }
    void press_switch(SwitchObj& s, Grunt* g) {
        const uint64_t tr = traits_at(s.tile);
        if (!(tr & kTraitSwitch) || (tr & kTraitLowSwitch)) return;
        // Kontrollpunkt-Schalter verlangen ein bestimmtes Werkzeug oder Spielzeug (item = Pickup-Nummer).
        if ((tr & kTraitCheckpointSwitch) && s.item) {
            const std::string need = pickup_item(s.item);
            const bool ok = g && (starts_with(need, "WARPSTONE") ? starts_with(g->tool, "WARPSTONEZ")
                                                                 : g->tool == need || g->toy == need);
            if (!need.empty() && !ok) return;
        }
        const int32_t sx = tile_center(s.tile.x), sy = tile_center(s.tile.y);
        if (!(tr & kTraitCheckpointSwitch)) sound("GAME/SOUNDZ/SWITCHDOWN", sx, sy);
        set_pressed(s, kPressed);
        std::vector<LinkRef> refs;
        if (std::vector<LinkRef>* l = links_of(s.tile)) refs = *l;
        const bool timed = (tr & (kTraitTimeSwitch | kTraitSecretSwitch)) != 0;
        if (tr & kTraitTimeSwitch) {
            s.disabled = true;
            int32_t max_time = 0;
            for (const LinkRef& r : refs)
                if (!r.checkpoint) max_time = std::max(max_time, triggers[r.index].delay + triggers[r.index].duration);
            const size_t si = size_t(&s - switches.data());
            schedule(uint32_t(max_time), Task{TaskKind::SwitchEnable, int32_t(si), ++s.gen_enable, {}, 0});
        }
        if (tr & kTraitManySwitch) {
            if (others_pressed(refs, s.tile)) {
                for (const LinkRef& r : refs) {
                    if (r.checkpoint)
                        reach_checkpoint(checkpoints[r.index]);
                    else
                        trigger_toggle(r.index, timed);
                }
                if (tr & kTraitCheckpointSwitch)
                    for (const LinkRef& r : refs)
                        if (!r.checkpoint)
                            for (const TilePos& sw : triggers[r.index].links)
                                if (SwitchObj* o = switch_at(sw)) o->disabled = true;
            }
        } else if (tr & kTraitRedSwitch) {
            toggle_red_pyramids();
        } else {
            for (const LinkRef& r : refs)
                if (!r.checkpoint) trigger_toggle(r.index, timed);
            if (tr & kTraitOrangeSwitch) {
                for (const TilePos& sw : s.links) {
                    SwitchObj* o = switch_at(sw);
                    if (!o || !o->disabled) continue;
                    enable_switch(*o);
                    if (std::vector<LinkRef>* l = links_of(sw)) {
                        const std::vector<LinkRef> copy = *l;
                        for (const LinkRef& r : copy)
                            if (!r.checkpoint) trigger_toggle(r.index, timed);
                    }
                }
            }
        }
        if (g && g->team == 0 && ((tr & kTraitSecretSwitch) || secret_switch_tiles.count(index(s.tile))))
            found_secret_switch = true;
        if (tr & kTraitSecretSwitch) {
            sound("GAME/SOUNDZ/SECRETSWITCH", sx, sy);
            if (g) voice(*g, "VOICES/SECRETSWITCH/SECRETSWITCH", {"A", "B", "C", "D", "E", "F", "G", "H"});
        }
        if (tr & (kTraitOneSwitch | kTraitOrangeSwitch | kTraitTimeSwitch | kTraitSecretSwitch)) s.disabled = true;
    }
    // Sind alle anderen Schalter, die dieselben Kacheln schalten, gedrückt?
    bool others_pressed(const std::vector<LinkRef>& refs, TilePos self) const {
        for (const LinkRef& r : refs) {
            if (r.checkpoint) continue;
            for (const TilePos& sw : triggers[r.index].links)
                if (sw != self && !has(sw, kTraitLowSwitch)) return false;
        }
        return true;
    }
    void enable_switch(SwitchObj& s) {
        set_pressed(s, kReleased);
        s.disabled = false;
    }
    void release_switch(SwitchObj& s) {
        if (s.disabled) return;
        const uint64_t tr = traits_at(s.tile);
        if (!(tr & kTraitLowSwitch)) return;
        if (!(tr & kTraitCheckpointSwitch)) sound("GAME/SOUNDZ/SWITCHUP", tile_center(s.tile.x), tile_center(s.tile.y));
        set_pressed(s, kReleased);
        std::vector<LinkRef> refs;
        if (std::vector<LinkRef>* l = links_of(s.tile)) refs = *l;
        if (tr & kTraitPurpleSwitch) {
            // Spielhilfe "Switchez": zurück nur, wenn vorher alle Schalter der Gruppe gedrückt waren.
            if (others_pressed(refs, s.tile))
                for (const LinkRef& r : refs)
                    if (!r.checkpoint) trigger_toggle(r.index, kUntimed);
        } else if (tr & kTraitHoldSwitch) {
            if (tr & kTraitRedSwitch)
                toggle_red_pyramids();
            else
                for (const LinkRef& r : refs)
                    if (!r.checkpoint) trigger_toggle(r.index, kUntimed);
        }
    }

    // ---- Ausgang (FortController) ----
    void win(Grunt& by) {
        if (exit_started) return;
        exit_started = true;
        voice(by, voices_exit());
        push_event(GameEventKind::LevelExit, tile_center(by.tile.x), tile_center(by.tile.y), by.id);
        survivors = 0;
        for (const Grunt& g : grunts)
            if (g.team == 0 && g.alive()) ++survivors;
        for (Grunt& g : grunts) {
            if (g.team != by.team || !g.alive()) continue;
            interrupt(g);
            g.walking = false;
            g.exiting = true;
            set_action(g, GruntAction::Exit);
        }
        for (std::vector<int32_t>& v : selection) v.clear();
        schedule(kTinkleDelay, Task{TaskKind::Tinkle, 0, 0, by.tile, 0});
        schedule(kWinDelay, Task{TaskKind::WinDone, 0, 0, {}, 0});
    }

    // ---- Aufgaben ausführen ----
    void run(const Task& t) {
        switch (t.kind) {
            case TaskKind::CookGrunt:
                cook_grunt(t.owner, t.pos);
                return;
            case TaskKind::WormholeOpened:
                wormhole_opened(t.owner);
                return;
            case TaskKind::HazardEmit:
                hazard_emit(size_t(t.owner));
                return;
            case TaskKind::HazardKill:
                hazard_kill(size_t(t.owner));
                return;
            case TaskKind::HazardIdle:
                hazard_idle(size_t(t.owner), t.value);
                return;
            case TaskKind::SpotCheck:
                spot_check(size_t(t.owner));
                return;
            case TaskKind::MoverTick:
                mover_tick(size_t(t.owner));
                return;
            case TaskKind::SlimeTick:
                slime_tick(size_t(t.owner));
                return;
            case TaskKind::BallMove:
                ball_move(size_t(t.owner));
                return;
            case TaskKind::BallTick:
                if (t.gen == 1) {  // Schalter wieder loslassen
                    for (SwitchObj& s : switches)
                        if (s.tile == t.pos) release_switch(s);
                } else {
                    ball_tick(size_t(t.owner));
                }
                return;
            case TaskKind::BallGone:
                remove_visual(balls[size_t(t.owner)].visual);
                return;
            case TaskKind::BallExplode:
                ball_explode(size_t(t.owner));
                return;
            case TaskKind::Resurrect:
                spawn_resurrected(t.owner, t.pos);
                return;
            case TaskKind::DropperTick:
                dropper_tick(size_t(t.owner));
                return;
            case TaskKind::PoopSplat:
                poop_splat(t.owner);
                return;
            case TaskKind::PoopGone:
                for (size_t k = 0; k < poops.size(); ++k)
                    if (poops[k].id == t.owner) {
                        remove_visual(poops[k].visual);
                        remove_visual(poops[k].shadow);
                        poops.erase(poops.begin() + std::ptrdiff_t(k));
                        break;
                    }
                return;
            case TaskKind::UfoRotate:
                movers[size_t(t.owner)].rotate_start = now;
                schedule(uint32_t(movers[size_t(t.owner)].rotate_rate), Task{TaskKind::UfoRotate, t.owner, 0, {}, 0});
                return;
            case TaskKind::SpotResume: {
                SpotObj& s = spots[size_t(t.owner)];
                s.action_time += now - s.pause_time;
                s.paused = false;
                return;
            }
            case TaskKind::WormholeClose:
                close_wormhole(t.owner);
                return;
            case TaskKind::WormholeGone:
                wormhole_gone(t.owner);
                return;
            case TaskKind::WormholeReopen:
                spawn_wormhole(t.pos, TilePos{t.value % w, t.value / w}, "Green", kPermanent, 0);
                return;
            case TaskKind::TriggerDown:
                if (triggers[size_t(t.owner)].gen_down == t.gen) trigger_down(triggers[size_t(t.owner)]);
                return;
            case TaskKind::TriggerUp:
                if (triggers[size_t(t.owner)].gen_up == t.gen) trigger_up(triggers[size_t(t.owner)], t.value);
                return;
            case TaskKind::TriggerLoop:
                if (triggers[size_t(t.owner)].gen_loop == t.gen) trigger_loop(size_t(t.owner));
                return;
            case TaskKind::SwitchEnable:
                if (switches[size_t(t.owner)].gen_enable == t.gen) enable_switch(switches[size_t(t.owner)]);
                return;
            case TaskKind::Crumble:
                crumbling.erase(index(t.pos));
                toggle_tile(t.pos);
                update_tile(t.pos);
                return;
            case TaskKind::Tinkle:
                sound("GAME/SOUNDZ/FINISHLEVEL", tile_center(t.pos.x), tile_center(t.pos.y));
                return;
            case TaskKind::Megaphone:
                megaphone(t.owner);
                return;
            case TaskKind::ProjectileImpact:
                projectile_impact(t.owner);
                return;
            case TaskKind::ProjectileTick:
                projectile_tick(t.owner);
                return;
            case TaskKind::TimeBombTick:
                for (const TimeBombObj& b : timebombs)
                    if (b.id == t.owner) sound("GAME/SOUNDZ/TIMEBOMB1", tile_center(t.pos.x), tile_center(t.pos.y));
                return;
            case TaskKind::TimeBombFast:
                time_bomb_fast(t.owner, uint32_t(t.value));
                return;
            case TaskKind::TimeBombExplode:
                time_bomb_explode(t.owner);
                return;
            case TaskKind::BattleTick:
                battle_tick();
                return;
            case TaskKind::BattleExit:
                battle_exit(t.owner);
                return;
            case TaskKind::BattleEnd:
                battle_end();
                return;
            case TaskKind::TimeUp:
                time_up();
                return;
            case TaskKind::DestructDone:
                // Der König ist weg: verloren, auch wenn inzwischen ein Grunt nachgekommen ist.
                if (state == GameState::Running) {
                    state = GameState::Lost;
                    push_event(GameEventKind::Lost, 0, 0);
                }
                break;
            case TaskKind::WinDone:
                for (Grunt& g : grunts)
                    if (g.exiting) g.removed = true;
                state = GameState::Won;
                push_event(GameEventKind::Won, 0, 0);
                return;
            default:
                break;
        }
        Grunt* g = find_grunt(t.owner);
        if (!g) return;
        switch (t.kind) {
            case TaskKind::Hurt:
                if (g->hurt_gen == t.gen && g->hurting && g->alive()) hurt(*g, t.value);
                return;
            case TaskKind::Charge:
                if (g->charge_gen != t.gen || g->removed) return;
                if (g->stamina < 20) ++g->stamina;
                if (g->stamina < 20)
                    schedule(uint32_t(g->charge_step), Task{TaskKind::Charge, g->id, g->charge_gen, {}, 0});
                else if (g->flee_id) {
                    g->follow_id = g->flee_id;
                    g->flee_id = 0;
                    if (!busy(*g)) check_idle(*g);
                }
                return;
            case TaskKind::ToyTick:
                if (g->toy_gen == t.gen && g->toy_time > 0) {
                    --g->toy_time;
                    schedule(uint32_t(t.value), Task{TaskKind::ToyTick, g->id, g->toy_gen, {}, t.value});
                }
                return;
            case TaskKind::ToyTravel:
                if (g->toy_gen == t.gen && g->alive()) travel_toy(*g);
                return;
            case TaskKind::ToyBreak:
                if (g->toy_gen == t.gen && g->alive()) break_toy(*g);
                return;
            case TaskKind::FinishToy:
                if (g->toy_gen == t.gen && g->alive()) finish_toy(*g);
                return;
            case TaskKind::Fly:
                // MoveController.fly: Flugzeit sinkt, bei 0 sind die Flügel weg und die Kachel zählt.
                if (g->fly_gen == t.gen && g->flying && g->alive()) {
                    if (--g->flight > 0) {
                        schedule(kFlyRate, Task{TaskKind::Fly, g->id, g->fly_gen, {}, 0});
                    } else {
                        g->flying = false;
                        g->tool.clear();
                        g->rate = 600;
                        if (!check_tile_death(*g) && !busy(*g)) check_idle(*g);
                    }
                }
                return;
            case TaskKind::ConversionHurt:
                // Alle kConversionTick Leben abziehen, solange der Grunt das Powerup trägt.
                if (g->powerup_gen == t.gen && g->powerup == "CONVERSION" && g->alive()) {
                    g->health = std::max(0, g->health - kConversionDamage);
                    if (g->health == 0)
                        goo(*g);
                    else
                        schedule(kConversionTick, Task{TaskKind::ConversionHurt, g->id, g->powerup_gen, {}, 0});
                }
                return;
            case TaskKind::KnockBackDone:
                // Angekommen; das Zucken (Struck) läuft weiter.
                if (g->alive() && g->moving && g->move_to == t.pos && g->move_start + kKnockBack == now) {
                    g->tile = g->move_to;
                    g->moving = false;
                    // Nur Tod, Loch und tödliches Wasser sofort. Stacheln und das Einsteigen mit dem Schwimmreifen
                    // prüft das Ende des Zuckens, sonst begänne das Ein- und Aussteigen zweimal.
                    if (has(g->tile, kTraitDeath | kTraitHole) ||
                        (has(g->tile, kTraitWater) && !is_water_tool(g->tool)))
                        check_tile_death(*g);
                }
                return;
            case TaskKind::EndPowerup:
                if (g->powerup_gen == t.gen) {
                    g->powerup.clear();
                    g->rate = tool_info(g->tool).rate;
                }
                return;
            default:
                break;
        }
        if (g->gen != t.gen) return;  // abgebrochen
        if (t.kind == TaskKind::DeathDone) {
            death_done(*g);
            return;
        }
        if (!g->alive() || g->exiting) return;
        switch (t.kind) {
            case TaskKind::FinishMove:
                finish_move(*g);
                break;
            case TaskKind::FinishStruck:
                if (g->stamina < 20) flee(*g, g->follow_id);  // AIController.onStruck
                if (g->moving) {  // Rutschen nach dem Handschuh (AttackController.finishStruck)
                    g->tile = g->move_to;
                    g->moving = false;
                }
                set_idle(*g);
                check_idle(*g);
                break;
            case TaskKind::FinishEntrance:
            case TaskKind::FinishTool:
                set_idle(*g);
                check_idle(*g);
                break;
            case TaskKind::FinishPickup:
                finish_pickup(*g);
                break;
            case TaskKind::EnterWater:
                g->tool = "TOOBWATER";
                g->rate = tool_info(g->tool).rate;
                set_idle(*g);
                check_idle(*g);
                break;
            case TaskKind::ExitWater:
                g->tool = "TOOB";
                g->rate = tool_info(g->tool).rate;
                set_idle(*g);
                check_idle(*g);
                break;
            case TaskKind::Unfreeze:
                g->death_kind = "UNFREEZE";
                set_action(*g, GruntAction::Death);
                schedule_grunt(*g, kUnfreezeDuration, TaskKind::FinishUnfreeze);
                break;
            case TaskKind::FinishUnfreeze:
                g->frozen = false;
                g->death_kind.clear();
                set_idle(*g);
                check_idle(*g);
                break;
            case TaskKind::ToolBreak:
                tool_break(*g, t.pos);
                break;
            case TaskKind::ToolDig:
                tool_dig(*g, t.pos, t.value);
                break;
            case TaskKind::WalkRetry:
            case TaskKind::Think:
                check_idle(*g);
                break;
            case TaskKind::AttackHit:
                attack_hit(*g, t.value);
                break;
            case TaskKind::SpawnProjectile:
                spawn_projectile(*g, t.pos, t.value);
                break;
            case TaskKind::FinishRanged:
                finish_ranged(*g, t.value);
                break;
            case TaskKind::LightFuse: {
                int32_t x = 0, y = 0;
                position(*g, x, y);
                sound("GRUNTZ/SOUNDZ/BOMBGRUNT/BOMBZGRUNTI3B", x, y);
                schedule_grunt(*g, kBombDelay, TaskKind::StartRun, t.pos);
                break;
            }
            case TaskKind::StartRun:
                voice(*g, "VOICES/GRUNTZ/BOMBGRUNT/ITEM", {"A", "B", "C", "D", "E", "F", "G", "H", "I"});
                g->running = true;
                g->run_from = g->tile;
                g->run_to = t.pos;
                if (g->ai == "Bomber")
                    if (const Grunt* e = find_grunt(g->enemy_id))
                        if (e->alive()) g->run_to = e->occupied();
                run_step(*g);
                break;
            case TaskKind::FinishSpy:
                finish_spy(*g);
                break;
            case TaskKind::FinishWand:
                finish_wand(*g);
                break;
            case TaskKind::StartSuck:
                start_suck(*g, t.value);
                break;
            case TaskKind::FinishTeleport:
                finish_teleport(*g, t.pos);
                break;
            case TaskKind::FinishSuck:
                finish_suck(*g, t.value);
                break;
            case TaskKind::FinishBrick:
                finish_brick(*g, t.pos);
                break;
            case TaskKind::PlaceTimeBomb:
                charge_stamina(*g, kStepCost);
                spawn_time_bomb(t.pos, kSlowBomb);
                set_idle(*g);
                check_idle(*g);
                break;
            case TaskKind::FinishAttack:
                set_action(*g, GruntAction::AttackIdle);
                flee(*g, t.value);
                check_idle(*g);
                break;
            default:
                break;
        }
    }

    void step() {
        now += kStepMs;
        while (!tasks.empty() && tasks.begin()->first.first <= now) {
            const Task t = tasks.begin()->second;
            tasks.erase(tasks.begin());
            run(t);
        }
        for (Projectile& p : projectiles) draw_projectile(p);
    }

#include "game/game_battle.inc"

    // ---- Aufbau ----
    void build_asset_index(const GameData& data) {
        auto waves = std::make_shared<std::set<std::string>>();
        for (const std::vector<RezEntry>* files : data.file_lists()) {
            for (const RezEntry& e : *files) {
                const std::string& p = e.path;
                if (p.size() > 4 && p.compare(p.size() - 4, 4, ".WAV") == 0) waves->insert(p);
            }
        }
        wav_paths = std::move(waves);
        // Bildersätze der Gegenstände: GAME/IMAGEZ/INGAMEICONZ/<ART>/<NAME>/FRAMEnnn.PID oder .../<NAME>.PID.
        const std::string prefix = "GAME/IMAGEZ/INGAMEICONZ/";
        for (const RezEntry& e : data.rez().entries()) {
            if (e.path.compare(0, prefix.size(), prefix) != 0) continue;
            std::string set = e.path.substr(0, e.path.size() - 4);
            const size_t slash = set.rfind('/');
            if (set.compare(slash + 1, 5, "FRAME") == 0) set = set.substr(0, slash);
            std::string ref = set.substr(std::string("GAME/IMAGEZ/").size());
            std::replace(ref.begin(), ref.end(), '/', '_');
            const std::string item = pickup_item_from_image(ref);
            if (!item.empty() && !item_images.count(item)) item_images[item] = set;
        }
    }

    // ATTRIBUTEZ [WarpStone] Level1 bis Level32: in Questz bestimmt die Levelnummer das Teil, auch bei sichtbaren
    // Steinen (vier Level je Gebiet, Teil 1 bis 4). Ohne Nummer (Training, Geheimlevel, eigene) gilt das Level.
    static std::string quest_warpstone(const std::string& item, int quest_level) {
        if (quest_level < 1 || quest_level > 32 || !starts_with(item, "WARPSTONE")) return item;
        return "WARPSTONEZ" + std::to_string((quest_level - 1) % 4 + 1);
    }

    void load(const GameData& data, const WwdLevel& level, int quest_level, uint32_t lead_ms) {
        build_asset_index(data);
        battle = level.name.find("Battlez") != std::string::npos;
        easy = easy && !battle;
        rules = std::make_shared<const TileRules>(level_area_number(level));
        const WwdPlane& plane = level.main_plane();
        if (plane.tile_width != kTileSize || plane.tile_height != kTileSize)
            throw std::runtime_error("Spiellogik: Hauptebene hat keine 32er Kacheln");
        w = plane.tiles_x;
        h = plane.tiles_y;
        tiles = plane.tiles;
        occ.assign(tiles.size(), 0);
        int32_t next_grunt = 1;
        for (size_t i = 0; i < plane.objects.size(); ++i) {
            const WwdObject& o = plane.objects[i];
            const TilePos p = gruntz::tile_at(o.x, o.y);
            if (!valid(p)) continue;
            const std::string& logic = o.logic;
            if (logic == "GruntStartingPoint") {
                // buildLogic.ts GruntStartingPoint: points = KI, powerup = Werkzeug, damage = Spielzeug,
                // smarts = Team, direction = Alarmweite.
                Grunt g;
                g.id = next_grunt++;
                g.wwd_index = int(i);
                g.team = o.smarts;
                g.ai = ai_name(o.points);
                const std::string forced = ai_tool(g.ai);
                g.tool = !forced.empty() ? forced : tool_from_index(o.powerup);
                g.toy = toy_from_index(o.damage);
                // Farbe wie Dizgruntled: Gegner ohne KI nach Team, sonst COLORS[points] (Spieler: ORANGE, vermutet).
                g.color = g.ai.empty() && g.team > 0 ? team_color_name(g.team) : color_name(o.points);
                g.alert_distance = o.direction;
                g.rate = tool_info(g.tool).rate;
                g.tile = p;
                g.guard = g.ai == "ObjectGuard" ? TilePos{o.min_x, o.max_x} : p;
                if (occ[size_t(index(p))]) continue;  // doppelter Startpunkt
                occ[size_t(index(p))] = g.id;
                if (g.team == 0) {
                    set_action(g, GruntAction::Entrance);
                    g.entrance_kind = "ONE";
                }
                grunts.push_back(g);
            } else if (logic == "InGameIcon") {
                ItemObj it;
                it.id = next_item_id++;
                it.wwd_index = int(i);
                it.tile = p;
                const std::string drawn = pickup_item_from_image(o.image_set);
                it.item = quest_warpstone(drawn, quest_level);
                if (it.item != drawn && item_images.count(it.item)) {  // anderes Teil als gezeichnet (Level 23)
                    ObjectChange c;
                    c.kind = ObjectChange::Kind::Recolor;
                    c.wwd_index = int(i);
                    c.image_set = item_images[it.item];
                    object_changes.push_back(c);
                }
                if (it.item == "SCROLL" || it.item == "WAND") it.spell = o.face_dir;
                if (item_type(it.item) == ItemType::Powerup) it.effect_ms = uint32_t(std::max(0, o.face_dir));
                // Megaphon: Gegenstand (points) und Reihenfolge (score) stehen am Megaphon selbst. Andere Chips tragen
                // in einigen Leveln Reste davon (Level 4, 21, 26: Health, Coin mit points), die zählen nicht.
                if (it.item == "MEGAPHONEZ" && !pickup_item(o.points).empty())
                    megaphone_items.emplace(o.score, pickup_item(o.points));
                items.push_back(it);
            } else if (logic == "CoveredPowerup") {
                ItemObj it;
                it.id = next_item_id++;
                it.wwd_index = int(i);
                it.tile = p;
                it.item = quest_warpstone(pickup_item(o.powerup), quest_level);
                it.hidden = true;
                it.reveal_tile = o.smarts;
                if (it.item == "SCROLL" || it.item == "WAND") it.spell = o.face_dir;
                if (item_type(it.item) == ItemType::Powerup) it.effect_ms = uint32_t(std::max(0, o.face_dir));
                if (it.item == "TOYBOX") {
                    it.toy = toy_from_index(o.points);  // buildLogic.ts: toy = points, team = score
                    it.team = o.score;
                } else {
                    add_megaphone_item(o);
                }
                items.push_back(it);
            } else if (logic == "ToobSpikez") {
                toob_spikes.insert(index(p));
            } else if (logic == "GruntPuddle") {
                // Farbe nach score (palette_color_name). Gezeichnet aus dem WWD (anim/object_anim).
                PuddleObj d;
                d.id = next_item_id++;
                d.wwd_index = int(i);
                d.tile = p;
                d.color = palette_color_name(o.score);
                puddles.push_back(d);
            } else if (logic == "StaticHazard") {
                // buildLogic.ts StaticHazard: Verzögerung points, Ruhezeit damage; ruht anfangs, wenn points > 0.
                HazardObj hz;
                hz.wwd_index = int(i);
                hz.tile = p;
                hz.delay = o.points;
                hz.period = o.damage;
                hazards.push_back(hz);
            } else if (logic == "SpotLight") {
                // buildLogic.ts SpotLight: Radius smarts (Kacheln), Umlauf damage * 2 ms, direction 1 = im
                // Uhrzeigersinn.
                SpotObj sp;
                sp.wwd_index = int(i);
                sp.tile = p;
                sp.radius = o.smarts;
                sp.rate = o.damage > 0 ? o.damage : 1000;
                sp.clockwise = o.direction == 1;
                spots.push_back(sp);
            } else if (logic == "RollingBall" || logic == "ObjectDropper") {
                // Richtung aus dem Bildverweis (letztes "_NORTH" usw.), speed = ms je Kachel (Kugel sonst 1000,
                // Flieger sonst 600). buildLogic.ts RollingBall, ObjectDropper.
                const size_t us = o.image_set.rfind('_');
                const std::string dir = us == std::string::npos ? std::string() : o.image_set.substr(us + 1);
                int dx = 0, dy = 0;
                if (dir == "NORTH")
                    dy = -1;
                else if (dir == "SOUTH")
                    dy = 1;
                else if (dir == "WEST")
                    dx = -1;
                else
                    dx = 1;
                if (logic == "RollingBall") {
                    BallObj b;
                    b.wwd_index = int(i);
                    b.at = p;
                    b.dx = dx;
                    b.dy = dy;
                    b.dir = dir.empty() ? "EAST" : dir;
                    b.rate = o.speed > 0 ? o.speed : 1000;
                    if (easy && o.smarts != 1) b.rate += 1000;
                    b.life = uint32_t((std::max)(0, o.points));
                    balls.push_back(b);
                } else {
                    DropperObj d;
                    d.wwd_index = int(i);
                    d.dir = dir.empty() ? "EAST" : dir;
                    droppers.push_back(d);
                    DropperObj& dd = droppers.back();
                    const int rate = o.speed > 0 ? o.speed : 600;
                    const int env = 3 * kTileSize;  // ENVELOPE
                    const double px = tile_center(p.x), py = tile_center(p.y);
                    dd.x0 = dx > 0 ? -env : dx < 0 ? w * kTileSize + env : px;
                    dd.x1 = dx > 0 ? w * kTileSize + env : dx < 0 ? -env : px;
                    dd.y0 = dy > 0 ? -env : dy < 0 ? h * kTileSize + env : py;
                    dd.y1 = dy > 0 ? h * kTileSize + env : dy < 0 ? -env : py;
                    const int count = dy ? h : w;
                    dd.duration = uint32_t(rate * (count + 6));
                    // Startet dort, wo das Objekt im Level steht (init: progress).
                    const double along = dy ? (dy > 0 ? py + env : h * kTileSize + env - py)
                                            : (dx > 0 ? px + env : w * kTileSize + env - px);
                    dd.start = 0 - uint32_t(along / ((count + 6) * double(kTileSize)) * dd.duration);
                }
            } else if (logic == "KitchenSlime") {
                // buildLogic.ts KitchenSlime: Rechteck von der Startkachel bis (speedX, speedY), speed ms je Kachel,
                // direction 0 = im Uhrzeigersinn.
                SlimeObj sl;
                sl.wwd_index = int(i);
                sl.at = p;
                sl.lo = TilePos{std::min(p.x, o.speed_x), std::min(p.y, o.speed_y)};
                sl.hi = TilePos{std::max(p.x, o.speed_x), std::max(p.y, o.speed_y)};
                sl.rate = o.speed > 0 ? o.speed : kSlimeRate;
                sl.clockwise = o.direction == 0;
                slimes.push_back(sl);
            } else if (logic == "VoiceTrigger") {
                // buildLogic.ts VoiceTrigger: Rechteck move_rect (Ausdehnung je Seite), Gruppe smarts - 811, Variante
                // health.
                static const char* const kGroups[] = {"CONFUSED", "SCARED", "TIMING"};
                const int group = o.smarts - 811;
                if (group >= 0 && group < 3) {
                    VoiceTriggerObj v;
                    v.tile = p;
                    v.left = o.move_rect.left;
                    v.top = o.move_rect.top;
                    v.right = o.move_rect.right;
                    v.bottom = o.move_rect.bottom;
                    v.voice = std::string("VOICES/AREATRIGGER/") + kGroups[group] + char('A' + o.health);
                    voice_triggers.push_back(v);
                }
            } else if (logic == "RainCloud" || logic == "UFO") {
                // buildLogic.ts: Weg = Startkachel und die Punkte aus den drei Rechtecken (left/top, right/bottom),
                // speed = ms je Kachel (sonst 1000), damage = Wartezeit am Punkt; UFO: faceDir = Drehzeit (sonst
                // 3000), direction 1 = im Uhrzeigersinn.
                MoverObj mv;
                mv.ufo = logic == "UFO";
                mv.wwd_index = int(i);
                mv.points.push_back(p);
                for (const WwdRect* rc : {&o.move_rect, &o.hit_rect, &o.attack_rect}) {
                    if (rc->left) mv.points.push_back(TilePos{rc->left, rc->top});
                    if (rc->right) mv.points.push_back(TilePos{rc->right, rc->bottom});
                }
                mv.rate = o.speed ? o.speed : 1000;
                mv.delay = o.damage;
                mv.rotate_rate = o.face_dir ? o.face_dir : 3000;
                mv.clockwise = o.direction == 1;
                movers.push_back(mv);
            } else if (logic == "Teleporter") {
                // buildLogic.ts Teleporter: Ziel speedX/speedY, smarts 1 = blau, sonst grün; offen.
                WormholeObj wh;
                wh.id = next_wormhole++;
                wh.wwd_index = int(i);
                wh.tile = p;
                wh.target = TilePos{o.speed_x, o.speed_y};
                wh.type = o.smarts == 1 ? "Blue" : "Green";
                wormholes.push_back(wh);
            } else if (logic == "SecretLevelTrigger") {
                secret_levels.push_back(
                    SecretLevelObj{p, tool_from_index(o.powerup), o.damage ? pickup_item(o.damage) : ""});
            } else if (logic == "SecretTeleporterTrigger" && !easy) {
                // buildLogic.ts: Eingang (score, points), Ausgang (powerup, damage), Ziel (speedX, speedY), Dauer
                // speed.
                WormholeTriggerObj t;
                t.tile = p;
                t.enter = TilePos{o.score, o.points};
                t.exit = TilePos{o.powerup, o.damage};
                t.target = TilePos{o.speed_x, o.speed_y};
                t.duration = uint32_t(o.speed);
                wormhole_triggers.push_back(t);
            } else if (logic == "GruntCreationPoint") {
                creation_points.push_back(CreationPointObj{p, battle ? o.smarts : o.points,
                                                           int(i)});  // buildLogic.ts: team = points; Battlez: smarts
            } else if (logic == "WayPoint") {
                waypoints.push_back(BattlePointObj{p, o.smarts});
            } else if (logic == "GuardPoint") {
                guardpoints.push_back(BattlePointObj{p, o.smarts});
            } else if (logic == "FortressFlag") {
                flags.push_back(FlagObj{int(i), p, o.smarts, o.smarts});
            } else if (logic == "InGameText") {
                ItemObj it;
                it.id = next_item_id++;
                it.wwd_index = int(i);
                it.tile = p;
                it.item = "HELPBOX";
                it.help = true;
                it.help_text = o.smarts;
                items.push_back(it);
            } else if (logic == "TileTrigger" || logic == "TileSecretTrigger") {
                // buildLogic.ts: points = Verzögerung, damage = Dauer, health = Rückstellzeit (TileTrigger),
                // smarts = feste Kachel (TileSecretTrigger).
                TriggerObj t;
                t.tile = p;
                t.delay = o.points;
                t.duration = o.damage;
                if (logic == "TileTrigger")
                    t.release = o.health > 0 ? o.health : o.damage;
                else
                    t.set_tile = o.smarts;
                t.links = read_links(o);
                for (const TilePos& l : t.links) links[index(l)].push_back(LinkRef{false, triggers.size()});
                if (logic == "TileSecretTrigger")
                    for (const TilePos& l : t.links) secret_switch_tiles.insert(index(l));
                triggers.push_back(t);
            } else if (logic == "TileTriggerSwitch") {
                SwitchObj s;
                s.tile = p;
                s.item = o.smarts;
                s.links = read_links(o);
                switches.push_back(s);
            } else if (logic == "CheckpointTrigger") {
                CheckpointObj c;
                c.wwd_index = int(i);
                c.tile = p;
                c.links = read_links(o);
                for (const TilePos& l : c.links) links[index(l)].push_back(LinkRef{true, checkpoints.size()});
                checkpoints.push_back(c);
            } else if (logic == "GiantRock") {
                // buildLogic.ts GiantRock: 9 Kacheln nach dem Bruch aus move/hit/attack_rect (je left, top, right),
                // powerup = Gegenstand darunter.
                GiantRockObj r;
                r.center = p;
                const WwdRect* rc[3] = {&o.move_rect, &o.hit_rect, &o.attack_rect};
                for (int k = 0; k < 3; ++k) {
                    r.tiles[k * 3 + 0] = rc[k]->left;
                    r.tiles[k * 3 + 1] = rc[k]->top;
                    r.tiles[k * 3 + 2] = rc[k]->right;
                }
                r.item = quest_warpstone(pickup_item(o.powerup), quest_level);
                add_megaphone_item(o);
                rocks.push_back(r);
            } else if (logic == "Brickz") {
                BrickzObj b;
                b.tile = p;
                b.value = "";
                brickz.push_back(b);
            } else if (logic == "ExitTrigger") {
                forts.push_back(FortObj{p, o.smarts, o.smarts, true, int(i)});
            }
        }
        // Ziegelstapel aus der Kachel ablesen (BrickzController.restore).
        for (BrickzObj& b : brickz) {
            const std::string& type = rules->type_name(tile_at(b.tile));
            if (starts_with(type, "BRICKZ_")) b.value = type.substr(7);
        }
        // Easy Mode: keine Geheimbuchstaben (FUN_00495A30).
        if (easy)
            for (ItemObj& it : items)
                if (it.item.size() == 7 && starts_with(it.item, "SECRET")) remove_item(it);
        // Secretz des Levels. Ein geheimer Schalter kann verdeckt liegen: dann trägt seine Kachel das Merkmal noch
        // nicht, aber ein TileSecretTrigger nennt ihn.
        has_secret_teleporter = !wormhole_triggers.empty();
        // Schalter, die unten beginnen, gelten als gedrückt (SwitchController.init).
        for (SwitchObj& s : switches) {
            const uint64_t tr = traits_at(s.tile);
            if ((tr & kTraitSecretSwitch) || secret_switch_tiles.count(index(s.tile))) has_secret_switch = true;
            if (tr & kTraitLowSwitch) {
                if (tr & kTraitOrangeSwitch) s.disabled = true;
                s.pressed = true;
            }
        }
        for (int32_t y = 0; y < h; ++y)
            for (int32_t x = 0; x < w; ++x)
                if (has(TilePos{x, y}, kTraitRedPyramid)) red_pyramids.push_back(TilePos{x, y});
        // Selbstlaufende Brücken und Fallen rechnen im Original aus der Levelzeit seit dem Laden (Gruntz.exe
        // FUN_00512aa0, FUN_004fc1e0); alles andere bewegt sich erst ab dem Levelstart. Battlez ist nicht geprüft.
        const uint32_t lead = battle ? 0 : lead_ms;
        // Selbstlaufende Auslöser (TriggerController.init).
        for (size_t i = 0; i < triggers.size(); ++i) {
            TriggerObj& t = triggers[i];
            if (!has(t.tile, kTraitAuto)) continue;
            if (uint32_t(t.delay) > lead) {
                schedule(uint32_t(t.delay) - lead, Task{TaskKind::TriggerLoop, int32_t(i), ++t.gen_loop, {}, 0});
                continue;
            }
            uint32_t elapsed = lead - uint32_t(t.delay);
            if (t.duration && t.release) elapsed %= uint32_t(t.duration + t.release);
            trigger_loop(i, elapsed);
        }
        // Fallen und Scheinwerfer starten (StaticHazardController.init, SpotLightController.init).
        for (size_t i = 0; i < hazards.size() && !easy; ++i) hazard_start(i, lead);
        for (size_t i = 0; i < spots.size(); ++i) {
            int32_t x = 0, y = 0;
            spot_position(spots[i], 0, x, y);
            // Über allem wie im Original (z 850000, Gruntz y + 100000).
            replace_visual(spots[i].wwd_index, spots[i].visual, x, y, "AREA5/IMAGEZ/SPOTLIGHT", "", "brighten", 2);
            spot_check(i);
        }
        for (size_t i = 0; i < slimes.size(); ++i) {
            slime_target(slimes[i]);
            slime_tick(i);
        }
        for (size_t i = 0; i < balls.size(); ++i) {
            BallObj& b = balls[i];
            ball_visual(b, "", area_dir() + "/IMAGEZ/ROLLINGBALL/" + b.dir);
            Facing f = Facing::South;
            if (TileRules::arrow_direction(tile_at(b.at), f)) facing_delta(f, b.dx, b.dy);
            b.next = TilePos{b.at.x + b.dx, b.at.y + b.dy};
            if (ball_check_tile(i, b.at)) continue;
            // points: lifetime in ms since loading, not a start delay (RollingBall 0x004af810, FUN_004b0130).
            if (b.life > 0)
                schedule(b.life > lead ? b.life - lead : 0, Task{TaskKind::BallExplode, int32_t(i), 0, {}, 0});
            ball_tick(i);
            schedule(uint32_t(b.rate), Task{TaskKind::BallMove, int32_t(i), 0, {}, 0});
        }
        for (size_t i = 0; i < droppers.size(); ++i) {
            DropperObj& d = droppers[i];
            replace_visual(d.wwd_index, d.visual, int32_t(d.x0), int32_t(d.y0),
                           area_dir() + "/IMAGEZ/OBJECTDROPPER/" + d.dir, area_dir() + "/ANIZ/OBJECTDROPPER.ANI", "@50",
                           2);
            dropper_tick(i);
        }
        for (size_t i = 0; i < movers.size(); ++i) {
            MoverObj& m = movers[i];
            const int32_t x = tile_center(m.points[0].x), y = tile_center(m.points[0].y);
            const std::string& images = plane.objects[size_t(m.wwd_index)].image_set;
            if (m.ufo) {
                replace_visual(m.wwd_index, m.visual, x, y, level.resolve_image_set(images),
                               area_dir() + "/ANIZ/UFO.ANI", "@50", 2);
                for (int32_t& l : m.light) {
                    int none = -1;
                    replace_visual(none, l, x, y, "AREA8/IMAGEZ/SPOTLIGHT", "", "brighten", 2);
                }
                schedule(uint32_t(m.rotate_rate), Task{TaskKind::UfoRotate, int32_t(i), 0, {}, 0});
            } else {
                replace_visual(m.wwd_index, m.visual, x, y, kCloudImages, kCloudAni, "darken", 1);
            }
            mover_tick(i);
        }
        // Eigene Grunts kommen durch ein Wurmloch (GruntController.init: Enter, TELEPORT_TIME).
        bool first = true;
        for (Grunt& g : grunts) {
            if (g.action == GruntAction::Entrance) {
                schedule_grunt(g, kTeleportTime, TaskKind::FinishEntrance);
                if (first) voice(g, voices_entry());
                first = false;
            } else {
                check_idle(g);
            }
        }
        tile_changes.clear();
        // Easy Mode: bröckelnde Brücken (261, 262) werden fest (FUN_00481010). Nach dem Leeren, das Bild braucht sie.
        for (size_t i = 0; easy && i < tiles.size(); ++i)
            if (tiles[i] == 261 || tiles[i] == 262)
                set_tile(TilePos{int(i) % w, int(i) / w}, tiles[i] == 261 ? 257 : 259);
    }
};

Game::Game() : impl_(std::make_unique<Impl>()) {}

std::shared_ptr<const Game::Impl> Game::snapshot() const {
    auto s = std::make_shared<Impl>(*impl_);
    s->events.clear();
    s->tile_changes.clear();
    s->object_changes.clear();
    return s;
}

void Game::restore(const std::shared_ptr<const Impl>& s) {
    if (s) impl_ = std::make_unique<Impl>(*s);
}
Game::~Game() = default;

bool Game::easy() const {
    return impl_->easy;
}

void Game::load(const GameData& data, const WwdLevel& level, int quest_level, uint32_t lead_ms) {
    impl_ = std::make_unique<Impl>();
    impl_->easy = easy_;
    impl_->load(data, level, quest_level, lead_ms);
}

bool Game::begin_command(GameCommand::Kind kind, int32_t a, int32_t b, int32_t c, int32_t d, bool add) {
    GameCommand g;
    g.time_ms = impl_->now;
    g.kind = kind;
    g.a = a;
    g.b = b;
    g.c = c;
    g.d = d;
    g.add = add;
    g.team = uint8_t(applying_ ? impl_->actor : local_team_);
    if (sink_ && !applying_) {
        sink_(g);
        return false;
    }
    impl_->actor = g.team;
    impl_->commands.push_back(g);
    return true;
}

bool Game::select(int32_t id, bool add) {
    Impl& m = *impl_;
    if (!begin_command(GameCommand::Kind::Select, id, 0, 0, 0, add)) return m.commandable(id, local_team_);
    if (!m.commandable(id, m.actor)) return false;
    if (!add) m.sel().clear();
    if (std::find(m.sel().begin(), m.sel().end(), id) == m.sel().end()) m.sel().push_back(id);
    m.reply(*m.find_grunt(id), voices_select());
    return true;
}

bool Game::deselect(int32_t id) {
    Impl& m = *impl_;
    if (!begin_command(GameCommand::Kind::Deselect, id)) {
        const std::vector<int32_t>& own = m.selection[local_team_];
        return std::find(own.begin(), own.end(), id) != own.end();
    }
    const auto it = std::find(m.sel().begin(), m.sel().end(), id);
    if (it == m.sel().end()) return false;
    m.sel().erase(it);
    return true;
}

bool Game::stop_selection() {
    Impl& m = *impl_;
    if (!begin_command(GameCommand::Kind::Stop)) return !m.selection[local_team_].empty();
    bool any = false;
    for (const int32_t id : m.sel()) {
        if (!m.commandable(id, m.actor)) continue;
        Grunt* g = m.find_grunt(id);
        g->walking = false;
        g->enemy_id = 0;
        g->walk_retries = 0;
        g->walk_use_tool = g->walk_use_toy = g->cast_wand = false;
        any = true;
    }
    return any;
}

bool Game::discard_slot(int slot) {
    Impl& m = *impl_;
    if (!begin_command(GameCommand::Kind::Shred, slot))
        return slot >= 0 && slot < 12 && !m.slots[local_team_][slot].empty();
    if (slot < 0 || slot >= 12 || m.slots[m.actor][slot].empty()) return false;
    m.slots[m.actor][slot].clear();
    return true;
}

bool Game::select_at(int32_t x, int32_t y, bool add) {
    const Impl& m = *impl_;
    const TilePos p = tile_at(x, y);
    for (const Grunt& g : m.grunts) {
        if (g.team != local_team_ || !g.alive() || g.exiting) continue;
        int32_t gx = 0, gy = 0;
        m.position(g, gx, gy);
        if (tile_at(gx, gy) == p || g.occupied() == p) return select(g.id, add);
    }
    return false;  // Auswahl bleibt: ein Klick daneben ist ein Befehl (command_use/command_move)
}

int Game::select_rect(int32_t x0, int32_t y0, int32_t x1, int32_t y1, bool add) {
    Impl& m = *impl_;
    const int32_t l = std::min(x0, x1), r = std::max(x0, x1), t = std::min(y0, y1), b = std::max(y0, y1);
    const bool run = begin_command(GameCommand::Kind::SelectRect, x0, y0, x1, y1, add);
    const int team = run ? m.actor : local_team_;
    if (run && !add) m.sel().clear();
    int n = 0;
    for (const Grunt& g : m.grunts) {
        if (g.team != team || !g.alive() || g.exiting) continue;
        int32_t gx = 0, gy = 0;
        m.position(g, gx, gy);
        if (gx < l || gx > r || gy < t || gy > b) continue;
        if (run && std::find(m.sel().begin(), m.sel().end(), g.id) == m.sel().end()) m.sel().push_back(g.id);
        ++n;
    }
    if (run && n) m.reply(*m.find_grunt(m.sel().front()), voices_select());
    return n;
}

void Game::clear_selection() {
    if (begin_command(GameCommand::Kind::ClearSelection)) impl_->sel().clear();
}
std::vector<int32_t> Game::selection() const {
    return impl_->selection[local_team_];
}

namespace {
bool issue(Game::Impl& m, int32_t x, int32_t y, bool use_tool, bool use_toy = false) {
    if (m.state != GameState::Running) return false;
    const TilePos target = tile_at(x, y);
    if (!m.valid(target)) return false;
    Grunt* enemy = m.grunt_on(target);
    if (enemy && (enemy->team == m.actor || !enemy->alive())) enemy = nullptr;
    if (enemy) use_tool = true;
    if (use_toy) use_tool = true;  // Spielzeug: neben das Ziel (Gegner oder Kachel für die Kiste)
    Grunt* first = nullptr;
    for (const int32_t id : m.sel()) {
        if (!m.commandable(id, m.actor)) continue;
        Grunt* g = m.find_grunt(id);
        // Zauberstab und Warpstein greifen nicht an: der Grunt geht nur neben den Gegner.
        const bool no_swing = enemy && !use_toy && m.harmless(*g);
        const Grunt* victim = no_swing ? nullptr : enemy;
        const bool tool = use_tool && !no_swing;
        bool found = false;
        m.plan(*g, g->moving ? g->move_to : g->tile, target, tool, kIgnoreGrunts, found);
        const bool ranged = tool && !use_toy && (victim || g->tool != "WINGZ");
        if (!found && (!ranged || !m.can_use_ranged(*g, target))) continue;
        g->walking = true;
        g->strike_back = false;
        g->walk_target = target;
        g->walk_use_tool = tool && !use_toy;
        g->walk_use_toy = use_toy;
        g->cast_wand = false;
        g->enemy_id = victim ? victim->id : 0;
        g->walk_retries = 0;
        if (!first) first = g;
        if (g->action == GruntAction::Play && g->play_own) m.stop_toy(*g);
        if (!m.busy(*g)) m.restart(*g);
    }
    if (first)
        m.reply(*first, enemy ? voices_attack_command() : voices_good_command());
    else if (!m.sel().empty())
        if (const Grunt* g = m.find_grunt(m.sel().front())) m.reply(*g, voices_bad_command());
    return first != nullptr;
}
}  // namespace

bool Game::command_move(int32_t x, int32_t y) {
    if (!begin_command(GameCommand::Kind::Move, x, y)) return !impl_->selection[local_team_].empty();
    return issue(*impl_, x, y, kNoTool);
}
bool Game::command_use(int32_t x, int32_t y) {
    if (!begin_command(GameCommand::Kind::Use, x, y)) return !impl_->selection[local_team_].empty();
    return issue(*impl_, x, y, kUseTool);
}

const std::vector<GameCommand>& Game::commands() const {
    return impl_->commands;
}

void Game::apply(const GameCommand& c) {
    if (c.team > 3) return;
    applying_ = true;
    impl_->actor = c.team;
    switch (c.kind) {
        case GameCommand::Kind::Select:
            select(c.a, c.add);
            break;
        case GameCommand::Kind::SelectRect:
            select_rect(c.a, c.b, c.c, c.d, c.add);
            break;
        case GameCommand::Kind::ClearSelection:
            clear_selection();
            break;
        case GameCommand::Kind::Move:
            command_move(c.a, c.b);
            break;
        case GameCommand::Kind::Use:
            command_use(c.a, c.b);
            break;
        case GameCommand::Kind::Toy:
            command_toy(c.a, c.b);
            break;
        case GameCommand::Kind::GiveSlot:
            give_slot(c.a, c.b);
            break;
        case GameCommand::Kind::DropGrunt:
            drop_cooked_grunt(TilePos{c.a, c.b}, (std::max)(0, c.c) - 1);
            break;
        case GameCommand::Kind::Cast:
            command_cast();
            break;
        case GameCommand::Kind::Destruct:
            command_destruct();
            break;
        case GameCommand::Kind::Deselect:
            deselect(c.a);
            break;
        case GameCommand::Kind::Stop:
            stop_selection();
            break;
        case GameCommand::Kind::Shred:
            discard_slot(c.a);
            break;
        case GameCommand::Kind::Resign:
            resign();
            break;
        default:
            apply_mod_command(c);
            break;
    }
    applying_ = false;
}

bool Game::resign() {
    if (!begin_command(GameCommand::Kind::Resign)) return true;
    return impl_->resign(impl_->actor);
}

void Game::set_local_team(int team) {
    local_team_ = std::max(0, std::min(3, team));
}

int Game::winner() const {
    return impl_->battle_winner;
}

bool Game::is_human(int team) const {
    return impl_->human(team);
}

bool Game::valid_command(const GameCommand& c) const {
    const Impl& m = *impl_;
    if (c.team > 3) return false;
    static constexpr int32_t kFar = 1 << 20;  // Auswahlrahmen dürfen über den Levelrand reichen
    const auto pixel = [&](int32_t x, int32_t y) {
        return x >= 0 && y >= 0 && x < m.w * kTileSize && y < m.h * kTileSize;
    };
    const auto near_level = [](int32_t v) { return v > -kFar && v < kFar; };
    switch (c.kind) {
        case GameCommand::Kind::Move:
        case GameCommand::Kind::Use:
        case GameCommand::Kind::Toy:
            return pixel(c.a, c.b);
        case GameCommand::Kind::SelectRect:
            return near_level(c.a) && near_level(c.b) && near_level(c.c) && near_level(c.d);
        case GameCommand::Kind::Select:
        case GameCommand::Kind::Deselect:
            return c.a > 0;
        case GameCommand::Kind::GiveSlot:
            return c.a >= 0 && c.a < 12 && c.b > 0;
        case GameCommand::Kind::Shred:
            return c.a >= 0 && c.a < 12;
        case GameCommand::Kind::DropGrunt:
            return m.valid(TilePos{c.a, c.b}) && c.c >= 0 && c.c <= kOvens;
        case GameCommand::Kind::ClearSelection:
        case GameCommand::Kind::Stop:
        case GameCommand::Kind::Cast:
        case GameCommand::Kind::Resign:
            return true;
        case GameCommand::Kind::Destruct:
            return !m.battle;
        default:
            return false;
    }
}

namespace {
// FNV-1a über die Werte des Spielzustands.
struct StateHash {
    uint32_t h = 2166136261u;
    void u(uint32_t v) {
        for (int i = 0; i < 4; ++i) {
            h ^= (v >> (8 * i)) & 255u;
            h *= 16777619u;
        }
    }
    void i(int64_t v) { u(uint32_t(v)); }
    void s(const std::string& t) {
        u(uint32_t(t.size()));
        for (const char c : t) {
            h ^= uint8_t(c);
            h *= 16777619u;
        }
    }
    void p(TilePos t) {
        i(t.x);
        i(t.y);
    }
};
}  // namespace

uint32_t Game::checksum() const {
    const Impl& m = *impl_;
    StateHash f;
    f.u(m.now);
    f.u(m.acc);
    f.u(m.rng);
    f.u(uint32_t(m.seq));
    f.u(uint32_t(m.tasks.size()));
    f.i(m.next_item_id);
    for (const int32_t t : m.tiles) f.i(t);
    for (const Grunt& g : m.grunts) {
        f.i(g.id);
        f.i(g.team);
        f.p(g.tile);
        f.p(g.move_to);
        f.p(g.walk_target);
        f.i(int(g.moving) | int(g.walking) << 1 | int(g.dying) << 2 | int(g.removed) << 3 | int(g.exiting) << 4);
        f.i(int(g.action));
        f.i(g.health);
        f.i(g.stamina);
        f.i(g.enemy_id);
        f.u(g.gen);
        f.u(g.move_start);
        f.u(g.action_start);
        f.s(g.tool);
        f.s(g.toy);
        f.s(g.powerup);
        f.s(g.ai);
    }
    for (const ItemObj& it : m.items) {
        f.i(it.id);
        f.i(int(it.present) | int(it.hidden) << 1);
        f.p(it.tile);
        f.i(it.team);
        f.s(it.item);
        f.s(it.toy);
    }
    for (const auto& d : m.puddles) f.p(d.tile);
    for (const auto& c : m.creation_points) f.i(c.team);
    for (const FortObj& c : m.forts) f.i(c.owner * 2 + int(c.active));
    for (const auto& c : m.projectiles) {
        f.i(c.id);
        f.i(c.owner);
    }
    for (const auto& c : m.timebombs) f.p(c.tile);
    for (const auto& c : m.wormholes) f.p(c.tile);
    for (const auto& c : m.balls) f.p(c.at);
    for (const auto& c : m.slimes) f.p(c.at);
    for (const BrickzObj& b : m.brickz) {
        f.p(b.tile);
        f.s(b.value);
    }
    for (const SwitchObj& w : m.switches) f.i(int(w.pressed) | int(w.disabled) << 1);
    for (int t = 0; t < 4; ++t) {
        const Impl::BattleTeam& b = m.bt[t];
        f.i(int(b.in_game) | int(b.defeated) << 1);
        f.i(b.difficulty);
        f.i(b.well);
        f.i(b.forts);
        f.i(b.kills);
        f.i(b.made);
        for (const uint32_t o : b.oven_done) f.u(o);
        for (const uint32_t c : b.curse_until) f.u(c);
        f.i(m.goo_count[t]);
        f.i(int(m.cooking[t]));
        for (const bool o : m.ovens[t]) f.i(o);
        for (const int32_t id : m.selection[t]) f.i(id);
        for (const std::string& item : m.slots[t]) f.s(item);
    }
    f.i(m.battle_winner);
    f.i(int(m.battle_over));
    return f.h;
}

bool Game::command_toy(int32_t x, int32_t y) {
    Impl& m = *impl_;
    if (!begin_command(GameCommand::Kind::Toy, x, y)) return m.selection[local_team_].size() == 1;
    if (m.state != GameState::Running || m.sel().size() != 1) return false;
    Grunt* g = m.find_grunt(m.sel().front());
    if (!g || g->team != m.actor || !g->alive() || g->toy.empty()) return false;
    // Klick auf den Grunt selbst: er spielt selbst (InputController.useDragItem, own).
    if (tile_at(x, y) == g->tile && !m.busy(*g)) {
        const std::string toy = g->toy;
        if (toy != "SCROLL") g->toy.clear();
        m.interrupt(*g);
        m.play_toy(*g, toy, g->spell, kOwnToy);
        return true;
    }
    if (g->toy == "SCROLL") return false;  // Spielhilfe "Scrollz": nur selbst lesen
    return issue(m, x, y, kNoTool, kUseToy);
}

bool Game::command_cast() {
    Impl& m = *impl_;
    if (!begin_command(GameCommand::Kind::Cast)) return m.selection[local_team_].size() == 1;
    if (m.state != GameState::Running || m.sel().size() != 1) return false;
    Grunt* g = m.find_grunt(m.sel().front());
    if (!g || g->team != m.actor || !g->alive() || g->exiting || g->tool != "WAND") return false;
    if (g->stamina < 20) {
        m.reply(*g, voices_bad_command());
        return false;
    }
    g->walking = false;
    g->enemy_id = 0;
    g->walk_use_tool = g->walk_use_toy = false;
    g->cast_wand = true;
    if (g->action == GruntAction::Play && g->play_own) m.stop_toy(*g);
    if (!m.busy(*g)) m.restart(*g);
    return true;
}

bool Game::command_destruct() {
    Impl& m = *impl_;
    if (!begin_command(GameCommand::Kind::Destruct)) return false;  // nur Questz, nie im Netzspiel
    if (m.state != GameState::Running || m.battle || m.actor != 0 || m.exit_started || m.destructing) return false;
    m.destructing = true;
    m.sel().clear();
    for (Grunt& g : m.grunts)
        if (g.team == 0 && g.alive()) m.explode(g);
    for (const FortObj& f : m.forts) {
        if (f.team != 0) continue;
        ObjectChange c;
        c.kind = ObjectChange::Kind::PlayExtra;
        c.wwd_index = f.wwd_index;
        c.image_set = "GRUNTZ/IMAGEZ/WARLORDZ/KING/DEATH";
        c.ani = "GRUNTZ/ANIZ/WARLORDZ/KING/DEATH.ANI";
        c.color = team_color_name(0);
        m.object_changes.push_back(c);
    }
    m.schedule(kDestructDelay, Task{TaskKind::DestructDone, 0, 0, {}, 0});
    return true;
}

bool Game::can_act(int32_t grunt_id, TilePos p, Aim aim) const {
    const Grunt* g = impl_->find_grunt(grunt_id);
    return g && g->team == local_team_ && impl_->can_act(*g, p, aim);
}

int Game::tool_range(int32_t grunt_id) const {
    const Grunt* g = impl_->find_grunt(grunt_id);
    const RangedInfo* r = g ? ranged_info(Impl::combat_tool(*g)) : nullptr;
    return r ? r->range : 0;
}

bool Game::creation_pad(TilePos p) const {
    return impl_->own_pad(p, local_team_);
}

std::vector<std::string> Game::machine_slots() const {
    return std::vector<std::string>(std::begin(impl_->slots[local_team_]), std::end(impl_->slots[local_team_]));
}

uint32_t Game::machine_slot_time(int slot) const {
    return slot >= 0 && slot < 12 ? impl_->slot_time[local_team_][slot] : 0;
}
std::string Game::next_megaphone_item() const {
    return impl_->next_megaphone_item();
}
int Game::goo(int team) const {
    return impl_->goo_count[(team < 0 ? local_team_ : team) & 3];
}
bool Game::oven(int index, int team) const {
    return index >= 0 && index < kOvens && impl_->ovens[(team < 0 ? local_team_ : team) & 3][index];
}

bool Game::give_slot(int slot, int32_t grunt_id) {
    Impl& m = *impl_;
    const bool run = begin_command(GameCommand::Kind::GiveSlot, slot, grunt_id);
    const int team = run ? m.actor : local_team_;
    if (slot < 0 || slot >= 12 || m.slots[team][slot].empty()) return false;
    Grunt* g = m.find_grunt(grunt_id);
    if (!g || !g->alive() || g->team != team || m.busy(*g))
        return false;  // InputController.pickupChip: nur ruhende Grunts
    if (g->tool.compare(0, 9, "WARPSTONE") == 0 && item_type(m.slots[team][slot]) == ItemType::Tool) return false;
    if (!run) return true;
    ItemObj it;
    it.item = m.slots[team][slot];
    it.tile = g->tile;
    m.slots[team][slot].clear();
    m.pickup(*g, it);
    return true;
}

bool Game::give_toy(int32_t grunt_id, const std::string& toy, int spell) {
    Grunt* g = impl_->find_grunt(grunt_id);
    if (!g || !g->alive() || !toy_info(toy)) return false;
    g->toy = toy;
    g->spell = spell;
    return true;
}

void Game::tick(uint32_t ms) {
    Impl& m = *impl_;
    m.acc += ms;
    while (m.acc >= kStepMs) {
        m.acc -= kStepMs;
        m.step();
    }
}

std::vector<GruntPose> Game::poses() const {
    const Impl& m = *impl_;
    std::vector<GruntPose> out;
    for (const Grunt& g : m.grunts) {
        if (g.removed) continue;
        GruntPose p;
        p.id = g.id;
        m.position(g, p.x, p.y);
        p.facing = g.facing;
        p.action = g.action;
        p.variant = g.variant;
        if (g.powerup == "DEATHTOUCH")
            p.tool = "REAPER";
        else if (g.powerup == "CONVERSION")
            p.tool = "HAREKRISHNA";
        else if (g.tool.empty())
            p.tool = "NORMAL";
        else if (starts_with(g.tool, "WARPSTONE"))
            p.tool = "WARPSTONE";
        else
            p.tool = g.tool;
        if (g.action == GruntAction::Play && !g.play_toy.empty()) p.tool = g.play_toy;
        p.color = g.color;
        // Fluch RANDOMCOLORZ (lokales Team verflucht): die Gruntz der anderen Teams tragen zufällige Farben (nur
        // Anzeige).
        if (m.battle && g.team != local_team_ && m.bt[local_team_].curse_until[2] > m.now)
            p.color = color_name(int32_t(((uint32_t(g.id) * 2654435761u) >> 12) % 15u));
        p.death_kind = g.action == GruntAction::Death ? g.death_kind : "";
        p.entrance_kind = g.action == GruntAction::Entrance ? g.entrance_kind : "";
        p.action_time_ms = int32_t(m.now - g.action_start);
        const std::vector<int32_t>& own = m.selection[local_team_];
        p.selected = std::find(own.begin(), own.end(), g.id) != own.end();
        p.health = g.health;
        p.stamina = g.stamina;
        p.held_toy = g.toy;
        // Eigenes Spiel hat kein Ende (außer beim Lesen einer Rolle), dann steht auch kein Balken.
        if (g.action == GruntAction::Play && !g.play_break && (!g.play_own || g.play_toy == "SCROLL"))
            p.toy_time = g.toy_time;
        if (g.flying) p.flight = g.flight;
        p.ghost = g.powerup == "GHOST";
        p.blink_off = g.alive() && m.now < g.safe_until && (m.now / kSafeBlink) % 2;
        out.push_back(p);
    }
    return out;
}

std::vector<TileChange> Game::take_tile_changes() {
    return std::move(impl_->tile_changes);
}
std::vector<ObjectChange> Game::take_object_changes() {
    return std::move(impl_->object_changes);
}
std::vector<GameEvent> Game::take_events() {
    return std::move(impl_->events);
}
GameState Game::state() const {
    const Impl& m = *impl_;
    // Battlez: Sieg oder Niederlage aus Sicht des lokalen Teams.
    if (m.battle && m.battle_started && m.state != GameState::Running)
        return m.battle_winner == local_team_ ? GameState::Won : GameState::Lost;
    return m.state;
}
uint32_t Game::time_ms() const {
    return impl_->now;
}

const TileRules& Game::rules() const {
    if (!impl_->rules) throw std::logic_error("Spiellogik: kein Level geladen");
    return *impl_->rules;
}
int32_t Game::tiles_x() const {
    return impl_->w;
}
int32_t Game::tiles_y() const {
    return impl_->h;
}
int32_t Game::tile(TilePos p) const {
    return impl_->tile_at(p);
}
uint64_t Game::traits(TilePos p) const {
    return impl_->traits_at(p);
}

namespace {
GruntInfo info_of(const Game::Impl& m, const Grunt& g) {
    GruntInfo i;
    i.id = g.id;
    i.team = g.team;
    i.tile = g.tile;
    i.tool = g.tool;
    i.toy = g.toy;
    i.powerup = g.powerup;
    i.ai = g.ai;
    i.health = g.health;
    i.stamina = g.stamina;
    i.alive = g.alive();
    i.busy = m.busy(g);
    i.action = g.action;
    return i;
}
}  // namespace

std::vector<GruntInfo> Game::grunts() const {
    std::vector<GruntInfo> out;
    for (const Grunt& g : impl_->grunts)
        if (!g.removed) out.push_back(info_of(*impl_, g));
    return out;
}

bool Game::grunt(int32_t id, GruntInfo& out) const {
    const Grunt* g = impl_->find_grunt(id);
    if (!g) return false;
    out = info_of(*impl_, *g);
    return true;
}

bool Game::fallen(int32_t grunt_id) const {
    for (const Grunt& g : impl_->grunts)
        if (g.id == grunt_id) return g.team == local_team_ && g.removed && !g.exiting;
    return false;
}

int32_t Game::grunt_at(TilePos p) const {
    const Impl& m = *impl_;
    return m.valid(p) ? m.occ[size_t(m.index(p))] : 0;
}

std::vector<Game::Item> Game::items() const {
    std::vector<Item> out;
    for (const ItemObj& it : impl_->items)
        if (it.present && !it.hidden) out.push_back(Item{it.id, it.wwd_index, it.tile, it.item});
    return out;
}

int Game::hidden_items() const {
    int n = 0;
    for (const ItemObj& it : impl_->items)
        if (it.present && it.hidden) ++n;
    return n;
}

int Game::coins() const {
    return impl_->coins;
}
Game::QuestStats Game::quest_stats() const {
    const Impl& m = *impl_;
    QuestStats s;
    s.tools = m.found_tools;
    s.toys = m.found_toys;
    s.powerups = m.found_powerups;
    s.secrets = int(m.found_secret_switch) + int(m.found_secret_teleporter);
    s.secrets_total = int(m.has_secret_switch) + int(m.has_secret_teleporter);
    s.survivors = m.survivors;
    return s;
}

std::string Game::secret_letters() const {
    return impl_->letters;
}
size_t Game::missing_assets() const {
    return impl_->missing;
}

std::vector<TilePos> Game::find_path(int32_t grunt_id, TilePos to, bool use_tool) const {
    const Impl& m = *impl_;
    const Grunt* g = m.find_grunt(grunt_id);
    if (!g) return {};
    bool found = false;
    return m.plan(*g, g->moving ? g->move_to : g->tile, to, use_tool, kIgnoreGrunts, found);
}

void Game::set_tile(TilePos p, int32_t t) {
    Impl& m = *impl_;
    if (!m.valid(p)) return;
    m.set_tile(p, t);
    m.update_tile(p);
}

bool Game::give_tool(int32_t grunt_id, const std::string& tool) {
    Grunt* g = impl_->find_grunt(grunt_id);
    if (!g || !g->alive()) return false;
    g->tool = tool;
    g->rate = tool_info(tool).rate;
    return true;
}

void Game::set_time_limit(uint32_t ms) {
    impl_->set_time_limit(ms);
}
uint32_t Game::time_left_ms() const {
    return impl_->time_limit_end > impl_->now ? impl_->time_limit_end - impl_->now : 0;
}
bool Game::drop_item(TilePos p, const std::string& item) {
    if (!impl_->valid(p)) return false;
    impl_->add_item(p, item);
    return true;
}
bool Game::set_health(int32_t grunt_id, int health) {
    Grunt* g = impl_->find_grunt(grunt_id);
    if (!g || !g->alive()) return false;
    g->health = std::max(1, std::min(20, health));
    return true;
}
bool Game::is_battle() const {
    return impl_->battle;
}
void Game::start_battle(const BattleSetup& setup) {
    impl_->start_battle(setup);
}
Game::BattleTeamInfo Game::battle_team(int team) const {
    BattleTeamInfo r;
    if (team < 0 || team > 3) return r;
    const Impl::BattleTeam& b = impl_->bt[team];
    r.in_game = b.in_game;
    r.defeated = b.defeated;
    r.difficulty = b.difficulty;
    r.grunts = impl_->alive_count(team);
    r.max_gruntz = b.max_gruntz;
    r.well = b.well;
    r.forts = b.forts;
    r.kills = b.kills;
    r.made = b.made;
    r.tools = b.tools;
    r.toys = b.toys;
    r.powerups = b.powerups;
    r.curses = b.curses;
    return r;
}
int Game::fort_owner(int group) const {
    for (const FortObj& f : impl_->forts)
        if (f.team == group) return f.owner;
    return -1;
}
int Game::curse_remaining(int team, int curse) const {
    if (team < 0 || team > 3 || curse < 0 || curse > 3) return 0;
    const uint32_t until = impl_->bt[team].curse_until[curse];
    return until > impl_->now ? int(until - impl_->now) : 0;
}
void Game::give_curse(int team, int curse, uint32_t ms) {
    if (team >= 0 && team < 4 && curse >= 0 && curse < 4) impl_->bt[team].curse_until[curse] = impl_->now + ms;
}

std::vector<Game::BallInfo> Game::rolling_balls() const {
    std::vector<BallInfo> out;
    for (const auto& b : impl_->balls)
        if (!b.dead) out.push_back({b.at, b.dx, b.dy, b.rate});
    return out;
}

std::vector<TilePos> Game::puddles() const {
    std::vector<TilePos> out;
    for (const Impl::PuddleObj& d : impl_->puddles) out.push_back(d.tile);
    return out;
}

int Game::cooked_grunts(int team) const {
    int n = 0;
    for (const bool oven : impl_->ovens[(team < 0 ? local_team_ : team) & 3]) n += oven;
    return n;
}

int32_t Game::drop_cooked_grunt(TilePos p, int from_oven) {
    Impl& m = *impl_;
    // 0: erster voller (alte Spielstände)
    if (!begin_command(GameCommand::Kind::DropGrunt, p.x, p.y, from_oven + 1))
        return m.own_pad(p, local_team_) && cooked_grunts() > 0 ? 1 : 0;  // Senke: nur "würde gehen"
    // InputController.dropGrunt: nur auf einen eigenen Erschaffungspunkt, ein Grunt dort wird zerquetscht.
    if (m.state != GameState::Running || m.destructing || !m.valid(p)) return 0;
    const int team = m.actor;
    bool* oven = nullptr;
    if (from_oven >= 0 && from_oven < kOvens && m.ovens[team][from_oven]) oven = &m.ovens[team][from_oven];
    for (bool& o : m.ovens[team])
        if (o && !oven) oven = &o;
    if (!m.own_pad(p, team) || !oven) return 0;
    *oven = false;
    m.start_cooking(team, p);  // ein voller Brunnen hat auf diesen Ofen gewartet
    if (Grunt* there = m.grunt_on(p)) m.squash(*there);
    Grunt g;
    g.id = m.next_grunt_id();
    g.team = team;
    g.color = team_color_name(team);
    g.tile = p;
    m.occ[size_t(m.index(p))] = g.id;
    m.set_action(g, GruntAction::Entrance);
    g.entrance_kind = "DROP";
    g.safe_until = m.now + kEntranceSafe;
    m.grunts.push_back(g);
    m.schedule_grunt(m.grunts.back(), kDropEntrance, TaskKind::FinishEntrance);
    return g.id;
}

bool Game::place_grunt(int32_t grunt_id, TilePos p, bool arrive) {
    Impl& m = *impl_;
    Grunt* g = m.find_grunt(grunt_id);
    if (!g || !g->alive() || g->moving || !m.valid(p)) return false;
    if (m.occ[size_t(m.index(p))] && m.occ[size_t(m.index(p))] != g->id) return false;
    m.occ[size_t(m.index(g->tile))] = 0;
    g->tile = p;
    m.occ[size_t(m.index(p))] = g->id;
    if (arrive) m.check_idle(*g);
    return true;
}

}  // namespace gruntz
