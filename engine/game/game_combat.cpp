// Combat of the rules: deaths, ranged weapons, melee, knockback and damage.
#include "game/game_impl.h"

namespace gruntz {

namespace {

constexpr bool kAttackCost = true;  // charge_stamina: Kosten eines Angriffs
// ATTRIBUTEZ [Projectile] BoomerangProjectileTimePerTile 200: der ganze Kreis dauert 400 ms je Kachel Abstand.
constexpr int kBoomerangMsPerTile = 400;
// ATTRIBUTEZ [Projectile] WingzProjectileTimePerTile; dass der Wert hier wirklich je Kachel gilt, ist vermutet.
constexpr int kTornadoMsPerTile = 500;
constexpr uint32_t kHitTick = 50;       // HIT_TICK (ProjectileController): Bumerang trifft unterwegs
constexpr int32_t kHitDistance = 16;    // HIT_DISTANCE (ProjectileController), Pixel
constexpr int kThrowArc = 60;           // Scheitelhöhe der Würfe, Pixel (draw_projectile)
constexpr int32_t kBoomerangLift = 10;  // Bumerang über seinem Schatten, Pixel

}  // namespace

// ---- Tod (DeathController) ----
void Game::Impl::interrupt(Grunt& g) {
    ++g.gen;
    // ToolController.cancelSuck: die Pfütze ist wieder frei.
    if (g.suck_puddle) {
        for (PuddleObj& d : puddles)
            if (d.id == g.suck_puddle) d.sucking = false;
        g.suck_puddle = 0;
    }
}
void Game::Impl::set_death(Grunt& g, const std::string& kind, uint32_t duration) {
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
void Game::Impl::explode(Grunt& g) {
    if (g.dying) return;
    int32_t x = 0, y = 0;
    position(g, x, y);
    set_death(g, "EXPLODE");
    sound("GRUNTZ/SOUNDZ/DEATHZ/DEATHZEXPLODE1A", x, y);
    voice(g, "VOICES/DEATHZ/EXPLODE", {"A", "B", "C", "D", "E", "F"});
}
void Game::Impl::squash(Grunt& g) {
    if (g.dying) return;
    int32_t x = 0, y = 0;
    position(g, x, y);
    set_death(g, "SQUASH");
    sound("GRUNTZ/SOUNDZ/DEATHZ/DEATHZSQUASH1A", x, y);
}
// Lebenspunkte 0: Todesanimation des Werkzeugs (GruntPose.death_kind leer = DEATH.ANI).
void Game::Impl::goo(Grunt& g) {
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
void Game::Impl::death_done(Grunt& g) {
    // DeathController.spawnPuddle: nach dem Glibber-Tod bleibt eine Pfütze, außer mit Schweißgerät oder
    // Schwerkraftstiefeln (noPuddle).
    if (g.death_kind.empty() && g.tool != "WELDER" && g.tool != "GRAVITYBOOTZ" && g.action == GruntAction::Death)
        spawn_puddle(gruntz::tile_at(g.death_x, g.death_y), g.color);
    g.removed = true;
    g.dying = false;
    check_lost();
}
void Game::Impl::check_lost() {
    if (state != GameState::Running || exit_started || destructing) return;
    if (battle) {
        battle_check_no_grunts();
        return;
    }
    if (!warpstone_lost)
        for (const Grunt& g : grunts)
            if (g.team == 0 && (!g.removed)) return;
    lose(king_dies() ? kKingDeath + kKingGoneDelay : kLostDelay);
}
// Warlord::PlayDeath (Gruntz.exe 1.01, 0x00445510): with the defeat the king dies as well.
bool Game::Impl::king_dies() {
    bool found = false;
    for (const FortObj& f : forts) {
        if (f.team != 0) continue;
        ObjectChange c;
        c.kind = ObjectChange::Kind::PlayExtra;
        c.wwd_index = f.wwd_index;
        c.image_set = "GRUNTZ/IMAGEZ/WARLORDZ/KING/DEATH";
        c.ani = "GRUNTZ/ANIZ/WARLORDZ/KING/DEATH.ANI";
        c.color = team_color_name(0);
        object_changes.push_back(c);
        found = true;
    }
    return found;
}
void Game::Impl::lose(uint32_t dialog_delay) {
    state = GameState::Lost;
    lost_delay = dialog_delay;
    push_event(GameEventKind::Lost, 0, 0);
}

// ---- Fernkampf (AttackController.canUseRangedTool, useRangedTool, spawnProjectile, finishRangedAttack) ----
bool Game::Impl::can_use_ranged(const Grunt& g, TilePos target) {
    const RangedInfo* r = ranged_info(combat_tool(g));
    const int d = chebyshev(g.tile, target);
    return r && d >= 1 && d <= r->range;
}
bool Game::Impl::use_ranged(Grunt& g, TilePos target, Grunt* enemy) {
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
    schedule_grunt(g, uint32_t(tool_info(tool).attack_delay), TaskKind::SpawnProjectile, target, enemy ? enemy->id : 0);
    return true;
}
void Game::Impl::spawn_projectile(Grunt& g, TilePos target, int32_t enemy) {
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
        p.duration = uint32_t(kTornadoMsPerTile * std::hypot(double(target.x - g.tile.x), double(target.y - g.tile.y)));
    projectiles.push_back(p);  // gezeichnet wird in step (draw_projectile)
    schedule(p.duration, Task{TaskKind::ProjectileImpact, p.id, 0, {}, 0});
    if (tool == "BOOMERANG" || tool == "WINGZ") schedule(kHitTick, Task{TaskKind::ProjectileTick, p.id, 0, {}, 0});
    charge_stamina(g, kAttackCost);
    schedule_grunt(g, uint32_t(info.attack_delay), TaskKind::FinishRanged, {}, enemy);
}
void Game::Impl::finish_ranged(Grunt& g, int32_t enemy) {
    set_action(g, GruntAction::AttackIdle);
    flee(g, enemy);
    if (g.tool == "BOOMERANG") {  // fliegt, bis er zurückkommt
        g.tool.clear();
        g.rate = tool_info(g.tool).rate;
    }
    check_idle(g);
}
Game::Impl::Projectile* Game::Impl::find_projectile(int32_t id) {
    for (Projectile& p : projectiles)
        if (p.id == id) return &p;
    return nullptr;
}
void Game::Impl::remove_projectile(int32_t id) {
    projectiles.erase(
        std::remove_if(projectiles.begin(), projectiles.end(), [&](const Projectile& p) { return p.id == id; }),
        projectiles.end());
}
// Bumerang: Kreis durch Start und Ziel, gegen den Uhrzeigersinn (getBoomerangPosition, getRadialPosition).
void Game::Impl::boomerang_position(const Projectile& p, double t, int32_t& x, int32_t& y) {
    const double sx = tile_center(p.from.x), sy = tile_center(p.from.y);
    const double cx = (sx + tile_center(p.target.x)) / 2, cy = (sy + tile_center(p.target.y)) / 2;
    const double a = std::atan2(sy - cy, sx - cx) - t * 2 * 3.14159265358979;
    const double radius = std::hypot(sx - cx, sy - cy);
    x = int32_t(std::lround(cx + std::cos(a) * radius));
    y = int32_t(std::lround(cy + std::sin(a) * radius));
}
void Game::Impl::projectile_hit(Projectile& p, int32_t x, int32_t y) {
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
int Game::Impl::reflect_damage(const Grunt& e, Grunt* by, int damage) {
    if (e.powerup != "REACTIVEARMOR") return damage;
    const int own = int(std::lround(damage * 0.75));
    if (by && by->alive() && by->powerup != "INVULNERABILITY") by->health = std::max(0, by->health - own);
    return damage - own;
}
// AttackController.struckByProjectile: Schweißer verbrennt (außer Gun-Hat-Träger), Gun-Hat-Träger nehmen halben
// Schaden, Nerf-Treffer stoßen eine Kachel in Flugrichtung weg. Unverwundbare verbrennen nicht (Spielhilfe), und
// mit reaktiver Rüstung wird auch der Schweißerschaden geteilt statt zu verbrennen (vermutet).
void Game::Impl::struck_by_projectile(Grunt& e, const Projectile& p) {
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
void Game::Impl::projectile_impact(int32_t id) {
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
        const bool fell = lobbed(p->type) && p->hit.empty() && has(p->target, kTraitWater | kTraitHole | kTraitDeath);
        animate("GRUNTZ/ANIZ/" + p->type + "GRUNT/" + (fell ? "PROJECTILEFALL" : "PROJECTILEIMPACT"),
                "GRUNTZ/IMAGEZ/" + p->type + "GRUNT/PROJECTILE/OBJECT", p->target, "", true);
    }
    remove_visual(p->visual);
    remove_visual(p->shadow);
    remove_projectile(id);
}
// Stein, Gun Hat, Nerfgun und Schweißgerät fliegen im Bogen, Bumerang und Tornado auf gleicher Höhe.
bool Game::Impl::lobbed(const std::string& type) {
    return type != "BOOMERANG" && type != "WINGZ";
}
double Game::Impl::flight(const Projectile& p) const {
    return std::max(0.0, std::min(1.0, double(now - p.start) / p.duration));
}
// Punkt am Boden: Bumerang im Kreis, sonst gerade vom Werfer zum Ziel.
void Game::Impl::projectile_position(const Projectile& p, double t, int32_t& x, int32_t& y) const {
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
void Game::Impl::draw_projectile(Projectile& p) {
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
void Game::Impl::projectile_tick(int32_t id) {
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
void Game::Impl::engaged(Grunt& g) const {
    if (human(g.team) && g.ai.empty()) g.strike_back = true;
}
bool Game::Impl::start_attack(Grunt& g, Grunt& e) {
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
void Game::Impl::attack_hit(Grunt& g, int32_t enemy_id) {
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
void Game::Impl::convert(Grunt& e, const Grunt& by) {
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
void Game::Impl::struck_by_grunt(Grunt& e, Grunt& by, int damage) {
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
bool Game::Impl::knockable(const Grunt& e, TilePos from, TilePos to) const {
    if (!valid(to) || !can_move_between(from, to) || has(to, kTraitNogo | kTraitSolid)) return false;
    const int32_t o = occ[size_t(index(to))];
    return o == 0 || o == e.id;
}
// AttackController.getSlideTarget: eine Kachel weg, nicht mit Schwerkraftstiefeln. Wen ein Pfeil gerade schiebt,
// stößt es vom Pfeil aus zurück (Hilfebuch Level 29 bei (77,64), Karte 3584: "when he is on an arrow, he will still
// be knocked back"). Andere Gruntz mitten im Schritt werden nicht gestoßen: ob das Original das tut, ist nicht
// belegt (nur Dizgruntled tut es). Wer schon rutscht, rutscht erst zu Ende (vermutet).
void Game::Impl::slide(Grunt& e, int dx, int dy) {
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
        e.tile = from;  // ponytail: das Bild springt höchstens eine Kachel vor, statt von der Zwischenlage zu rutschen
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
bool Game::Impl::stop_hit_toy(Grunt& e) {
    if (e.action != GruntAction::Play || e.play_break) return false;
    stop_toy(e);
    return true;
}
// AttackController.struckForDamage: Unverwundbar nimmt keinen Schaden (Spielhilfe: durch keinen Angriff), ein
// eingefrorener Grunt zerspringt (DeathController.shatter).
void Game::Impl::struck_for_damage(Grunt& e, int damage, TilePos from, int32_t by_id) {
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

}  // namespace gruntz
