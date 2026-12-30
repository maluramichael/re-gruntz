#pragma once
// The class of the rules (Game::Impl). Private to engine/game/: only its files include this.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <map>
#include <memory>
#include <queue>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "assets/rez_archive.h"
#include "assets/world.h"
#include "game/game.h"
#include "game/game_objects.h"
#include "game/items.h"
#include "game/tile_rules.h"

namespace gruntz {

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
    bool time_expired = false;
    uint32_t lost_delay = 0;  // Game::lost_dialog_delay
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
    bool can_move_between(TilePos from, TilePos to) const;
    bool springable(TilePos p) const;
    static bool flies_over(const Grunt& g, uint64_t tr);
    bool can_move_to(const Grunt& g, TilePos from, TilePos to) const;
    static int32_t walk_offset(int32_t d, int64_t t, int rate);
    static uint32_t walk_duration(TilePos from, TilePos to, int rate);
    void position(const Grunt& g, int32_t& x, int32_t& y) const;
    static void face(Grunt& g, TilePos to);
    void set_action(Grunt& g, GruntAction a, int variant = 1) const;
    void exit_tile(Grunt& g);
    void enter_tile(Grunt& g, TilePos to, bool share = false);
    bool move(Grunt& g, TilePos to, bool forced = false);
    void finish_move(Grunt& g);
    // ---- Wegsuche (Dizgruntled Flood.ts, als A* von der Startkachel) ----
    bool passable(const Grunt& g, TilePos p, bool block_grunts, int32_t& extra, bool through = false) const;
    static bool breaker(const Grunt& g);
    bool gold_against_gauntletz(const Grunt& g, TilePos p) const;
    bool goal_adjacent(const Grunt& g, TilePos target, bool use_tool) const;
    std::vector<TilePos> plan(const Grunt& g, TilePos from, TilePos target, bool use_tool, bool block_grunts,
                              bool& found, bool through = false) const;
    bool untouchable(const Grunt& g) const;
    // ---- Ablauf eines Grunts (GruntController.checkIdle) ----
    static bool busy(const Grunt& g);
    void set_idle(Grunt& g);
    void check_idle(Grunt& g);
    void restart(Grunt& g);
    bool lights_at_once(const Grunt& g) const;
    bool continue_walk(Grunt& g);
    bool break_through(Grunt& g, TilePos target);
    bool time_bomb_near(const Grunt& g) const;
    // ---- Kachel unter dem Grunt (TileController.checkTile, checkTileDeath) ----
    bool check_tile(Grunt& g);
    ItemObj* item_for(const Grunt& g, TilePos p);
    bool check_tile_death(Grunt& g, bool picking = false);
    void lose_tool(Grunt& g);
    void start_flying(Grunt& g);
    static void stop_flying(Grunt& g);
    void hurt(Grunt& g, int count);

    // ---- Spielzeug (Dizgruntled ToyController) ----
    bool use_toy(Grunt& giver, Grunt& target);
    bool box_fits(const Grunt& g, TilePos p) const;
    bool drop_toybox(Grunt& g, TilePos p);
    void play_toy(Grunt& g, const std::string& toy, int spell, bool own);
    void travel_toy(Grunt& g);
    void break_toy(Grunt& g);
    static void refill_wings(Grunt& g);
    void finish_toy(Grunt& g);
    void stop_toy(Grunt& g);
    void cast_spell(Grunt& caster, int spell);
    std::string random_toy();
    void teleport_random(Grunt& g);
    void resurrect(const Grunt& caster);
    void spawn_resurrected(int team, TilePos p);
    void spell_balls(TilePos from);
    void freeze(Grunt& g);

    // ---- Tod (DeathController) ----
    void interrupt(Grunt& g);
    void set_death(Grunt& g, const std::string& kind, uint32_t duration = 0);
    void explode(Grunt& g);
    void squash(Grunt& g);
    void goo(Grunt& g);
    void death_done(Grunt& g);
    void check_lost();
    bool king_dies();  // false: the level has no king of the player
    void lose(uint32_t dialog_delay);
    LostReason no_gruntz_reason() const { return time_expired ? LostReason::TimeUp : LostReason::NoGruntz; }

