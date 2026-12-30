// Toys and spells of the rules: give, play, break, scroll effects.
#include "game/game_impl.h"

namespace gruntz {

namespace {

constexpr uint32_t kFreezeDuration = 10000;  // FREEZE_DURATION (DeathController)
constexpr int kSpellBallRate = 300;          // ATTRIBUTEZ [Spellz] RollingBallzSpeed
constexpr uint32_t kSpellBallTime = 5000;    // ATTRIBUTEZ [Spellz] RollingBallzTime
// ATTRIBUTEZ [Spellz] FreezeRadius, HealthRadius; Auferstehen ebenso (Exe-Schlüssel RessurectionRadius).
constexpr int kSpellRadius = 8;

}  // namespace

// ---- Spielzeug (Dizgruntled ToyController) ----
// Gegner neben dem Grunt bekommt das Spielzeug und spielt, der Geber ist es los.
bool Game::Impl::use_toy(Grunt& giver, Grunt& target) {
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
bool Game::Impl::box_fits(const Grunt& g, TilePos p) const {
    int32_t extra = 0;
    if (!passable(g, p, kBlockGrunts, extra) || (traits_at(p) & (kTraitDeath | kTraitHole | kTraitWater))) return false;
    for (const ItemObj& it : items)
        if (it.present && !it.hidden && it.tile == p) return false;
    return true;
}
bool Game::Impl::drop_toybox(Grunt& g, TilePos p) {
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
void Game::Impl::play_toy(Grunt& g, const std::string& toy, int spell, bool own) {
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
void Game::Impl::travel_toy(Grunt& g) {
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
void Game::Impl::break_toy(Grunt& g) {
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
void Game::Impl::refill_wings(Grunt& g) {
    if (g.tool == "WINGZ") g.flight = 20;
}
void Game::Impl::finish_toy(Grunt& g) {
    if (g.play_own && g.play_toy == "SCROLL") g.toy.clear();
    g.play_toy.clear();
    g.play_break = false;
    g.play_own = false;
    refill_wings(g);
    set_idle(g);
    check_idle(g);
}
// Eigenes Spiel abbrechen (neuer Befehl, GruntController.canWalk erlaubt das bei eigenem Spielzeug).
void Game::Impl::stop_toy(Grunt& g) {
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
void Game::Impl::cast_spell(Grunt& caster, int spell) {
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
std::string Game::Impl::random_toy() {
    std::string toy;
    do toy = toy_from_index(23 + int32_t(random(10)));
    while (toy.empty() || toy == "SCROLL");
    return toy;
}
// Teleport: der Grunt landet auf einer zufälligen freien, ungefährlichen Kachel der Karte (Spielhilfe "Teleport
// Spellz").
void Game::Impl::teleport_random(Grunt& g) {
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
void Game::Impl::resurrect(const Grunt& caster) {
    for (size_t i = puddles.size(); i-- > 0;) {
        const PuddleObj d = puddles[i];
        if (d.sucking || chebyshev(d.tile, caster.tile) > kSpellRadius || occ[size_t(index(d.tile))]) continue;
        remove_puddle(i);
        animate("GAME/ANIZ/FLASH", "GAME/IMAGEZ/LIGHTING/FLASH", d.tile);
        schedule(Game::kStepMs, Task{TaskKind::Resurrect, caster.team, 0, d.tile, 0});
    }
}
void Game::Impl::spawn_resurrected(int team, TilePos p) {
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
void Game::Impl::spell_balls(TilePos from) {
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
void Game::Impl::freeze(Grunt& g) {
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

}  // namespace gruntz
