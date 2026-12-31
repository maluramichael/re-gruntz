// Spiellogik von Gruntz. Regeln nachgebaut nach Dizgruntled (MIT, Stand 301536c), client/src/controllers/
// (GruntController, grunt/MoveController, grunt/TileController, grunt/ToolController, grunt/DeathController,
// PickupController, SwitchController, TriggerController, FortController, BrickzController,
// GiantRockController, HiddenPickupController, CheckpointFlagController), client/src/logic/buildLogic.ts
// (WWD-Felder) und client/src/utils/Flood.ts (Wegsuche). Abweichungen und Vereinfachungen stehen in
// docs/module-game.md und an der jeweiligen Stelle.
#include "game/game.h"

#include <algorithm>
#include <memory>
#include <stdexcept>

#include "game/game_impl.h"
#include "game/items.h"

namespace gruntz {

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

void Game::set_local_team(int team) {
    local_team_ = std::max(0, std::min(3, team));
}

int Game::winner() const {
    return impl_->battle_winner;
}

bool Game::is_human(int team) const {
    return impl_->human(team);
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
LostReason Game::lost_reason() const {
    if (state() != GameState::Lost) return LostReason::None;
    const Impl& m = *impl_;
    if (m.battle) return m.bt[local_team_].out_of_gruntz ? m.no_gruntz_reason() : LostReason::FortTaken;
    return m.warpstone_lost ? LostReason::WarpstoneLost : m.no_gruntz_reason();
}
uint32_t Game::lost_dialog_delay() const {
    return impl_->lost_delay;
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

// ---- Grundlagen, Ereignisse, Kacheln, Pfützen ----
uint32_t Game::Impl::random(uint32_t n) {
    // Lineare Kongruenz (Numerical Recipes), deterministisch je Ablauf.
    rng = rng * 1664525u + 1013904223u;
    return n ? (rng >> 8) % n : 0;
}

void Game::Impl::schedule(uint32_t delay, const Task& t) {
    tasks.emplace(std::make_pair(now + delay, seq++), t);
}

void Game::Impl::schedule_grunt(Grunt& g, uint32_t delay, TaskKind kind, TilePos pos, int32_t value) {
    const Task t{kind, g.id, g.gen, pos, value};
    schedule(delay, t);
}

GameEvent& Game::Impl::push_event(GameEventKind kind, int32_t x, int32_t y, int32_t grunt_id) {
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
bool Game::Impl::wav_ok(const std::string& path) {
    if (wav_paths->count(path)) return true;
    ++missing;
    return false;
}

void Game::Impl::sound(const std::string& base, int32_t x, int32_t y, const std::vector<const char*>& variants) {
    std::string path = base;
    if (!variants.empty()) path += variants[random(uint32_t(variants.size()))];
    path += ".WAV";
    if (!wav_ok(path)) return;
    push_event(GameEventKind::Sound, x, y).sound = path;
}

void Game::Impl::voice(const Grunt& g, const std::string& base, const std::vector<const char*>& variants) {
    std::string path = base;
    if (!variants.empty()) path += variants[random(uint32_t(variants.size()))];
    path += ".WAV";
    if (!wav_ok(path)) return;
    int32_t x = 0, y = 0;
    position(g, x, y);
    push_event(GameEventKind::Voice, x, y, g.id).sound = path;
}

void Game::Impl::voice(const Grunt& g, const VoiceSet& v) {
    voice(g, v.prefix, v.variants);
}

void Game::Impl::private_since(size_t first, int team) {
    for (size_t i = first; i < events.size(); ++i) events[i].only_team = team;
}

// Antwort auf einen Befehl: nur der Befehlende hört sie (der Zufall wird auf allen Rechnern gezogen).
void Game::Impl::reply(const Grunt& g, const VoiceSet& v) {
    const size_t first = events.size();
    voice(g, v);
    private_since(first, actor);
}

// ATTRIBUTEZ [GruntPercent] G8 (item): beim Werkzeugeinsatz spricht der Grunt nur jedes zweite Mal
// (Bombe und Flügel immer, Exe 0x51b291).
void Game::Impl::item_voice(const Grunt& g, const std::string& base, const std::vector<const char*>& variants) {
    if (random(100) < 50) voice(g, base, variants);
}

void Game::Impl::item_voice(const Grunt& g, const VoiceSet& v) {
    item_voice(g, v.prefix, v.variants);
}

void Game::Impl::animate(const std::string& animation, const std::string& images, TilePos p, const std::string& snd,
                         bool on_top) {
    const int32_t x = tile_center(p.x), y = tile_center(p.y);
    GameEvent& e = push_event(GameEventKind::Animation, x, y);
    e.animation = animation;
    e.images = images;
    e.on_top = on_top;
    if (!snd.empty()) sound(snd, x, y);
}

void Game::Impl::set_tile(TilePos p, int32_t t) {
    if (!valid(p)) return;
    tiles[size_t(index(p))] = t;
    tile_changes.push_back(TileChange{p.x, p.y, t});
}

// Dizgruntled Registry.toggleTile: Gegenkachel nach TileToggles oder next, Animation und Ton nur mit Animation.
void Game::Impl::toggle_tile(TilePos p, int32_t next) {
    if (!valid(p)) return;
    TileToggleEffect fx;
    const int32_t cur = tile_at(p);
    const int32_t t = rules->toggled(cur, &fx);
    if (!fx.animation.empty()) animate(fx.animation, fx.images, p, fx.sound);
    if (!next && t == cur) return;
    set_tile(p, next ? next : t);
}

// Dizgruntled TileController.updateTile: Grunt auf der Kachel prüft den Tod.
void Game::Impl::update_tile(TilePos p) {
    if (Grunt* g = grunt_on(p)) check_tile_death(*g);
    // GruntPuddleController.checkTile: auf Wand, Wasser, Tod oder Loch verschwindet die Pfütze.
    for (size_t i = 0; i < puddles.size(); ++i)
        if (puddles[i].tile == p && (traits_at(p) & (kTraitSolid | kTraitWater | kTraitDeath | kTraitHole))) {
            remove_puddle(i);
            break;
        }
}

Game::Impl::PuddleObj* Game::Impl::puddle_at(TilePos p) {
    for (PuddleObj& d : puddles)
        if (d.tile == p) return &d;
    return nullptr;
}

// GruntPuddleController.canPlacePuddle
bool Game::Impl::can_place_puddle(TilePos p) const {
    for (const PuddleObj& d : puddles)
        if (d.tile == p) return false;
    return valid(p) && !(traits_at(p) & (kTraitSolid | kTraitWater | kTraitDeath | kTraitHole));
}

void Game::Impl::spawn_puddle(TilePos p, const std::string& color) {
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

void Game::Impl::remove_puddle(size_t i) {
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

// Tasks of the level objects. false: the task belongs to a Grunt.
bool Game::Impl::run_object_task(const Task& t) {
    return run_trap_task(t) || run_mover_task(t) || run_trigger_task(t) || run_level_task(t);
}

// Traps, spotlights, crumbling tiles and time bombs.
bool Game::Impl::run_trap_task(const Task& t) {
    switch (t.kind) {
        case TaskKind::HazardEmit:
            hazard_emit(size_t(t.owner));
            return true;
        case TaskKind::HazardKill:
            hazard_kill(size_t(t.owner));
            return true;
        case TaskKind::HazardIdle:
            hazard_idle(size_t(t.owner), t.value);
            return true;
        case TaskKind::SpotCheck:
            spot_check(size_t(t.owner));
            return true;
        case TaskKind::SpotResume: {
            SpotObj& s = spots[size_t(t.owner)];
            s.action_time += now - s.pause_time;
            s.paused = false;
            return true;
        }
        case TaskKind::Crumble:
            crumbling.erase(index(t.pos));
            toggle_tile(t.pos);
            update_tile(t.pos);
            return true;
        case TaskKind::TimeBombTick:
            for (const TimeBombObj& b : timebombs)
                if (b.id == t.owner) sound("GAME/SOUNDZ/TIMEBOMB1", tile_center(t.pos.x), tile_center(t.pos.y));
            return true;
        case TaskKind::TimeBombFast:
            time_bomb_fast(t.owner, uint32_t(t.value));
            return true;
        case TaskKind::TimeBombExplode:
            time_bomb_explode(t.owner);
            return true;
        default:
            return false;
    }
}

// Objects that move by themselves: clouds, UFOs, slime, balls, droppers, poop and projectiles.
bool Game::Impl::run_mover_task(const Task& t) {
    switch (t.kind) {
        case TaskKind::MoverTick:
            mover_tick(size_t(t.owner));
            return true;
        case TaskKind::UfoRotate:
            movers[size_t(t.owner)].rotate_start = now;
            schedule(uint32_t(movers[size_t(t.owner)].rotate_rate), Task{TaskKind::UfoRotate, t.owner, 0, {}, 0});
            return true;
        case TaskKind::SlimeTick:
            slime_tick(size_t(t.owner));
            return true;
        case TaskKind::BallMove:
            ball_move(size_t(t.owner));
            return true;
        case TaskKind::BallTick:
            if (t.gen == 1) {  // release the switch again
                for (SwitchObj& s : switches)
                    if (s.tile == t.pos) release_switch(s);
            } else {
                ball_tick(size_t(t.owner));
            }
            return true;
        case TaskKind::BallGone:
            remove_visual(balls[size_t(t.owner)].visual);
            return true;
        case TaskKind::BallExplode:
            ball_explode(size_t(t.owner));
            return true;
        case TaskKind::DropperTick:
            dropper_tick(size_t(t.owner));
            return true;
        case TaskKind::PoopSplat:
            poop_splat(t.owner);
            return true;
        case TaskKind::PoopGone:
            remove_poop(t.owner);
            return true;
        case TaskKind::ProjectileImpact:
            projectile_impact(t.owner);
            return true;
        case TaskKind::ProjectileTick:
            projectile_tick(t.owner);
            return true;
        default:
            return false;
    }
}

// Wormholes, triggers, switches and the megaphone.
bool Game::Impl::run_trigger_task(const Task& t) {
    switch (t.kind) {
        case TaskKind::WormholeOpened:
            wormhole_opened(t.owner);
            return true;
        case TaskKind::WormholeClose:
            close_wormhole(t.owner);
            return true;
        case TaskKind::WormholeGone:
            wormhole_gone(t.owner);
            return true;
        case TaskKind::WormholeReopen:
            spawn_wormhole(t.pos, TilePos{t.value % w, t.value / w}, "Green", kPermanent, 0);
            return true;
        case TaskKind::TriggerDown:
            if (triggers[size_t(t.owner)].gen_down == t.gen) trigger_down(triggers[size_t(t.owner)]);
            return true;
        case TaskKind::TriggerUp:
            if (triggers[size_t(t.owner)].gen_up == t.gen) trigger_up(triggers[size_t(t.owner)], t.value);
            return true;
        case TaskKind::TriggerLoop:
            if (triggers[size_t(t.owner)].gen_loop == t.gen) trigger_loop(size_t(t.owner));
            return true;
        case TaskKind::SwitchEnable:
            if (switches[size_t(t.owner)].gen_enable == t.gen) enable_switch(switches[size_t(t.owner)]);
            return true;
        case TaskKind::Tinkle:
            sound("GAME/SOUNDZ/FINISHLEVEL", tile_center(t.pos.x), tile_center(t.pos.y));
            return true;
        case TaskKind::Megaphone:
            megaphone(t.owner);
            return true;
        default:
            return false;
    }
}

// New Gruntz, Battlez and the end of the level.
bool Game::Impl::run_level_task(const Task& t) {
    switch (t.kind) {
        case TaskKind::CookGrunt:
            cook_grunt(t.owner, t.pos);
            return true;
        case TaskKind::Resurrect:
            spawn_resurrected(t.owner, t.pos);
            return true;
        case TaskKind::BattleTick:
            battle_tick();
            return true;
        case TaskKind::BattleExit:
            battle_exit(t.owner);
            return true;
        case TaskKind::BattleEnd:
            battle_end();
            return true;
        case TaskKind::TimeUp:
            time_up();
            return true;
        case TaskKind::DestructDone:
            // The king is gone: lost, even if a Grunt has come along in the meantime.
            if (state == GameState::Running) lose(kKingGoneDelay);
            return false;
        case TaskKind::WinDone:
            for (Grunt& g : grunts)
                if (g.exiting) g.removed = true;
            state = GameState::Won;
            push_event(GameEventKind::Won, 0, 0);
            return true;
        default:
            return false;
    }
}

void Game::Impl::remove_poop(int32_t id) {
    for (size_t k = 0; k < poops.size(); ++k)
        if (poops[k].id == id) {
            remove_visual(poops[k].visual);
            remove_visual(poops[k].shadow);
            poops.erase(poops.begin() + std::ptrdiff_t(k));
            return;
        }
}

// Timers of a Grunt with a generation of their own: they run beside his action. false: not such a timer.
bool Game::Impl::run_grunt_timer(Grunt& g, const Task& t) {
    switch (t.kind) {
        case TaskKind::Hurt:
            if (g.hurt_gen == t.gen && g.hurting && g.alive()) hurt(g, t.value);
            return true;
        case TaskKind::Charge:
            if (g.charge_gen == t.gen && !g.removed) charge_tick(g);
            return true;
        case TaskKind::ToyTick:
        case TaskKind::ToyTravel:
        case TaskKind::ToyBreak:
        case TaskKind::FinishToy:
            if (g.toy_gen == t.gen) run_toy_timer(g, t);
            return true;
        case TaskKind::Fly:
            if (g.fly_gen == t.gen && g.flying && g.alive()) fly_tick(g);
            return true;
        case TaskKind::ConversionHurt:
            if (g.powerup_gen == t.gen && g.powerup == "CONVERSION" && g.alive()) conversion_hurt(g);
            return true;
        case TaskKind::KnockBackDone:
            if (g.alive() && g.moving && g.move_to == t.pos && g.move_start + kKnockBack == now) knocked_back(g);
            return true;
        case TaskKind::EndPowerup:
            if (g.powerup_gen == t.gen) {
                g.powerup.clear();
                g.rate = tool_info(g.tool).rate;
            }
            return true;
        default:
            return false;
    }
}

// Stamina comes back one point a step; once full, a Grunt that fled turns on his attacker.
void Game::Impl::charge_tick(Grunt& g) {
    if (g.stamina < 20) ++g.stamina;
    if (g.stamina < 20)
        schedule(uint32_t(g.charge_step), Task{TaskKind::Charge, g.id, g.charge_gen, {}, 0});
    else if (g.flee_id) {
        g.follow_id = g.flee_id;
        g.flee_id = 0;
        if (!busy(g)) check_idle(g);
    }
}

// Timers of the toy g plays with or was hit by, of its current generation.
void Game::Impl::run_toy_timer(Grunt& g, const Task& t) {
    if (t.kind == TaskKind::ToyTick) {
        if (g.toy_time > 0) {
            --g.toy_time;
            schedule(uint32_t(t.value), Task{TaskKind::ToyTick, g.id, g.toy_gen, {}, t.value});
        }
        return;
    }
    if (!g.alive()) return;
    if (t.kind == TaskKind::ToyTravel)
        travel_toy(g);
    else if (t.kind == TaskKind::ToyBreak)
        break_toy(g);
    else
        finish_toy(g);
}

// Takes kConversionDamage health every kConversionTick while the Grunt carries the powerup.
void Game::Impl::conversion_hurt(Grunt& g) {
    g.health = std::max(0, g.health - kConversionDamage);
    if (g.health == 0)
        goo(g);
    else
        schedule(kConversionTick, Task{TaskKind::ConversionHurt, g.id, g.powerup_gen, {}, 0});
}

// MoveController.fly: the flight time sinks, at 0 the wings are gone and the tile counts.
void Game::Impl::fly_tick(Grunt& g) {
    if (--g.flight > 0) {
        schedule(kFlyRate, Task{TaskKind::Fly, g.id, g.fly_gen, {}, 0});
        return;
    }
    g.flying = false;
    g.tool.clear();
    g.rate = 600;
    if (!check_tile_death(g) && !busy(g)) check_idle(g);
}

// Arrived; the twitching (Struck) goes on.
void Game::Impl::knocked_back(Grunt& g) {
    g.tile = g.move_to;
    g.moving = false;
    // Only death, hole and deadly water at once. Spikes and climbing in with the inner tube are checked at the end of
    // the twitching, otherwise getting in and out would begin twice.
    if (has(g.tile, kTraitDeath | kTraitHole) || (has(g.tile, kTraitWater) && !is_water_tool(g.tool)))
        check_tile_death(g);
}

// The end of a step of the Grunt's current action; only for a living Grunt that is not leaving.
void Game::Impl::run_grunt_action(Grunt& g, const Task& t) {
    switch (t.kind) {
        case TaskKind::FinishMove:
            finish_move(g);
            break;
        case TaskKind::FinishStruck:
            if (g.stamina < 20) flee(g, g.follow_id);  // AIController.onStruck
            if (g.moving) {                            // sliding after the glove (AttackController.finishStruck)
                g.tile = g.move_to;
                g.moving = false;
            }
            set_idle(g);
            check_idle(g);
            break;
        case TaskKind::FinishEntrance:
        case TaskKind::FinishTool:
            set_idle(g);
            check_idle(g);
            break;
        case TaskKind::FinishPickup:
            finish_pickup(g);
            break;
        case TaskKind::EnterWater:
            g.tool = "TOOBWATER";
            g.rate = tool_info(g.tool).rate;
            set_idle(g);
            check_idle(g);
            break;
        case TaskKind::ExitWater:
            g.tool = "TOOB";
            g.rate = tool_info(g.tool).rate;
            set_idle(g);
            check_idle(g);
            break;
        case TaskKind::Unfreeze:
            g.death_kind = "UNFREEZE";
            set_action(g, GruntAction::Death);
            schedule_grunt(g, kUnfreezeDuration, TaskKind::FinishUnfreeze);
            break;
        case TaskKind::FinishUnfreeze:
            g.frozen = false;
            g.death_kind.clear();
            set_idle(g);
            check_idle(g);
            break;
        case TaskKind::ToolBreak:
            tool_break(g, t.pos);
            break;
        case TaskKind::ToolDig:
            tool_dig(g, t.pos, t.value);
            break;
        case TaskKind::WalkRetry:
        case TaskKind::Think:
            check_idle(g);
            break;
        case TaskKind::AttackHit:
            attack_hit(g, t.value);
            break;
        case TaskKind::SpawnProjectile:
            spawn_projectile(g, t.pos, t.value);
            break;
        case TaskKind::FinishRanged:
            finish_ranged(g, t.value);
            break;
        case TaskKind::LightFuse: {
            int32_t x = 0, y = 0;
            position(g, x, y);
            sound("GRUNTZ/SOUNDZ/BOMBGRUNT/BOMBZGRUNTI3B", x, y);
            schedule_grunt(g, kBombDelay, TaskKind::StartRun, t.pos);
            break;
        }
        case TaskKind::StartRun:
            voice(g, "VOICES/GRUNTZ/BOMBGRUNT/ITEM", {"A", "B", "C", "D", "E", "F", "G", "H", "I"});
            g.running = true;
            g.run_from = g.tile;
            g.run_to = t.pos;
            if (g.ai == "Bomber")
                if (const Grunt* e = find_grunt(g.enemy_id))
                    if (e->alive()) g.run_to = e->occupied();
            run_step(g);
            break;
        case TaskKind::FinishSpy:
            finish_spy(g);
            break;
        case TaskKind::FinishWand:
            finish_wand(g);
            break;
        case TaskKind::StartSuck:
            start_suck(g, t.value);
            break;
        case TaskKind::FinishTeleport:
            finish_teleport(g, t.pos);
            break;
        case TaskKind::FinishSuck:
            finish_suck(g, t.value);
            break;
        case TaskKind::FinishBrick:
            finish_brick(g, t.pos);
            break;
        case TaskKind::PlaceTimeBomb:
            charge_stamina(g, kStepCost);
            spawn_time_bomb(t.pos, kSlowBomb);
            set_idle(g);
            check_idle(g);
            break;
        case TaskKind::FinishAttack:
            set_action(g, GruntAction::AttackIdle);
            flee(g, t.value);
            check_idle(g);
            break;
        default:
            break;
    }
}

void Game::Impl::run(const Task& t) {
    if (run_object_task(t)) return;
    Grunt* g = find_grunt(t.owner);
    if (!g || run_grunt_timer(*g, t)) return;
    if (g->gen != t.gen) return;  // cancelled
    if (t.kind == TaskKind::DeathDone) {
        death_done(*g);
        return;
    }
    if (!g->alive() || g->exiting) return;
    run_grunt_action(*g, t);
}

void Game::Impl::step() {
    now += kStepMs;
    while (!tasks.empty() && tasks.begin()->first.first <= now) {
        const Task t = tasks.begin()->second;
        tasks.erase(tasks.begin());
        run(t);
    }
    for (Projectile& p : projectiles) draw_projectile(p);
}

}  // namespace gruntz