    // ---- Aufheben (PickupController) ----
    static std::string pickup_animation_name(const std::string& item);
    void remove_item(ItemObj& it);
    void count_found(const std::string& item);
    void pickup(Grunt& g, ItemObj& it);
    void add_megaphone_item(const WwdObject& o);
    std::string next_megaphone_item() const;
    void megaphone(int team);
    void pickup_help(Grunt& g, ItemObj& it);
    void finish_pickup(Grunt& g);
    ItemObj& add_item(TilePos p, const std::string& item, int team = 0, int spell = 0);
    void show_item(const ItemObj& it);
    void reveal(ItemObj& it);
    ItemObj* hidden_item_at(TilePos p);

    // ---- Werkzeuge (ToolController) ----
    static std::string combat_tool(const Grunt& g);
    void charge_stamina(Grunt& g, bool attack);
    bool tool_fits(const Grunt& g, TilePos p);
    bool harmless(const Grunt& g) const;
    bool can_act(const Grunt& g, TilePos p, Game::Aim aim);
    bool use_tool_on(Grunt& g, TilePos target);
    // ---- Wurmlöcher (WormholeController, WormholeTriggerController, GruntController.teleport) ----
    static const char* wormhole_color(const std::string& type);
    WormholeObj* wormhole(int32_t id);
    void hide_wormhole(WormholeObj& wh);
    void show_wormhole(WormholeObj& wh);
    void spawn_wormhole(TilePos tile, TilePos target, const std::string& type, bool ephemeral, uint32_t duration,
                        const TilePos* exit = nullptr);
    void wormhole_opened(int32_t id);
    void use_wormhole(int32_t id);
    void close_wormhole(int32_t id);
    void wormhole_gone(int32_t id);
    void teleport(Grunt& g, TilePos target);
    void finish_teleport(Grunt& g, TilePos target);
    void fire_wormhole_trigger(Grunt& g, TilePos p);
    bool check_wormholes(Grunt& g, TilePos p);

    void replace_visual(int& wwd_index, int32_t& visual, int x, int y, const std::string& images,
                        const std::string& ani, const std::string& color, int layer);
    std::string area_dir() const;

    // ---- Fallen (StaticHazardController): ausbrechen, in Abständen töten, ruhen ----
    void show_hazard(HazardObj& hz);
    int hazard_time() const;
    void hazard_emit(size_t i, int length, int next);
    void hazard_emit(size_t i);
    void hazard_idle(size_t i, int wait);
    void hazard_start(size_t i, uint32_t lead);
    void hazard_kill(size_t i);

    // ---- Scheinwerfer (SpotLightController): kreist um die Mitte, wer im Licht steht, muss singen ----
    static void spot_position(const SpotObj& s, uint32_t t, int32_t& x, int32_t& y);
    Grunt* hazard_target(int32_t lx, int32_t ly, int reach = 14, bool all_teams = false);
    void spot_check(size_t i);

    // ---- Regenwolke und UFO ----
    static void mover_position(const MoverObj& m, uint32_t t, double& x, double& y);
    void ufo_light(const MoverObj& m, int parity, double& x, double& y) const;
    void move_visual(int32_t id, double x, double y);
    void melt(Grunt& g);
    void cloud_hit(MoverObj& m, int32_t x, int32_t y);
    void cloud_flash(MoverObj& m);
    void mover_tick(size_t i);
    void slime_target(SlimeObj& s);
    void slime_tick(size_t i);

    // ---- Rollkugel ----
    void ball_visual(BallObj& b, const std::string& ani, const std::string& images);
    bool ball_check_tile(size_t i, TilePos p);
    void ball_aim(BallObj& b) const;
    void ball_move(size_t i);
    void ball_position(const BallObj& b, double& x, double& y) const;
    void ball_explode(size_t i);
    void ball_tick(size_t i);

    // ---- Vogel und Flugzeug, Fracht ----
    void dropper_tick(size_t i);
    PoopObj* poop(int32_t id);
    void poop_splat(int32_t id);
    void remove_visual(int32_t& visual);

