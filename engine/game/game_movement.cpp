// Walking, path finding and the tile under a grunt.
#include "game/game_impl.h"

namespace gruntz {

namespace {

constexpr uint32_t kSpikesHurtDelay = 1000;  // SPIKES_HURT_DELAY (TileController)
constexpr int kSpikesDamage = 2;             // SPIKES_DAMAGE (TileController)
constexpr uint32_t kCrumbleDelay = 1000;     // CRUMBLE_DELAY (TileController)
constexpr uint32_t kStartSwimming = 1400;    // START_SWIMMING_DELAY (MoveController)
constexpr uint32_t kFinishSwimming = 1520;   // FINISH_SWIMMING_DELAY (MoveController)
// Eigene Werte (nicht aus einer Quelle): Warten auf einen blockierenden Grunt.
constexpr uint32_t kWalkRetryDelay = 300;
constexpr int kWalkRetries = 5;

}  // namespace

bool Game::Impl::can_move_between(TilePos from, TilePos to) const {
    const int dx = to.x - from.x, dy = to.y - from.y;
    if (dx != 0 && dy != 0) {
        // Diagonale nur, wenn beide Nachbarn keine Wand (solid) sind; nogo (Hügelrand, Wasserkante) erlaubt.
        if (has(TilePos{from.x, from.y + dy}, kTraitSolid) || has(TilePos{from.x + dx, from.y}, kTraitSolid))
            return false;
    }
    return true;
}

// Kachel, über die die Feder springt (MoveController.isSpringable: Tod, Wasser, Loch, Stacheln, kein Grunt).
bool Game::Impl::springable(TilePos p) const {
    if (!valid(p) || occ[size_t(index(p))]) return false;
    return has(p, kTraitDeath | kTraitWater | kTraitHole | kTraitPain);
}

// Gruntz.exe: Wingz sperrt nichts, was in der Flugmaske 0xD02 steht (Wasser samt Rand, Tod, Loch, Stacheln).
bool Game::Impl::flies_over(const Grunt& g, uint64_t tr) {
    return g.tool == "WINGZ" && g.flight > 0 && (tr & kTraitFly);
}

bool Game::Impl::can_move_to(const Grunt& g, TilePos from, TilePos to) const {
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
int32_t Game::Impl::walk_offset(int32_t d, int64_t t, int rate) {
    if (d == 0 || t <= 0) return 0;
    const int64_t mag = std::abs(d), twice = 2 * mag * t + rate;
    const int64_t px = std::min<int64_t>(mag, d > 0 ? twice / (2 * rate) : (twice + 2 * rate - 1) / (2 * rate));
    return int32_t(d > 0 ? px : -px);
}

// Der Schritt endet im ersten 10-ms-Schritt, in dem beide Achsen die Mitte zeigen. Den Überhang verwirft das
// Original; es rechnet je Bild, die Engine je Schritt.
uint32_t Game::Impl::walk_duration(TilePos from, TilePos to, int rate) {
    const int32_t dx = tile_center(to.x) - tile_center(from.x), dy = tile_center(to.y) - tile_center(from.y);
    uint32_t t = kStepMs;
    while (walk_offset(dx, t, rate) != dx || walk_offset(dy, t, rate) != dy) t += kStepMs;
    return t;
}

void Game::Impl::position(const Grunt& g, int32_t& x, int32_t& y) const {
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

void Game::Impl::face(Grunt& g, TilePos to) {
    const int dx = to.x - g.tile.x, dy = to.y - g.tile.y;
    if (dx || dy) g.facing = facing_of(dx > 0 ? 1 : dx < 0 ? -1 : 0, dy > 0 ? 1 : dy < 0 ? -1 : 0);
}

void Game::Impl::set_action(Grunt& g, GruntAction a, int variant) const {
    g.action = a;
    g.variant = variant;
    g.action_start = now;
}

void Game::Impl::exit_tile(Grunt& g) {
    for (SwitchObj& s : switches)
        if (s.tile == g.tile) release_switch(s);
    if (valid(g.tile) && occ[size_t(index(g.tile))] == g.id) occ[size_t(index(g.tile))] = 0;
}

void Game::Impl::enter_tile(Grunt& g, TilePos to, bool share) {
    if (Grunt* other = grunt_on(to))
        if (other->id != g.id && !share) squash(*other);
    occ[size_t(index(to))] = g.id;
}

// Dizgruntled MoveController.move: nur Nachbarkacheln, keine Prüfung der Kachel (Pfeile schieben auch in Wände).
bool Game::Impl::move(Grunt& g, TilePos to, bool forced) {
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

void Game::Impl::finish_move(Grunt& g) {
    g.tile = g.move_to;
    g.moving = false;
    check_idle(g);
}

// Kosten wie Dizgruntled math.ts getWalkDistance: gerade 1000, diagonal 1001; unter gleich teuren Wegen der, der
// dem Ziel (Luftlinie) am nächsten bleibt, wie die Wege des Originals (Karte 3521).
// Gesperrt: nogo, solid, Wasser (ohne Schwimmwerkzeug). Tod, Loch und Stacheln sperren und verteuern nur den Weg
// der KI: Eigene Gruntz laufen im Original geradewegs hinein (Aufnahmen von 14, 25, 28 und 32, Karte 3521; wie
// Flood.ts getFloodAllow). Pfeile kosten den Spieler 20 Kacheln Aufschlag (nicht am Original geprüft).
// Stehende Gegner ohne Auftrag sperren (Flood.isValidPoint), mit block_grunts jeder andere Grunt.
// through: Brechbares zählt als Weg, mit Aufschlag (nur für breaker).
bool Game::Impl::passable(const Grunt& g, TilePos p, bool block_grunts, int32_t& extra, bool through) const {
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
bool Game::Impl::breaker(const Grunt& g) {
    return (g.ai == "Gauntletz" && g.tool == "GAUNTLETZ") || (g.ai == "TimeBomb" && g.tool == "TIMEBOMB");
}

// Ein Goldziegel obenauf hält dem Handschuh stand: kein Weg für ihn.
bool Game::Impl::gold_against_gauntletz(const Grunt& g, TilePos p) const {
    if (g.tool != "GAUNTLETZ") return false;
    for (const BrickzObj& b : brickz)
        if (b.tile == p) return !b.value.empty() && b.value.back() == 'Y';
    return false;
}

bool Game::Impl::goal_adjacent(const Grunt& g, TilePos target, bool use_tool) const {
    int32_t extra = 0;
    return use_tool || !passable(g, target, kIgnoreGrunts, extra);
}

// Weg ab der nächsten Kachel. found = false, wenn es keinen gibt. Ist from schon Ziel, ist der Weg leer.
std::vector<TilePos> Game::Impl::plan(const Grunt& g, TilePos from, TilePos target, bool use_tool, bool block_grunts,
                                      bool& found, bool through) const {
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
bool Game::Impl::untouchable(const Grunt& g) const {
    return g.action == GruntAction::Entrance || now < g.safe_until;
}

bool Game::Impl::busy(const Grunt& g) {
    return g.moving || g.dying || g.exiting || (g.action != GruntAction::Idle && g.action != GruntAction::AttackIdle);
}

void Game::Impl::set_idle(Grunt& g) {
    if (g.action != GruntAction::Idle) set_action(g, GruntAction::Idle);
}

void Game::Impl::check_idle(Grunt& g) {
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
void Game::Impl::restart(Grunt& g) {
    ++g.gen;
    check_idle(g);
}

// Spielhilfe "Bombz" und "Bomberz": der eigene Bomben-Grunt zündet auf den Befehl hin, ein Bomber sobald er
// jemanden spürt, beide dort, wo sie stehen. Andere Gegnertypen mit Bombe zünden erst neben dem Ziel.
bool Game::Impl::lights_at_once(const Grunt& g) const {
    return g.tool == "BOMB" && (g.ai == "Bomber" || (human(g.team) && g.ai.empty()));
}

// A step after the enemy g.enemy_id. A value: the step is decided with it. None: walk on towards target, which is
// set to the enemy.
std::optional<bool> Game::Impl::chase_step(Grunt& g, TilePos& target) {
    Grunt* e = find_grunt(g.enemy_id);
    // Ghosts are no threat (AttackController.posesThreat, checked anew at every step). An enemy converted in the
    // meantime (now in the own team) is not attacked any more either.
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
    // Game help "Enemy Gruntz": Dumb Chaser, Smart Chaser and Hit & Runner give up when they no longer sense the
    // enemy. A Smart Chaser does not hunt a stronger tool, but strikes back from his reach when he was attacked. A
    // Post Guard leaves his place under no circumstances.
    const bool reach = chebyshev(g.tile, target) == 1 || can_use_ranged(g, target);
    const bool chaser = g.ai == "DumbChaser" || g.ai == "SmartChaser" || g.ai == "HitAndRun";
    // strike_back: after the first attack (engaged) or after a hit an own Grunt no longer follows, he only attacks
    // what stands in reach (Gruntz.exe FUN_0045b5c0).
    if ((chaser && !poses_threat(g, *e)) || (!reach && (g.ai == "PostGuard" || g.strike_back)) ||
        (g.ai == "SmartChaser" && is_weaker(g, *e) && (g.provoked_id != e->id || !reach))) {
        g.walking = false;
        g.enemy_id = 0;
        g.provoked_id = 0;
        return false;
    }
    // After placing it, first away from the time bomb (ai_think), then on.
    if (g.ai == "TimeBomb" && time_bomb_near(g)) {
        g.walking = false;
        g.enemy_id = 0;
        return false;
    }
    // Game help "Toyz": who hands over a toy walks next to the enemy for it, instead of shooting or lighting the bomb
    // (Dizgruntled AttackController.engage shoots first).
    if (g.walk_use_toy && !g.toy.empty() && g.toy != "SCROLL") {
        if (chebyshev(g.tile, target) == 1) return use_toy(g, *e);
        return std::nullopt;
    }
    if (lights_at_once(g) && use_tool_on(g, target)) {
        g.walking = false;
        return true;
    }
    if (use_ranged(g, target, e)) return true;
    if (chebyshev(g.tile, target) == 1) {
        if (g.tool == "BOMB" || g.tool == "TIMEBOMB") return use_tool_on(g, target);
        return start_attack(g, *e);
    }
    return std::nullopt;
}

// A step towards g.walk_target without an enemy. A value: the step is decided with it. None: walk on; use_tool is
// cleared when the tool does not fit the target.
std::optional<bool> Game::Impl::approach_step(Grunt& g, TilePos target, bool& use_tool) {
    if (g.tile == target) {
        g.walking = false;
        return false;
    }
    if (g.ai == "Defender" && find_enemy(g)) return true;  // AIController.onWalk: look for enemies on the way
    if (g.walk_use_toy && !g.toy.empty() && chebyshev(g.tile, target) == 1) {
        g.walking = false;
        return drop_toybox(g, target);
    }
    if (use_tool && (lights_at_once(g) ? use_tool_on(g, target) : use_ranged(g, target, nullptr))) {
        g.walking = false;
        return true;
    }
    if (!use_tool || g.tool.empty() || chebyshev(g.tile, target) != 1) return std::nullopt;
    // Without stamina he waits next to a fitting target until the bar is gone, instead of walking there: at a hole
    // that would be his death (card 3757, help "Stamina": he has to wait until he can again).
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
    g.walk_use_tool = use_tool = false;  // the tool does not fit: walk there (ToolController.useTool false)
    return std::nullopt;
}

// The next tile on the way to target; past other Gruntz if they block it, a few retries later.
bool Game::Impl::walk_step(Grunt& g, TilePos target, bool use_tool) {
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

bool Game::Impl::continue_walk(Grunt& g) {
    TilePos target = g.walk_target;
    bool use_tool = g.walk_use_tool;
    if (g.enemy_id) {
        if (const std::optional<bool> decided = chase_step(g, target)) return *decided;
        use_tool = true;  // next to the enemy
    } else {
        if (const std::optional<bool> decided = approach_step(g, target, use_tool)) return *decided;
    }
    return walk_step(g, target, use_tool);
}

// Kein freier Weg zum Gegner: dem Weg durch das Brechbare folgen. Steht es vor ihm, bricht der Handschuh es auf;
// der Zeitbomber legt die Bombe zu seinen Füßen und geht zurück (wo er sie legt, ist vermutet).
bool Game::Impl::break_through(Grunt& g, TilePos target) {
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

bool Game::Impl::time_bomb_near(const Grunt& g) const {
    for (const TimeBombObj& b : timebombs)
        if (chebyshev(b.tile, g.tile) <= 1) return true;
    return false;
}

bool Game::Impl::check_tile(Grunt& g) {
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
    if (human(g.team)) speak_voice_triggers(g, p);
    if (battle) {
        if (try_conquer(g, p)) return true;
    } else {
        for (const FortObj& f : forts)
            if (chebyshev(f.center, p) <= 1 && starts_with(g.tool, "WARPSTONE")) {
                win(g);
                return true;
            }
    }
    return follow_arrow(g, p);
}

void Game::Impl::speak_voice_triggers(Grunt& g, TilePos p) {
    for (VoiceTriggerObj& v : voice_triggers) {
        const int dx = p.x - v.tile.x, dy = p.y - v.tile.y;
        if (v.spoken || (dx == 0 && dy == 0) || dx < -v.left || dx > v.right || dy < -v.top || dy > v.bottom) continue;
        v.spoken = true;
        voice(g, v.voice, {});
    }
}

// Arrows and intersections push the Grunt on. true: he moves.
bool Game::Impl::follow_arrow(Grunt& g, TilePos p) {
    Facing dir = g.facing;
    const bool cross = TileRules::is_intersection(tile_at(p));
    if (!cross && !TileRules::arrow_direction(tile_at(p), dir)) return false;
    int dx = 0, dy = 0;
    facing_delta(dir, dx, dy);
    const TilePos to{p.x + dx, p.y + dy};
    // Unlike an arrow, the intersection pushes nobody into a wall (assumed).
    if (cross && (!valid(to) || has(to, kTraitSolid | kTraitNogo))) return false;
    g.walking = false;
    const bool forced = true;
    if (valid(to)) return move(g, to, forced);
    return false;
}

// Was der Grunt auf p aufhebt. In Questz nimmt der Gegner nur Spielzeugkisten (Gruntz.exe FUN_004996E0 und
// FUN_004985D0, Art 0x55), in Battlez jeder
// außer bei Hilfebüchern (Computerspieler dort nicht untersucht). Der Warpstein-Träger nimmt kein Werkzeug, sonst
// wäre der Stein weg (Spielhilfe: er kann ihn nur tragen; dass er darüber läuft, ist vermutet).
ItemObj* Game::Impl::item_for(const Grunt& g, TilePos p) {
    for (ItemObj& it : items) {
        if (!it.present || it.hidden || it.tile != p) continue;
        if (it.item != "TOYBOX" && (it.help || !battle) && !human(g.team)) continue;
        if (starts_with(g.tool, "WARPSTONE") && item_type(it.item) == ItemType::Tool) continue;
        return &it;
    }
    return nullptr;
}

// picking: der Grunt hebt hier gerade auf, die Kachel bröckelt erst danach.
bool Game::Impl::check_tile_death(Grunt& g, bool picking) {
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

void Game::Impl::lose_tool(Grunt& g) {
    const std::string t = g.tool == "TOOBWATER" ? "TOOB" : g.tool;
    animate("GRUNTZ/ANIZ/" + t + "GRUNT/LOSEITEM", "GRUNTZ/IMAGEZ/" + t + "GRUNT/LOSEITEM", g.tile,
            "GRUNTZ/SOUNDZ/" + t + "GRUNT/LOSEITEM");
    g.tool.clear();
    g.rate = 600;
}

void Game::Impl::start_flying(Grunt& g) {
    if (g.flying) return;
    g.flying = true;
    schedule(kFlyRate, Task{TaskKind::Fly, g.id, ++g.fly_gen, {}, 0});
}

void Game::Impl::stop_flying(Grunt& g) {
    if (!g.flying) return;
    g.flying = false;
    ++g.fly_gen;
}

void Game::Impl::hurt(Grunt& g, int count) {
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

}  // namespace gruntz
