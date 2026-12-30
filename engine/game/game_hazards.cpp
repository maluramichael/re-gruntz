// Hazards of the rules: static traps, spot lights, movers, rolling balls, droppers.
#include "game/game_impl.h"

namespace gruntz {

namespace {

constexpr int kHazardAniPad =
    500;  // ATTRIBUTEZ [Hazardz] AniPad: Fallenfenster = Animation + AniPad (FUN_004fb8d0)
// ATTRIBUTEZ [Hazardz] ObjectDropperDelay, DroppedObjectYOffset, DroppedObjectTimePerTile (200 ms je 32 Pixel).
constexpr uint32_t kDropperDelay = 5000;
constexpr uint32_t kDropFall = kDropHeight / 32 * 200;
constexpr uint32_t kCloudFlashTime = 2000;  // ATTRIBUTEZ [Hazardz] RainCloudFlashTime

}  // namespace

// Bild eines Objekts ersetzen: das WWD-Bild bzw. das zuletzt gezeigte verschwindet, ein neues erscheint.
void Game::Impl::replace_visual(int& wwd_index, int32_t& visual, int x, int y, const std::string& images,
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
std::string Game::Impl::area_dir() const { return "AREA" + std::to_string(rules->area()); }

// ---- Fallen (StaticHazardController): ausbrechen, in Abständen töten, ruhen ----
void Game::Impl::show_hazard(HazardObj& hz) {
    replace_visual(hz.wwd_index, hz.visual, tile_center(hz.tile.x), tile_center(hz.tile.y),
                   area_dir() + "/IMAGEZ/STATICHAZARD",
                   area_dir() + "/ANIZ/STATICHAZARD" + (hz.idle ? "IDLE" : "GO") + ".ANI", "", 1);
}
int Game::Impl::hazard_time() const {
    const int time = rules->area_info().static_hazard_time;
    return time ? time : 1000;
}
// Ausbruch von length ms, der nächste beginnt next ms nach diesem Anfang.
void Game::Impl::hazard_emit(size_t i, int length, int next) {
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
void Game::Impl::hazard_emit(size_t i) { hazard_emit(i, hazard_time(), hazard_time() + kHazardAniPad + hazards[i].period); }
void Game::Impl::hazard_idle(size_t i, int wait) {
    HazardObj& hz = hazards[i];
    hz.idle = true;
    show_hazard(hz);
    schedule(uint32_t(wait), Task{TaskKind::HazardEmit, int32_t(i), 0, {}, 0});
}
// Gruntz.exe FUN_004fc1e0/FUN_004fc2d0: ab points ms nach dem Laden ein Takt aus Fenster (Animation + AniPad) und
// Pause (damage; ohne damage so lang wie das Fenster, die Animation läuft dann in beiden Hälften). Ein Ausbruch
// beginnt, sobald die Falle im Fenster rechnet, und endet spätestens mit ihm.
void Game::Impl::hazard_start(size_t i, uint32_t lead) {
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
void Game::Impl::hazard_kill(size_t i) {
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
void Game::Impl::spot_position(const SpotObj& s, uint32_t t, int32_t& x, int32_t& y) {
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
Grunt* Game::Impl::hazard_target(int32_t lx, int32_t ly, int reach, bool all_teams) {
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
void Game::Impl::spot_check(size_t i) {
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
void Game::Impl::mover_position(const MoverObj& m, uint32_t t, double& x, double& y) {
    const TilePos a = m.points[m.at], b = m.points[(m.at + 1) % m.points.size()];
    const double ax = tile_center(a.x), ay = tile_center(a.y), bx = tile_center(b.x), by = tile_center(b.y);
    const double seg = m.rate * std::hypot(bx - ax, by - ay) / kTileSize;
    const double f = seg > 0 ? std::min(1.0, std::max(0.0, double(t - m.start) / seg)) : 1.0;
    x = ax + (bx - ax) * f;
    y = ay + (by - ay) * f;
}
// UFOController.getSpotLightPosition: 64 Pixel links und rechts, dreht in 2 * rotateRate, neu ab je rotateRate.
void Game::Impl::ufo_light(const MoverObj& m, int parity, double& x, double& y) const {
    mover_position(m, now, x, y);
    const double turn = std::min(1.0, std::max(0.0, double(now - m.rotate_start) / (m.rotate_rate * 2.0)));
    const double angle =
        (parity > 0 ? 0.0 : 3.14159265358979) + turn * 2 * 3.14159265358979 * (m.clockwise ? 1 : -1);
    x += std::cos(angle) * 64;
    y += std::sin(angle) * 64;
}
void Game::Impl::move_visual(int32_t id, double x, double y) {
    ObjectChange c;
    c.kind = ObjectChange::Kind::Moved;
    c.item_id = id;
    c.x = int32_t(std::lround(x));
    c.y = int32_t(std::lround(y));
    object_changes.push_back(c);
}
// DeathController.melt: Tod MELT, Pfütze sofort.
void Game::Impl::melt(Grunt& g) {
    if (g.dying) return;
    int32_t x = 0, y = 0;
    position(g, x, y);
    set_death(g, "MELT");
    sound("GRUNTZ/SOUNDZ/DEATHZ/DEATHZMELT1A", x, y);
    spawn_puddle(g.tile, g.color);
}
// Lightning of the rain cloud (Gruntz.exe RainCloud::Strike 0x004b43e0, on the way PathHazard::Update 0x004b4010):
// the area is half the picture (84x84, meaning of the picture fields assumed, seen on the original in level 25).
void Game::Impl::cloud_hit(MoverObj& m, int32_t x, int32_t y) {
    Grunt* g = hazard_target(x, y, 42);
    if (!g) return;
    set_death(*g, "ELECTROCUTE");
    sound(area_dir() + "/SOUNDZ/CLOUDHAZARDKILL", x, y);  // 0x004b4630
    m.flash_end = now + kCloudFlashTime;
}
// Flash after a hit (Gruntz.exe FUN_004b4340 and RainCloud::Strike 0x004b43e0): a clock of 200 ms shared by all
// clouds swaps the darkening table for the one of the spot lights in its first half.
void Game::Impl::cloud_flash(MoverObj& m) {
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

void Game::Impl::mover_tick(size_t i) {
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
void Game::Impl::slime_target(SlimeObj& s) {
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
void Game::Impl::slime_tick(size_t i) {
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
void Game::Impl::ball_visual(BallObj& b, const std::string& ani, const std::string& images) {
    replace_visual(b.wwd_index, b.visual, tile_center(b.at.x), tile_center(b.at.y), images, ani, "", 1);
}
// RollingBallController.checkTile: Wand/nogo explodiert, Loch, Tod, Wasser versenken; Schalter drücken.
bool Game::Impl::ball_check_tile(size_t i, TilePos p) {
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
void Game::Impl::ball_aim(BallObj& b) const {
    Facing f = Facing::South;
    if (TileRules::arrow_direction(tile_at(b.at), f)) facing_delta(f, b.dx, b.dy);
    b.next = TilePos{b.at.x + b.dx, b.at.y + b.dy};
}
void Game::Impl::ball_move(size_t i) {
    BallObj& b = balls[i];
    if (b.dead) return;
    if (ball_check_tile(i, b.next)) return;
    b.at = b.next;
    b.start = now;
    ball_aim(b);
    sound(area_dir() + "/SOUNDZ/ROLLINGBALL", tile_center(b.at.x), tile_center(b.at.y));
    schedule(uint32_t(b.rate), Task{TaskKind::BallMove, int32_t(i), 0, {}, 0});
}
void Game::Impl::ball_position(const BallObj& b, double& x, double& y) const {
    const double f = std::min(1.0, double(now - b.start) / b.rate);
    x = tile_center(b.at.x) + b.dx * kTileSize * f;
    y = tile_center(b.at.y) + b.dy * kTileSize * f;
}
// End of the ball's lifetime: it blows up where it is, also between two tiles (Gruntz.exe FUN_004b0130).
void Game::Impl::ball_explode(size_t i) {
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
void Game::Impl::ball_tick(size_t i) {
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
void Game::Impl::dropper_tick(size_t i) {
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
Game::Impl::PoopObj* Game::Impl::poop(int32_t id) {
    for (PoopObj& p : poops)
        if (p.id == id) return &p;
    return nullptr;
}
void Game::Impl::poop_splat(int32_t id) {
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
void Game::Impl::remove_visual(int32_t& visual) {
    if (!visual) return;
    ObjectChange r;
    r.kind = ObjectChange::Kind::Removed;
    r.item_id = visual;
    object_changes.push_back(r);
    visual = 0;
}

}  // namespace gruntz