    void start_suck(Grunt& g, int32_t puddle_id);
    void finish_suck(Grunt& g, int32_t puddle_id);
    bool* free_oven(int team);
    void start_cooking(int team, TilePos at);
    void cook_grunt(int team, TilePos at);
    BrickzObj* brickz_at(TilePos p);
    void finish_spy(Grunt& g);
    void claim_box(ItemObj& it, int team);
    void finish_wand(Grunt& g);
    void finish_brick(Grunt& g, TilePos target);
    void run_step(Grunt& g);
    void explode_bomb(Grunt& g);
    void explode_tile(TilePos p, bool middle);
    void spawn_time_bomb(TilePos p, bool fast);
    void time_bomb_fast(int32_t id, uint32_t duration);
    void time_bomb_explode(int32_t id);
    void tool_break(Grunt& g, TilePos target);
    void tool_dig(Grunt& g, TilePos target, int step);
    void break_tile(TilePos target, Grunt* by, bool explosion = false);
    void break_rock(GiantRockObj& r);
    void break_brick(BrickzObj& b, Grunt* by, bool explosion = false);

    // ---- Fernkampf (AttackController.canUseRangedTool, useRangedTool, spawnProjectile, finishRangedAttack) ----
    static bool can_use_ranged(const Grunt& g, TilePos target);
    bool use_ranged(Grunt& g, TilePos target, Grunt* enemy);
    void spawn_projectile(Grunt& g, TilePos target, int32_t enemy);
    void finish_ranged(Grunt& g, int32_t enemy);
    Projectile* find_projectile(int32_t id);
    void remove_projectile(int32_t id);
    static void boomerang_position(const Projectile& p, double t, int32_t& x, int32_t& y);
    void projectile_hit(Projectile& p, int32_t x, int32_t y);
    static int reflect_damage(const Grunt& e, Grunt* by, int damage);
    void struck_by_projectile(Grunt& e, const Projectile& p);
    void projectile_impact(int32_t id);
    static bool lobbed(const std::string& type);
    double flight(const Projectile& p) const;
    void projectile_position(const Projectile& p, double t, int32_t& x, int32_t& y) const;
    void draw_projectile(Projectile& p);
    void projectile_tick(int32_t id);

    // ---- Kampf (stark vereinfacht nach AttackController) ----
    void engaged(Grunt& g) const;
    bool start_attack(Grunt& g, Grunt& e);
    void attack_hit(Grunt& g, int32_t enemy_id);
    void convert(Grunt& e, const Grunt& by);
    void struck_by_grunt(Grunt& e, Grunt& by, int damage);
    bool knockable(const Grunt& e, TilePos from, TilePos to) const;
    void slide(Grunt& e, int dx, int dy);
    bool stop_hit_toy(Grunt& e);
    void struck_for_damage(Grunt& e, int damage, TilePos from, int32_t by_id);

    // ---- KI (stark vereinfacht: stehen, Nachbarn angreifen, Jäger verfolgen) ----
    // ---- KI (Dizgruntled AIController, AttackController.chase, posesThreat, getAlertDistance) ----
    static int alert_distance(const Grunt& g);
    bool poses_threat(const Grunt& g, const Grunt& e) const;
    static bool is_weaker(const Grunt& g, const Grunt& e);
    bool chase(Grunt& g, Grunt& e);
    bool find_enemy(Grunt& g);
    bool walk_to(Grunt& g, TilePos target, bool use_tool = false);
    bool work_tiles(Grunt& g, uint64_t trait);
    bool suck_goo(Grunt& g);
    bool guard_object(Grunt& g);
    static void flee(Grunt& g, int32_t enemy_id);
    bool continue_flee(Grunt& g);
    bool flee_time_bomb(Grunt& g);
    bool ai_think(Grunt& g);

