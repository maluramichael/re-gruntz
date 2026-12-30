// Computer control: whom a grunt attacks, follows, flees from, and what it works on.
#include "game/game_impl.h"

namespace gruntz {

namespace {}  // namespace

// ---- KI (stark vereinfacht: stehen, Nachbarn angreifen, Jäger verfolgen) ----
// ---- KI (Dizgruntled AIController, AttackController.chase, posesThreat, getAlertDistance) ----
// Dizgruntled reagiert auf Ereignisse (checkAlert beim Betreten einer Kachel), hier denkt die KI alle 500 ms.
int Game::Impl::alert_distance(const Grunt& g) {
    int d = g.alert_distance;
    if (const RangedInfo* r = ranged_info(combat_tool(g))) d += r->range - 2;
    return d;
}
bool Game::Impl::poses_threat(const Grunt& g, const Grunt& e) const {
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
bool Game::Impl::is_weaker(const Grunt& g, const Grunt& e) {
    return tool_info(combat_tool(e)).damage > tool_info(combat_tool(g)).damage;
}
bool Game::Impl::chase(Grunt& g, Grunt& e) {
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
bool Game::Impl::find_enemy(Grunt& g) {
    std::vector<Grunt*> threats;
    for (Grunt& o : grunts)
        if (poses_threat(g, o)) threats.push_back(&o);
    std::stable_sort(threats.begin(), threats.end(), [&](const Grunt* a, const Grunt* b) {
        return chebyshev(a->occupied(), g.tile) < chebyshev(b->occupied(), g.tile);
    });
    for (Grunt* e : threats) {
        if (g.ai == "SmartChaser" && is_weaker(g, *e)) continue;
        if (g.ai == "Toyer" && (g.toy.empty() || g.toy == "SCROLL")) continue;
        // Spielhilfe "Tool Thievez": wird erst auf einen Grunt mit Werkzeug aufmerksam. Hat der Dieb schon eines,
        // greift er jeden an (vermutet).
        if (g.ai == "ToolThief" && g.tool.empty() && e->tool.empty()) continue;
        // Leine (onWalk): Defender und ObjectGuard jagen niemanden, der zu weit vom bewachten Punkt steht
        if ((g.ai == "Defender" || g.ai == "ObjectGuard") && chebyshev(g.guard, e->occupied()) > alert_distance(g) + 2)
            continue;
        if (chase(g, *e)) return true;
    }
    return false;
}
bool Game::Impl::walk_to(Grunt& g, TilePos target, bool use_tool) {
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
bool Game::Impl::work_tiles(Grunt& g, uint64_t trait) {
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
bool Game::Impl::suck_goo(Grunt& g) {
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
bool Game::Impl::guard_object(Grunt& g) {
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
void Game::Impl::flee(Grunt& g, int32_t enemy_id) {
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
bool Game::Impl::continue_flee(Grunt& g) {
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
bool Game::Impl::flee_time_bomb(Grunt& g) {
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
bool Game::Impl::ai_think(Grunt& g) {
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

}  // namespace gruntz
