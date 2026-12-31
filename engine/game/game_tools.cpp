// Tool use of the rules: goo, spy, wand, bricks, bombs, digging and breaking.
#include "game/game_impl.h"

namespace gruntz {

namespace {

constexpr bool kByExplosion = true;         // break_tile: durch eine Explosion
constexpr bool kEdgeBlast = false;          // Explosion: Rand
constexpr uint32_t kGauntletzDelay = 1200;  // GAUNTLETZ_DELAY (ToolController)
// Goober (ToolController): ansetzen, saugen, ausruhen; Kochen im Team (GOOBER_*_DELAY).
constexpr uint32_t kGooberStart = 800;
constexpr uint32_t kGooberFinish = 3300;
constexpr uint32_t kGooberIdle = 2000;
constexpr uint32_t kGooberCook = 5000;
constexpr uint32_t kFinishDelay = 600;                         // FINISH_DELAY (ToolController)
constexpr uint32_t kShovelDelays[4] = {600, 1200, 1200, 800};  // SHOVEL_DIG1..3, SHOVEL_FINISH_DIG (ToolController)
constexpr uint32_t kSpyDelay = 1920;                           // SPY_DELAY (ToolController)
constexpr uint32_t kWandDelay = 1120;                          // WAND_DELAY
constexpr uint32_t kBrickDelay = 2400;                         // BRICK_DELAY
constexpr int kBombRunRate = 200;                              // MoveController.run
constexpr uint32_t kTimeBombDelay = 800;                       // TIMEBOMB_DELAY (ToolController)
constexpr uint32_t kTimeBombSlowTick = 1000,
                   kTimeBombSlow = 4000;  // SLOW_TICK, ATTRIBUTEZ [Projectile] TimeBombSlowTime
constexpr uint32_t kTimeBombFastTick = 200, kTimeBombFast = 1000;  // FAST_TICK, FAST_DURATION
constexpr uint32_t kTimeBombHidden = 2000;  // HIDDEN_DURATION: Zeitbombe unter einem Fels tickt gleich schnell

}  // namespace

// ---- Werkzeuge (ToolController) ----
// Werkzeug im Kampf (ToolController.getTool): Bekehrung kämpft als HAREKRISHNA, Todesberührung als REAPER.
std::string Game::Impl::combat_tool(const Grunt& g) {
    if (g.powerup == "CONVERSION") return "HAREKRISHNA";
    if (g.powerup == "DEATHTOUCH") return "REAPER";
    return g.tool;
}
void Game::Impl::charge_stamina(Grunt& g, bool attack) {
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
bool Game::Impl::tool_fits(const Grunt& g, TilePos p) {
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
bool Game::Impl::harmless(const Grunt& g) const {
    if (!human(g.team) || !g.ai.empty()) return false;
    const std::string tool = combat_tool(g);
    return tool == "WAND" || starts_with(tool, "WARPSTONE");
}
// can_act with a tool armed (T, the chip of the Action Optionz).
bool Game::Impl::can_aim_tool(const Grunt& g, TilePos p, bool enemy, const std::string& tool) {
    // Ranged weapon: only in reach (game help "Weapon Range Line"), tornados only at enemies ("Wingz").
    if (ranged_info(tool)) return can_use_ranged(g, p) && (enemy || tool != "WINGZ");
    if (enemy || g.tool == "BOMB" || g.tool == "SPY") return true;  // a spy anywhere: he lights all around (assumed)
    if (g.tool == "SPRING") {
        int32_t extra = 0;
        return passable(g, p, kIgnoreGrunts, extra);
    }
    return tool_fits(g, p);
}

// can_act without anything armed: enemies with every tool (assumed), else only the five tools for which the help says
// "left-click when the dynamic mouse pointer changes".
bool Game::Impl::can_point_tool(const Grunt& g, TilePos p, bool enemy) {
    if (enemy) return true;
    if (g.tool == "SPY") {
        // Game help "Spyz": bricks, breakables, dirt mounds and toy boxes (mapping to the tiles assumed).
        if (brickz_at(p) || has(p, kTraitBreak | kTraitDig)) return true;
        for (const ItemObj& it : items)
            if (it.present && !it.hidden && it.item == "TOYBOX" && it.tile == p) return true;
        return false;
    }
    return g.tool != "TIMEBOMB" && tool_fits(g, p);
}

// See Game::can_act.
bool Game::Impl::can_act(const Grunt& g, TilePos p, Game::Aim aim) {
    if (state != GameState::Running || !g.alive() || g.exiting || !valid(p)) return false;
    const Grunt* o = grunt_on(p);
    const bool enemy = o && o->team != g.team && o->alive() && o->powerup != "GHOST";
    if (aim == Game::Aim::Toy) {
        if (g.toy.empty() || g.toy == "SCROLL") return false;
        if (p == g.tile) return !busy(g);  // play himself (Dizgruntled InputController.useDragItem)
        return o ? enemy : box_fits(g, p);
    }
    // Own Gruntz are no target: a click on them selects them.
    if (g.tool.empty() || harmless(g) || p == g.tile || (o && !enemy)) return false;
    if (aim == Game::Aim::Tool) return can_aim_tool(g, p, enemy, combat_tool(g));
    return can_point_tool(g, p, enemy);
}
bool Game::Impl::use_tool_on(Grunt& g, TilePos target) {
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
        item_voice(g, "VOICES/GRUNTZ/SPYGRUNT/ITEM", {"L", "M", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K"});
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

// ToolController.startSuck, finishSuck, cookGrunt
void Game::Impl::start_suck(Grunt& g, int32_t puddle_id) {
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
void Game::Impl::finish_suck(Grunt& g, int32_t puddle_id) {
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
bool* Game::Impl::free_oven(int team) {
    for (bool& oven : ovens[team])
        if (!oven) return &oven;
    return nullptr;
}
// Der volle Brunnen kocht, sobald ein Ofen frei ist: Spielhilfe "Goober Strawz" ("your first available Grunt
// oven"), Gruntz.exe FUN_005055b0.
void Game::Impl::start_cooking(int team, TilePos at) {
    if (cooking[team] || goo_count[team] < 4 || !free_oven(team)) return;
    cooking[team] = true;
    sound("GAME/SOUNDZ/GOOCOOKING1", tile_center(at.x), tile_center(at.y));
    schedule(kGooberCook, Task{TaskKind::CookGrunt, team, 0, at, 0});
}
void Game::Impl::cook_grunt(int team, TilePos at) {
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
BrickzObj* Game::Impl::brickz_at(TilePos p) {
    for (BrickzObj& b : brickz)
        if (b.tile == p) return &b;
    return nullptr;
}
// ToolController.finishSpy: zeigt 5 x 5 Kacheln um den Spion versteckte Gegenstände und Ziegel (HIDDENITEM).
// Spielzeugkisten dort gehören danach dem Team des Spions und tragen dessen Farbe (Spielhilfe "Toy Boxez"; dass es
// alle Kisten im Feld sind, ist vermutet). Welches Spielzeug drin ist, zeigt die Engine noch nicht.
// ponytail: ohne die Lichtfarbe (rot für Zeitbomben, sonst grün), GameEvent trägt keine Farbe.
void Game::Impl::finish_spy(Grunt& g) {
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
void Game::Impl::claim_box(ItemObj& it, int team) {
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
void Game::Impl::finish_wand(Grunt& g) {
    if (g.spell || battle) cast_spell(g, g.spell);
    charge_stamina(g, kStepCost);
    g.health = std::max(0, g.health - 5);
    set_idle(g);
    check_idle(g);
}
// ToolController.finishBrick, BrickzController.addBrick: ein normaler Ziegel (N) oben drauf.
void Game::Impl::finish_brick(Grunt& g, TilePos target) {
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
void Game::Impl::run_step(Grunt& g) {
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
void Game::Impl::explode_bomb(Grunt& g) {
    int32_t x = 0, y = 0;
    position(g, x, y);
    g.running = false;
    sound("GRUNTZ/SOUNDZ/BOMBGRUNT/BOMBZGRUNTD1", x, y);
    explode_tile(g.tile, kMiddleBlast);
}
// TileController.explodeTile: 3 x 3 Kacheln, Brechbares bricht, Grunts explodieren (außer unverwundbar).
void Game::Impl::explode_tile(TilePos p, bool middle) {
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
void Game::Impl::spawn_time_bomb(TilePos p, bool fast) {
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
void Game::Impl::time_bomb_fast(int32_t id, uint32_t duration) {
    for (const TimeBombObj& b : timebombs)
        if (b.id == id) {
            sound("GAME/SOUNDZ/TIMEBOMB1", tile_center(b.tile.x), tile_center(b.tile.y));
            for (uint32_t i = 1; i <= duration / kTimeBombFastTick; ++i)
                schedule(i * kTimeBombFastTick, Task{TaskKind::TimeBombTick, id, 0, b.tile, 0});
            schedule(duration, Task{TaskKind::TimeBombExplode, id, 0, b.tile, 0});
            return;
        }
}
void Game::Impl::time_bomb_explode(int32_t id) {
    for (size_t i = 0; i < timebombs.size(); ++i)
        if (timebombs[i].id == id) {
            const TilePos p = timebombs[i].tile;
            timebombs.erase(timebombs.begin() + std::ptrdiff_t(i));
            explode_tile(p, kMiddleBlast);
            return;
        }
}
void Game::Impl::tool_break(Grunt& g, TilePos target) {
    break_tile(target, &g);
    if (!g.tool.empty()) charge_stamina(g, kStepCost);
    schedule_grunt(g, kFinishDelay, TaskKind::FinishTool);
}
void Game::Impl::tool_dig(Grunt& g, TilePos target, int step) {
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
void Game::Impl::break_tile(TilePos target, Grunt* by, bool explosion) {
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
void Game::Impl::break_rock(GiantRockObj& r) {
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
void Game::Impl::break_brick(BrickzObj& b, Grunt* by, bool explosion) {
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
    animate("GAME/ANIZ/BRICKBREAK", "GAME/IMAGEZ/" + (col == colors.end() ? std::string() : col->second) + "BRICKBREAK",
            b.tile, "GAME/SOUNDZ/BRICKBREAK");
    b.value.pop_back();
    const int32_t t = rules->first_tile_of(b.value.empty() ? "METAL_TILE" : "BRICKZ_" + b.value);
    if (t > 0) set_tile(b.tile, t);
    if (b.value.empty())
        if (ItemObj* it = hidden_item_at(b.tile)) reveal(*it);
    update_tile(b.tile);
}

}  // namespace gruntz