    // ---- Schalter und Auslöser (SwitchController, TriggerController) ----
    std::vector<LinkRef>* links_of(TilePos p);
    void trigger_toggle(size_t ti, bool timed);
    void trigger_down(TriggerObj& t);
    void trigger_up(TriggerObj& t, int32_t previous);
    void trigger_loop(size_t ti, uint32_t elapsed = 0);
    void toggle_red_pyramids();
    void reach_checkpoint(CheckpointObj& c);
    void set_pressed(SwitchObj& s, bool pressed);
    SwitchObj* switch_at(TilePos p);
    void press_switch(SwitchObj& s, Grunt* g);
    bool others_pressed(const std::vector<LinkRef>& refs, TilePos self) const;
    void enable_switch(SwitchObj& s);
    void release_switch(SwitchObj& s);

    // ---- Ausgang (FortController) ----
    void win(Grunt& by);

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
                if (state == GameState::Running) lose(kKingGoneDelay);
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

    // ---- Battlez (engine/game/game_battle.cpp) ----
    struct BattleTeam {
        bool in_game = false;
        bool defeated = false;
        bool out_of_gruntz = false;  // defeated without losing the fort
        int difficulty = -1;         // -1 Mensch, 0 easy, 1 normal, 2 hard
        int max_gruntz = 8;
        int well = 0;  // Goo im Brunnen 0 bis 100
        uint32_t next_goo = 0, next_item = 0, next_grunt = 0, next_resource = 0;
        uint32_t oven_done[Game::kOvens] = {};  // Zeitpunkt, zu dem der backende Grunt fertig ist, 0 = keiner
        int forts = 0, kills = 0, made = 0, tools = 0, toys = 0, powerups = 0, curses = 0;
        uint32_t curse_until[4] = {};  // BLACKSCREEN, MINICAM, RANDOMCOLORZ, SCREENSHAKE (Levelzeit, 0 = aus)
    };
    struct BattlePointObj {
        TilePos tile;
        int group = 0;  // Team laut Level (smarts)
    };
    struct FlagObj {
        int wwd_index = -1;
        TilePos tile;
        int group = 0;
        int owner = 0;
    };
    bool battle = false;
    bool battle_started = false;
    bool battle_over = false;
    int battle_winner = -1;  // Team, das übrig ist, -1: niemand bzw. noch offen
    BattleTeam bt[4];
    std::vector<BattlePointObj> waypoints;
    std::vector<BattlePointObj> guardpoints;
    std::vector<FlagObj> flags;
    int alive_count(int team) const;
    int oven_count(int team) const;
    static uint32_t ai_time(uint32_t base, int difficulty);
    Grunt* spawn_battle_grunt(int team, TilePos p, const char* entrance);
    bool spawn_on_free_pad(int team);
    void start_battle(const Game::BattleSetup& s);
    std::string battle_random_item(bool human);
    void battle_give_machine_item(int team);
    void battle_ai_resource(int team);
    void battle_tick();
    bool try_conquer(Grunt& g, TilePos p);
    void conquer(FortObj& f, Grunt& by);
    void battle_exit(int32_t grunt_id);
    void battle_check_end();
    void battle_end();
    void battle_check_no_grunts();
    bool resign(int team);
    bool battle_ai(Grunt& g);
    static int curse_index(const std::string& item);
    void apply_curse(Grunt& g, const std::string& item);
    // Zeitlimit und Stoppuhr (Karte 3406): FUN_0049bbc0 zeigt GAME_TIMER, bei 0 sterben die Gruntz des lokalen Teams
    // (FUN_0047a3e0, Tod vermutet); der Gegenstand STOPWATCH (0x4b) addiert StopwatchMinutes 1 / StopwatchSeconds 0
    // ([Powerupz]) und wirkt nur, wenn das Level ein Limit hat. Kein ausgelieferter Level hat eins (alle 54 geprüft).
    static constexpr uint32_t kStopwatchMs = 60000;
    uint32_t time_limit_end = 0;  // Levelzeit, zu der die Zeit abläuft, 0 = kein Limit
    void set_time_limit(uint32_t ms);
    void add_time(uint32_t ms);
    void time_up();

    // ---- Aufbau ----
    void build_asset_index(const GameData& data);

    static std::string quest_warpstone(const std::string& item, int quest_level);

    void load(const GameData& data, const WwdLevel& level, int quest_level, uint32_t lead_ms);
};

}  // namespace gruntz
