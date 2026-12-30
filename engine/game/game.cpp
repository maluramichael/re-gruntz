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

}  // namespace gruntz
