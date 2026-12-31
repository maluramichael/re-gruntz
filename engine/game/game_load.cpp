// Loading a level: the asset index and the objects of the WWD (Game::Impl).
#include <algorithm>
#include <cstddef>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "game/game_impl.h"
#include "game/object_links.h"

namespace gruntz {

void Game::Impl::build_asset_index(const GameData& data) {
    auto waves = std::make_shared<std::set<std::string>>();
    for (const std::vector<RezEntry>* files : data.file_lists()) {
        for (const RezEntry& e : *files) {
            const std::string& p = e.path;
            if (p.size() > 4 && p.compare(p.size() - 4, 4, ".WAV") == 0) waves->insert(p);
        }
    }
    wav_paths = std::move(waves);
    // Bildersätze der Gegenstände: GAME/IMAGEZ/INGAMEICONZ/<ART>/<NAME>/FRAMEnnn.PID oder .../<NAME>.PID.
    const std::string prefix = "GAME/IMAGEZ/INGAMEICONZ/";
    for (const RezEntry& e : data.rez().entries()) {
        if (e.path.compare(0, prefix.size(), prefix) != 0) continue;
        std::string set = e.path.substr(0, e.path.size() - 4);
        const size_t slash = set.rfind('/');
        if (set.compare(slash + 1, 5, "FRAME") == 0) set = set.substr(0, slash);
        std::string ref = set.substr(std::string("GAME/IMAGEZ/").size());
        std::replace(ref.begin(), ref.end(), '/', '_');
        const std::string item = pickup_item_from_image(ref);
        if (!item.empty() && !item_images.count(item)) item_images[item] = set;
    }
}

// ATTRIBUTEZ [WarpStone] Level1 bis Level32: in Questz bestimmt die Levelnummer das Teil, auch bei sichtbaren
// Steinen (vier Level je Gebiet, Teil 1 bis 4). Ohne Nummer (Training, Geheimlevel, eigene) gilt das Level.
std::string Game::Impl::quest_warpstone(const std::string& item, int quest_level) {
    if (quest_level < 1 || quest_level > 32 || !starts_with(item, "WARPSTONE")) return item;
    return "WARPSTONEZ" + std::to_string((quest_level - 1) % 4 + 1);
}

void Game::Impl::read_grunt_start(const WwdObject& o, int wwd_index, TilePos p, int32_t& next_grunt) {
    // buildLogic.ts GruntStartingPoint: points = AI, powerup = tool, damage = toy, smarts = team, direction = alert
    // distance.
    Grunt g;
    g.id = next_grunt++;
    g.wwd_index = wwd_index;
    g.team = o.smarts;
    g.ai = ai_name(o.points);
    const std::string forced = ai_tool(g.ai);
    g.tool = !forced.empty() ? forced : tool_from_index(o.powerup);
    g.toy = toy_from_index(o.damage);
    // Colour as in Dizgruntled: enemies without AI by team, else COLORS[points] (player: ORANGE, assumed).
    g.color = g.ai.empty() && g.team > 0 ? team_color_name(g.team) : color_name(o.points);
    g.alert_distance = o.direction;
    g.rate = tool_info(g.tool).rate;
    g.tile = p;
    g.guard = g.ai == "ObjectGuard" ? TilePos{o.min_x, o.max_x} : p;
    if (occ[size_t(index(p))]) return;  // second starting point on the same tile
    occ[size_t(index(p))] = g.id;
    if (g.team == 0) {
        set_action(g, GruntAction::Entrance);
        g.entrance_kind = "ONE";
    }
    grunts.push_back(g);
}

void Game::Impl::read_icon(const WwdObject& o, int wwd_index, TilePos p, int quest_level) {
    ItemObj it;
    it.id = next_item_id++;
    it.wwd_index = wwd_index;
    it.tile = p;
    const std::string drawn = pickup_item_from_image(o.image_set);
    it.item = quest_warpstone(drawn, quest_level);
    if (it.item != drawn && item_images.count(it.item)) {  // another piece than the one drawn (level 23)
        ObjectChange c;
        c.kind = ObjectChange::Kind::Recolor;
        c.wwd_index = wwd_index;
        c.image_set = item_images[it.item];
        object_changes.push_back(c);
    }
    if (it.item == "SCROLL" || it.item == "WAND") it.spell = o.face_dir;
    if (item_type(it.item) == ItemType::Powerup) it.effect_ms = uint32_t(std::max(0, o.face_dir));
    // Megaphone: item (points) and order (score) are on the megaphone itself. Other chips carry leftovers of them in
    // some levels (levels 4, 21, 26: Health, Coin with points), those do not count.
    if (it.item == "MEGAPHONEZ" && !pickup_item(o.points).empty())
        megaphone_items.emplace(o.score, pickup_item(o.points));
    items.push_back(it);
}

void Game::Impl::read_covered_powerup(const WwdObject& o, int wwd_index, TilePos p, int quest_level) {
    ItemObj it;
    it.id = next_item_id++;
    it.wwd_index = wwd_index;
    it.tile = p;
    it.item = quest_warpstone(pickup_item(o.powerup), quest_level);
    it.hidden = true;
    it.reveal_tile = o.smarts;
    if (it.item == "SCROLL" || it.item == "WAND") it.spell = o.face_dir;
    if (item_type(it.item) == ItemType::Powerup) it.effect_ms = uint32_t(std::max(0, o.face_dir));
    if (it.item == "TOYBOX") {
        it.toy = toy_from_index(o.points);  // buildLogic.ts: toy = points, team = score
        it.team = o.score;
    } else {
        add_megaphone_item(o);
    }
    items.push_back(it);
}

namespace {
// Direction of a ball or dropper from its image reference (last "_NORTH" and so on). Any other name runs east.
struct ImageHeading {
    std::string dir;  // empty: the reference has no "_"
    int dx = 0, dy = 0;
};

ImageHeading image_heading(const std::string& image_set) {
    ImageHeading heading;
    const size_t us = image_set.rfind('_');
    heading.dir = us == std::string::npos ? std::string() : image_set.substr(us + 1);
    if (heading.dir == "NORTH")
        heading.dy = -1;
    else if (heading.dir == "SOUTH")
        heading.dy = 1;
    else if (heading.dir == "WEST")
        heading.dx = -1;
    else
        heading.dx = 1;
    return heading;
}
}  // namespace

// buildLogic.ts RollingBall: speed = ms per tile (else 1000), points = lifetime.
void Game::Impl::read_ball(const WwdObject& o, int wwd_index, TilePos p) {
    const ImageHeading heading = image_heading(o.image_set);
    BallObj b;
    b.wwd_index = wwd_index;
    b.at = p;
    b.dx = heading.dx;
    b.dy = heading.dy;
    b.dir = heading.dir.empty() ? "EAST" : heading.dir;
    b.rate = o.speed > 0 ? o.speed : 1000;
    if (easy && o.smarts != 1) b.rate += 1000;
    b.life = uint32_t((std::max)(0, o.points));
    balls.push_back(b);
}

// buildLogic.ts ObjectDropper: speed = ms per tile (else 600).
void Game::Impl::read_dropper(const WwdObject& o, int wwd_index, TilePos p) {
    const ImageHeading heading = image_heading(o.image_set);
    const int dx = heading.dx, dy = heading.dy;
    DropperObj d;
    d.wwd_index = wwd_index;
    d.dir = heading.dir.empty() ? "EAST" : heading.dir;
    droppers.push_back(d);
    DropperObj& dd = droppers.back();
    const int rate = o.speed > 0 ? o.speed : 600;
    const int env = 3 * kTileSize;  // ENVELOPE
    const double px = tile_center(p.x), py = tile_center(p.y);
    dd.x0 = dx > 0 ? -env : dx < 0 ? w * kTileSize + env : px;
    dd.x1 = dx > 0 ? w * kTileSize + env : dx < 0 ? -env : px;
    dd.y0 = dy > 0 ? -env : dy < 0 ? h * kTileSize + env : py;
    dd.y1 = dy > 0 ? h * kTileSize + env : dy < 0 ? -env : py;
    const int count = dy ? h : w;
    dd.duration = uint32_t(rate * (count + 6));
    // Starts where the object stands in the level (init: progress).
    const double along =
        dy ? (dy > 0 ? py + env : h * kTileSize + env - py) : (dx > 0 ? px + env : w * kTileSize + env - px);
    dd.start = 0 - uint32_t(along / ((count + 6) * double(kTileSize)) * dd.duration);
}

// buildLogic.ts VoiceTrigger: rectangle move_rect (extent per side), group smarts - 811, variant health.
void Game::Impl::read_voice_trigger(const WwdObject& o, TilePos p) {
    static const char* const kGroups[] = {"CONFUSED", "SCARED", "TIMING"};
    const int group = o.smarts - 811;
    if (group < 0 || group >= 3) return;
    VoiceTriggerObj v;
    v.tile = p;
    v.left = o.move_rect.left;
    v.top = o.move_rect.top;
    v.right = o.move_rect.right;
    v.bottom = o.move_rect.bottom;
    v.voice = std::string("VOICES/AREATRIGGER/") + kGroups[group] + char('A' + o.health);
    voice_triggers.push_back(v);
}

// buildLogic.ts: path = starting tile and the points of the three rectangles (left/top, right/bottom), speed = ms per
// tile (else 1000), damage = wait at a point; UFO: faceDir = turning time (else 3000), direction 1 = clockwise.
void Game::Impl::read_mover(const WwdObject& o, int wwd_index, TilePos p) {
    MoverObj mv;
    mv.ufo = o.logic == "UFO";
    mv.wwd_index = wwd_index;
    mv.points.push_back(p);
    for (const WwdRect* rc : {&o.move_rect, &o.hit_rect, &o.attack_rect}) {
        if (rc->left) mv.points.push_back(TilePos{rc->left, rc->top});
        if (rc->right) mv.points.push_back(TilePos{rc->right, rc->bottom});
    }
    mv.rate = o.speed ? o.speed : 1000;
    mv.delay = o.damage;
    mv.rotate_rate = o.face_dir ? o.face_dir : 3000;
    mv.clockwise = o.direction == 1;
    movers.push_back(mv);
}

// buildLogic.ts: points = delay, damage = duration, health = reset time (TileTrigger), smarts = fixed tile
// (TileSecretTrigger).
void Game::Impl::read_tile_trigger(const WwdObject& o, TilePos p) {
    const bool secret = o.logic == "TileSecretTrigger";
    TriggerObj t;
    t.tile = p;
    t.delay = o.points;
    t.duration = o.damage;
    if (!secret)
        t.release = o.health > 0 ? o.health : o.damage;
    else
        t.set_tile = o.smarts;
    t.links = read_links(o);
    for (const TilePos& l : t.links) links[index(l)].push_back(LinkRef{false, triggers.size()});
    if (secret)
        for (const TilePos& l : t.links) secret_switch_tiles.insert(index(l));
    triggers.push_back(t);
}

// buildLogic.ts GiantRock: 9 tiles after breaking from move/hit/attack_rect (left, top, right each), powerup = item
// beneath.
void Game::Impl::read_giant_rock(const WwdObject& o, TilePos p, int quest_level) {
    GiantRockObj r;
    r.center = p;
    const WwdRect* rc[3] = {&o.move_rect, &o.hit_rect, &o.attack_rect};
    for (int k = 0; k < 3; ++k) {
        r.tiles[k * 3 + 0] = rc[k]->left;
        r.tiles[k * 3 + 1] = rc[k]->top;
        r.tiles[k * 3 + 2] = rc[k]->right;
    }
    r.item = quest_warpstone(pickup_item(o.powerup), quest_level);
    add_megaphone_item(o);
    rocks.push_back(r);
}

void Game::Impl::read_puddle(const WwdObject& o, int wwd_index, TilePos p) {
    // Colour by score (palette_color_name). Drawn from the WWD (anim/object_anim).
    PuddleObj d;
    d.id = next_item_id++;
    d.wwd_index = wwd_index;
    d.tile = p;
    d.color = palette_color_name(o.score);
    puddles.push_back(d);
}

// buildLogic.ts StaticHazard: delay points, rest damage; rests at first when points > 0.
void Game::Impl::read_static_hazard(const WwdObject& o, int wwd_index, TilePos p) {
    HazardObj hz;
    hz.wwd_index = wwd_index;
    hz.tile = p;
    hz.delay = o.points;
    hz.period = o.damage;
    hazards.push_back(hz);
}

// buildLogic.ts SpotLight: radius smarts (tiles), round trip damage * 2 ms, direction 1 = clockwise.
void Game::Impl::read_spot(const WwdObject& o, int wwd_index, TilePos p) {
    SpotObj sp;
    sp.wwd_index = wwd_index;
    sp.tile = p;
    sp.radius = o.smarts;
    sp.rate = o.damage > 0 ? o.damage : 1000;
    sp.clockwise = o.direction == 1;
    spots.push_back(sp);
}

// buildLogic.ts KitchenSlime: rectangle from the starting tile to (speedX, speedY), speed ms per tile, direction 0 =
// clockwise.
void Game::Impl::read_slime(const WwdObject& o, int wwd_index, TilePos p) {
    SlimeObj sl;
    sl.wwd_index = wwd_index;
    sl.at = p;
    sl.lo = TilePos{std::min(p.x, o.speed_x), std::min(p.y, o.speed_y)};
    sl.hi = TilePos{std::max(p.x, o.speed_x), std::max(p.y, o.speed_y)};
    sl.rate = o.speed > 0 ? o.speed : kSlimeRate;
    sl.clockwise = o.direction == 0;
    slimes.push_back(sl);
}

// buildLogic.ts Teleporter: target speedX/speedY, smarts 1 = blue, else green; open.
void Game::Impl::read_teleporter(const WwdObject& o, int wwd_index, TilePos p) {
    WormholeObj wh;
    wh.id = next_wormhole++;
    wh.wwd_index = wwd_index;
    wh.tile = p;
    wh.target = TilePos{o.speed_x, o.speed_y};
    wh.type = o.smarts == 1 ? "Blue" : "Green";
    wormholes.push_back(wh);
}

// buildLogic.ts: entrance (score, points), exit (powerup, damage), target (speedX, speedY), duration speed.
void Game::Impl::read_secret_teleporter(const WwdObject& o, TilePos p) {
    WormholeTriggerObj t;
    t.tile = p;
    t.enter = TilePos{o.score, o.points};
    t.exit = TilePos{o.powerup, o.damage};
    t.target = TilePos{o.speed_x, o.speed_y};
    t.duration = uint32_t(o.speed);
    wormhole_triggers.push_back(t);
}

void Game::Impl::read_help_box(const WwdObject& o, int wwd_index, TilePos p) {
    ItemObj it;
    it.id = next_item_id++;
    it.wwd_index = wwd_index;
    it.tile = p;
    it.item = "HELPBOX";
    it.help = true;
    it.help_text = o.smarts;
    items.push_back(it);
}

void Game::Impl::read_switch(const WwdObject& o, TilePos p) {
    SwitchObj s;
    s.tile = p;
    s.item = o.smarts;
    s.links = read_links(o);
    switches.push_back(s);
}

void Game::Impl::read_checkpoint(const WwdObject& o, int wwd_index, TilePos p) {
    CheckpointObj c;
    c.wwd_index = wwd_index;
    c.tile = p;
    c.links = read_links(o);
    for (const TilePos& l : c.links) links[index(l)].push_back(LinkRef{true, checkpoints.size()});
    checkpoints.push_back(c);
}

// Gruntz and items.
void Game::Impl::read_object(const WwdObject& o, int i, TilePos p, LevelReading& reading) {
    const std::string& logic = o.logic;
    if (logic == "GruntStartingPoint")
        read_grunt_start(o, i, p, reading.next_grunt);
    else if (logic == "InGameIcon")
        read_icon(o, i, p, reading.quest_level);
    else if (logic == "CoveredPowerup")
        read_covered_powerup(o, i, p, reading.quest_level);
    else if (logic == "InGameText")
        read_help_box(o, i, p);
    else if (logic == "GiantRock")
        read_giant_rock(o, p, reading.quest_level);
    else
        read_trap_object(o, i, p);
}

// Traps and objects that move by themselves.
void Game::Impl::read_trap_object(const WwdObject& o, int i, TilePos p) {
    const std::string& logic = o.logic;
    if (logic == "ToobSpikez")
        toob_spikes.insert(index(p));
    else if (logic == "GruntPuddle")
        read_puddle(o, i, p);
    else if (logic == "StaticHazard")
        read_static_hazard(o, i, p);
    else if (logic == "SpotLight")
        read_spot(o, i, p);
    else if (logic == "RollingBall")
        read_ball(o, i, p);
    else if (logic == "ObjectDropper")
        read_dropper(o, i, p);
    else if (logic == "KitchenSlime")
        read_slime(o, i, p);
    else if (logic == "VoiceTrigger")
        read_voice_trigger(o, p);
    else if (logic == "RainCloud" || logic == "UFO")
        read_mover(o, i, p);
    else
        read_logic_object(o, i, p);
}

// Wormholes, triggers, switches, Battlez points and the exit.
void Game::Impl::read_logic_object(const WwdObject& o, int i, TilePos p) {
    const std::string& logic = o.logic;
    if (logic == "Teleporter") {
        read_teleporter(o, i, p);
    } else if (logic == "SecretLevelTrigger") {
        secret_levels.push_back(SecretLevelObj{p, tool_from_index(o.powerup), o.damage ? pickup_item(o.damage) : ""});
    } else if (logic == "SecretTeleporterTrigger" && !easy) {
        read_secret_teleporter(o, p);
    } else if (logic == "GruntCreationPoint") {
        // buildLogic.ts: team = points; Battlez: smarts
        creation_points.push_back(CreationPointObj{p, battle ? o.smarts : o.points, i});
    } else if (logic == "WayPoint") {
        waypoints.push_back(BattlePointObj{p, o.smarts});
    } else if (logic == "GuardPoint") {
        guardpoints.push_back(BattlePointObj{p, o.smarts});
    } else if (logic == "FortressFlag") {
        flags.push_back(FlagObj{i, p, o.smarts, o.smarts});
    } else if (logic == "TileTrigger" || logic == "TileSecretTrigger") {
        read_tile_trigger(o, p);
    } else if (logic == "TileTriggerSwitch") {
        read_switch(o, p);
    } else if (logic == "CheckpointTrigger") {
        read_checkpoint(o, i, p);
    } else if (logic == "Brickz") {
        BrickzObj b;
        b.tile = p;
        b.value = "";
        brickz.push_back(b);
    } else if (logic == "ExitTrigger") {
        const bool active = true;
        forts.push_back(FortObj{p, o.smarts, o.smarts, active, i});
    }
}

// Switches that begin low count as pressed (SwitchController.init).
void Game::Impl::init_switches() {
    for (SwitchObj& s : switches) {
        const uint64_t tr = traits_at(s.tile);
        if ((tr & kTraitSecretSwitch) || secret_switch_tiles.count(index(s.tile))) has_secret_switch = true;
        if (tr & kTraitLowSwitch) {
            if (tr & kTraitOrangeSwitch) s.disabled = true;
            s.pressed = true;
        }
    }
}

// Self-running triggers (TriggerController.init).
void Game::Impl::start_triggers(uint32_t lead) {
    for (size_t i = 0; i < triggers.size(); ++i) {
        TriggerObj& t = triggers[i];
        if (!has(t.tile, kTraitAuto)) continue;
        if (uint32_t(t.delay) > lead) {
            schedule(uint32_t(t.delay) - lead, Task{TaskKind::TriggerLoop, int32_t(i), ++t.gen_loop, {}, 0});
            continue;
        }
        uint32_t elapsed = lead - uint32_t(t.delay);
        if (t.duration && t.release) elapsed %= uint32_t(t.duration + t.release);
        trigger_loop(i, elapsed);
    }
}

void Game::Impl::start_spots() {
    for (size_t i = 0; i < spots.size(); ++i) {
        int32_t x = 0, y = 0;
        spot_position(spots[i], 0, x, y);
        // Above everything as in the original (z 850000, Gruntz y + 100000).
        replace_visual(spots[i].wwd_index, spots[i].visual, x, y, "AREA5/IMAGEZ/SPOTLIGHT", "", "brighten", 2);
        spot_check(i);
    }
}

void Game::Impl::start_balls(uint32_t lead) {
    for (size_t i = 0; i < balls.size(); ++i) {
        BallObj& b = balls[i];
        ball_visual(b, "", area_dir() + "/IMAGEZ/ROLLINGBALL/" + b.dir);
        Facing f = Facing::South;
        if (TileRules::arrow_direction(tile_at(b.at), f)) facing_delta(f, b.dx, b.dy);
        b.next = TilePos{b.at.x + b.dx, b.at.y + b.dy};
        if (ball_check_tile(i, b.at)) continue;
        // points: lifetime in ms since loading, not a start delay (RollingBall 0x004af810, FUN_004b0130).
        if (b.life > 0) schedule(b.life > lead ? b.life - lead : 0, Task{TaskKind::BallExplode, int32_t(i), 0, {}, 0});
        ball_tick(i);
        schedule(uint32_t(b.rate), Task{TaskKind::BallMove, int32_t(i), 0, {}, 0});
    }
}

void Game::Impl::start_movers(const WwdLevel& level) {
    const WwdPlane& plane = level.main_plane();
    for (size_t i = 0; i < movers.size(); ++i) {
        MoverObj& m = movers[i];
        const int32_t x = tile_center(m.points[0].x), y = tile_center(m.points[0].y);
        const std::string& images = plane.objects[size_t(m.wwd_index)].image_set;
        if (m.ufo) {
            replace_visual(m.wwd_index, m.visual, x, y, level.resolve_image_set(images), area_dir() + "/ANIZ/UFO.ANI",
                           "@50", 2);
            for (int32_t& l : m.light) {
                int none = -1;
                replace_visual(none, l, x, y, "AREA8/IMAGEZ/SPOTLIGHT", "", "brighten", 2);
            }
            schedule(uint32_t(m.rotate_rate), Task{TaskKind::UfoRotate, int32_t(i), 0, {}, 0});
        } else {
            replace_visual(m.wwd_index, m.visual, x, y, kCloudImages, kCloudAni, "darken", 1);
        }
        mover_tick(i);
    }
}

// The own Gruntz come through a wormhole (GruntController.init: Enter, TELEPORT_TIME).
void Game::Impl::start_grunts() {
    bool first = true;
    for (Grunt& g : grunts) {
        if (g.action == GruntAction::Entrance) {
            schedule_grunt(g, kTeleportTime, TaskKind::FinishEntrance);
            if (first) voice(g, voices_entry());
            first = false;
        } else {
            check_idle(g);
        }
    }
}

void Game::Impl::read_objects(const WwdPlane& plane, int quest_level) {
    LevelReading reading;
    reading.quest_level = quest_level;
    for (size_t i = 0; i < plane.objects.size(); ++i) {
        const WwdObject& o = plane.objects[i];
        const TilePos p = gruntz::tile_at(o.x, o.y);
        if (valid(p)) read_object(o, int(i), p, reading);
    }
    // Brick piles read from the tile (BrickzController.restore).
    for (BrickzObj& b : brickz) {
        const std::string& type = rules->type_name(tile_at(b.tile));
        if (starts_with(type, "BRICKZ_")) b.value = type.substr(7);
    }
    // Easy Mode: no secret letters (FUN_00495A30).
    if (easy)
        for (ItemObj& it : items)
            if (it.item.size() == 7 && starts_with(it.item, "SECRET")) remove_item(it);
    // Secretz of the level. A secret switch can lie covered: then its tile does not carry the trait yet, but a
    // TileSecretTrigger names it.
    has_secret_teleporter = !wormhole_triggers.empty();
    init_switches();
    for (int32_t y = 0; y < h; ++y)
        for (int32_t x = 0; x < w; ++x)
            if (has(TilePos{x, y}, kTraitRedPyramid)) red_pyramids.push_back(TilePos{x, y});
}

void Game::Impl::start_objects(const WwdLevel& level, uint32_t lead) {
    start_triggers(lead);
    // Traps and spotlights start (StaticHazardController.init, SpotLightController.init).
    for (size_t i = 0; i < hazards.size() && !easy; ++i) hazard_start(i, lead);
    start_spots();
    for (size_t i = 0; i < slimes.size(); ++i) {
        slime_target(slimes[i]);
        slime_tick(i);
    }
    start_balls(lead);
    for (size_t i = 0; i < droppers.size(); ++i) {
        DropperObj& d = droppers[i];
        replace_visual(d.wwd_index, d.visual, int32_t(d.x0), int32_t(d.y0),
                       area_dir() + "/IMAGEZ/OBJECTDROPPER/" + d.dir, area_dir() + "/ANIZ/OBJECTDROPPER.ANI", "@50", 2);
        dropper_tick(i);
    }
    start_movers(level);
    start_grunts();
}

void Game::Impl::load(const GameData& data, const WwdLevel& level, int quest_level, uint32_t lead_ms) {
    build_asset_index(data);
    battle = level.name.find("Battlez") != std::string::npos;
    easy = easy && !battle;
    rules = std::make_shared<const TileRules>(level_area_number(level));
    const WwdPlane& plane = level.main_plane();
    if (plane.tile_width != kTileSize || plane.tile_height != kTileSize)
        throw std::runtime_error("Spiellogik: Hauptebene hat keine 32er Kacheln");
    w = plane.tiles_x;
    h = plane.tiles_y;
    tiles = plane.tiles;
    occ.assign(tiles.size(), 0);
    read_objects(plane, quest_level);
    // Self-running bridges and traps count in the original from the level time since loading (Gruntz.exe
    // FUN_00512aa0, FUN_004fc1e0); everything else moves only from the level start. Battlez is not checked.
    const uint32_t lead = battle ? 0 : lead_ms;
    start_objects(level, lead);
    tile_changes.clear();
    // Easy Mode: crumbling bridges (261, 262) become solid (FUN_00481010). After the clearing, the picture needs them.
    for (size_t i = 0; easy && i < tiles.size(); ++i)
        if (tiles[i] == 261 || tiles[i] == 262) set_tile(TilePos{int(i) % w, int(i) / w}, tiles[i] == 261 ? 257 : 259);
}

}  // namespace gruntz
