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
    m.king_dies();
    m.schedule(kKingDeath, Task{TaskKind::DestructDone, 0, 0, {}, 0});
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
