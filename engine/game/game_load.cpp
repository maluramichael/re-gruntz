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

namespace gruntz {

namespace {
// Verknüpfung von Schaltern mit WWD-Rechtecken: jeder Wert ungleich 0 in move/hit/attack_rect ist
// x * 256 + y einer Kachel (Dizgruntled buildLogic.ts getLinks).
std::vector<TilePos> read_links(const WwdObject& o) {
    std::vector<TilePos> r;
    for (const WwdRect* rc : {&o.move_rect, &o.hit_rect, &o.attack_rect})
        for (const int32_t v : {rc->left, rc->top, rc->right, rc->bottom})
            if (v) r.push_back(TilePos{v / 256, v % 256});
    return r;
}
}  // namespace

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
    int32_t next_grunt = 1;
    for (size_t i = 0; i < plane.objects.size(); ++i) {
        const WwdObject& o = plane.objects[i];
        const TilePos p = gruntz::tile_at(o.x, o.y);
        if (!valid(p)) continue;
        const std::string& logic = o.logic;
        if (logic == "GruntStartingPoint") {
            // buildLogic.ts GruntStartingPoint: points = KI, powerup = Werkzeug, damage = Spielzeug,
            // smarts = Team, direction = Alarmweite.
            Grunt g;
            g.id = next_grunt++;
            g.wwd_index = int(i);
            g.team = o.smarts;
            g.ai = ai_name(o.points);
            const std::string forced = ai_tool(g.ai);
            g.tool = !forced.empty() ? forced : tool_from_index(o.powerup);
            g.toy = toy_from_index(o.damage);
            // Farbe wie Dizgruntled: Gegner ohne KI nach Team, sonst COLORS[points] (Spieler: ORANGE, vermutet).
            g.color = g.ai.empty() && g.team > 0 ? team_color_name(g.team) : color_name(o.points);
            g.alert_distance = o.direction;
            g.rate = tool_info(g.tool).rate;
            g.tile = p;
            g.guard = g.ai == "ObjectGuard" ? TilePos{o.min_x, o.max_x} : p;
            if (occ[size_t(index(p))]) continue;  // doppelter Startpunkt
            occ[size_t(index(p))] = g.id;
            if (g.team == 0) {
                set_action(g, GruntAction::Entrance);
                g.entrance_kind = "ONE";
            }
            grunts.push_back(g);
        } else if (logic == "InGameIcon") {
            ItemObj it;
            it.id = next_item_id++;
            it.wwd_index = int(i);
            it.tile = p;
            const std::string drawn = pickup_item_from_image(o.image_set);
            it.item = quest_warpstone(drawn, quest_level);
            if (it.item != drawn && item_images.count(it.item)) {  // anderes Teil als gezeichnet (Level 23)
                ObjectChange c;
                c.kind = ObjectChange::Kind::Recolor;
                c.wwd_index = int(i);
                c.image_set = item_images[it.item];
                object_changes.push_back(c);
            }
            if (it.item == "SCROLL" || it.item == "WAND") it.spell = o.face_dir;
            if (item_type(it.item) == ItemType::Powerup) it.effect_ms = uint32_t(std::max(0, o.face_dir));
            // Megaphon: Gegenstand (points) und Reihenfolge (score) stehen am Megaphon selbst. Andere Chips tragen
            // in einigen Leveln Reste davon (Level 4, 21, 26: Health, Coin mit points), die zählen nicht.
            if (it.item == "MEGAPHONEZ" && !pickup_item(o.points).empty())
                megaphone_items.emplace(o.score, pickup_item(o.points));
            items.push_back(it);
        } else if (logic == "CoveredPowerup") {
            ItemObj it;
            it.id = next_item_id++;
            it.wwd_index = int(i);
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
        } else if (logic == "ToobSpikez") {
            toob_spikes.insert(index(p));
        } else if (logic == "GruntPuddle") {
            // Farbe nach score (palette_color_name). Gezeichnet aus dem WWD (anim/object_anim).
            PuddleObj d;
            d.id = next_item_id++;
            d.wwd_index = int(i);
            d.tile = p;
            d.color = palette_color_name(o.score);
            puddles.push_back(d);
        } else if (logic == "StaticHazard") {
            // buildLogic.ts StaticHazard: Verzögerung points, Ruhezeit damage; ruht anfangs, wenn points > 0.
            HazardObj hz;
            hz.wwd_index = int(i);
            hz.tile = p;
            hz.delay = o.points;
            hz.period = o.damage;
            hazards.push_back(hz);
        } else if (logic == "SpotLight") {
            // buildLogic.ts SpotLight: Radius smarts (Kacheln), Umlauf damage * 2 ms, direction 1 = im
            // Uhrzeigersinn.
            SpotObj sp;
            sp.wwd_index = int(i);
            sp.tile = p;
            sp.radius = o.smarts;
            sp.rate = o.damage > 0 ? o.damage : 1000;
            sp.clockwise = o.direction == 1;
            spots.push_back(sp);
        } else if (logic == "RollingBall" || logic == "ObjectDropper") {
            // Richtung aus dem Bildverweis (letztes "_NORTH" usw.), speed = ms je Kachel (Kugel sonst 1000,
            // Flieger sonst 600). buildLogic.ts RollingBall, ObjectDropper.
            const size_t us = o.image_set.rfind('_');
            const std::string dir = us == std::string::npos ? std::string() : o.image_set.substr(us + 1);
            int dx = 0, dy = 0;
            if (dir == "NORTH")
                dy = -1;
            else if (dir == "SOUTH")
                dy = 1;
            else if (dir == "WEST")
                dx = -1;
            else
                dx = 1;
            if (logic == "RollingBall") {
                BallObj b;
                b.wwd_index = int(i);
                b.at = p;
                b.dx = dx;
                b.dy = dy;
                b.dir = dir.empty() ? "EAST" : dir;
                b.rate = o.speed > 0 ? o.speed : 1000;
                if (easy && o.smarts != 1) b.rate += 1000;
                b.life = uint32_t((std::max)(0, o.points));
                balls.push_back(b);
            } else {
                DropperObj d;
                d.wwd_index = int(i);
                d.dir = dir.empty() ? "EAST" : dir;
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
                // Startet dort, wo das Objekt im Level steht (init: progress).
                const double along = dy ? (dy > 0 ? py + env : h * kTileSize + env - py)
                                        : (dx > 0 ? px + env : w * kTileSize + env - px);
                dd.start = 0 - uint32_t(along / ((count + 6) * double(kTileSize)) * dd.duration);
            }
        } else if (logic == "KitchenSlime") {
            // buildLogic.ts KitchenSlime: Rechteck von der Startkachel bis (speedX, speedY), speed ms je Kachel,
            // direction 0 = im Uhrzeigersinn.
            SlimeObj sl;
            sl.wwd_index = int(i);
            sl.at = p;
            sl.lo = TilePos{std::min(p.x, o.speed_x), std::min(p.y, o.speed_y)};
            sl.hi = TilePos{std::max(p.x, o.speed_x), std::max(p.y, o.speed_y)};
            sl.rate = o.speed > 0 ? o.speed : kSlimeRate;
            sl.clockwise = o.direction == 0;
            slimes.push_back(sl);
        } else if (logic == "VoiceTrigger") {
            // buildLogic.ts VoiceTrigger: Rechteck move_rect (Ausdehnung je Seite), Gruppe smarts - 811, Variante
            // health.
            static const char* const kGroups[] = {"CONFUSED", "SCARED", "TIMING"};
            const int group = o.smarts - 811;
            if (group >= 0 && group < 3) {
                VoiceTriggerObj v;
                v.tile = p;
                v.left = o.move_rect.left;
                v.top = o.move_rect.top;
                v.right = o.move_rect.right;
                v.bottom = o.move_rect.bottom;
                v.voice = std::string("VOICES/AREATRIGGER/") + kGroups[group] + char('A' + o.health);
                voice_triggers.push_back(v);
            }
        } else if (logic == "RainCloud" || logic == "UFO") {
            // buildLogic.ts: Weg = Startkachel und die Punkte aus den drei Rechtecken (left/top, right/bottom),
            // speed = ms je Kachel (sonst 1000), damage = Wartezeit am Punkt; UFO: faceDir = Drehzeit (sonst
            // 3000), direction 1 = im Uhrzeigersinn.
            MoverObj mv;
            mv.ufo = logic == "UFO";
            mv.wwd_index = int(i);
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
        } else if (logic == "Teleporter") {
            // buildLogic.ts Teleporter: Ziel speedX/speedY, smarts 1 = blau, sonst grün; offen.
            WormholeObj wh;
            wh.id = next_wormhole++;
            wh.wwd_index = int(i);
            wh.tile = p;
            wh.target = TilePos{o.speed_x, o.speed_y};
            wh.type = o.smarts == 1 ? "Blue" : "Green";
            wormholes.push_back(wh);
        } else if (logic == "SecretLevelTrigger") {
            secret_levels.push_back(
                SecretLevelObj{p, tool_from_index(o.powerup), o.damage ? pickup_item(o.damage) : ""});
        } else if (logic == "SecretTeleporterTrigger" && !easy) {
            // buildLogic.ts: Eingang (score, points), Ausgang (powerup, damage), Ziel (speedX, speedY), Dauer
            // speed.
            WormholeTriggerObj t;
            t.tile = p;
            t.enter = TilePos{o.score, o.points};
            t.exit = TilePos{o.powerup, o.damage};
            t.target = TilePos{o.speed_x, o.speed_y};
            t.duration = uint32_t(o.speed);
            wormhole_triggers.push_back(t);
        } else if (logic == "GruntCreationPoint") {
            creation_points.push_back(CreationPointObj{p, battle ? o.smarts : o.points,
                                                       int(i)});  // buildLogic.ts: team = points; Battlez: smarts
        } else if (logic == "WayPoint") {
            waypoints.push_back(BattlePointObj{p, o.smarts});
        } else if (logic == "GuardPoint") {
            guardpoints.push_back(BattlePointObj{p, o.smarts});
        } else if (logic == "FortressFlag") {
            flags.push_back(FlagObj{int(i), p, o.smarts, o.smarts});
        } else if (logic == "InGameText") {
            ItemObj it;
            it.id = next_item_id++;
            it.wwd_index = int(i);
            it.tile = p;
            it.item = "HELPBOX";
            it.help = true;
            it.help_text = o.smarts;
            items.push_back(it);
        } else if (logic == "TileTrigger" || logic == "TileSecretTrigger") {
            // buildLogic.ts: points = Verzögerung, damage = Dauer, health = Rückstellzeit (TileTrigger),
            // smarts = feste Kachel (TileSecretTrigger).
            TriggerObj t;
            t.tile = p;
            t.delay = o.points;
            t.duration = o.damage;
            if (logic == "TileTrigger")
                t.release = o.health > 0 ? o.health : o.damage;
            else
                t.set_tile = o.smarts;
            t.links = read_links(o);
            for (const TilePos& l : t.links) links[index(l)].push_back(LinkRef{false, triggers.size()});
            if (logic == "TileSecretTrigger")
                for (const TilePos& l : t.links) secret_switch_tiles.insert(index(l));
            triggers.push_back(t);
        } else if (logic == "TileTriggerSwitch") {
            SwitchObj s;
            s.tile = p;
            s.item = o.smarts;
            s.links = read_links(o);
            switches.push_back(s);
        } else if (logic == "CheckpointTrigger") {
            CheckpointObj c;
            c.wwd_index = int(i);
            c.tile = p;
            c.links = read_links(o);
            for (const TilePos& l : c.links) links[index(l)].push_back(LinkRef{true, checkpoints.size()});
            checkpoints.push_back(c);
        } else if (logic == "GiantRock") {
            // buildLogic.ts GiantRock: 9 Kacheln nach dem Bruch aus move/hit/attack_rect (je left, top, right),
            // powerup = Gegenstand darunter.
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
        } else if (logic == "Brickz") {
            BrickzObj b;
            b.tile = p;
            b.value = "";
            brickz.push_back(b);
        } else if (logic == "ExitTrigger") {
            forts.push_back(FortObj{p, o.smarts, o.smarts, true, int(i)});
        }
    }
    // Ziegelstapel aus der Kachel ablesen (BrickzController.restore).
    for (BrickzObj& b : brickz) {
        const std::string& type = rules->type_name(tile_at(b.tile));
        if (starts_with(type, "BRICKZ_")) b.value = type.substr(7);
    }
    // Easy Mode: keine Geheimbuchstaben (FUN_00495A30).
    if (easy)
        for (ItemObj& it : items)
            if (it.item.size() == 7 && starts_with(it.item, "SECRET")) remove_item(it);
    // Secretz des Levels. Ein geheimer Schalter kann verdeckt liegen: dann trägt seine Kachel das Merkmal noch
    // nicht, aber ein TileSecretTrigger nennt ihn.
    has_secret_teleporter = !wormhole_triggers.empty();
    // Schalter, die unten beginnen, gelten als gedrückt (SwitchController.init).
    for (SwitchObj& s : switches) {
        const uint64_t tr = traits_at(s.tile);
        if ((tr & kTraitSecretSwitch) || secret_switch_tiles.count(index(s.tile))) has_secret_switch = true;
        if (tr & kTraitLowSwitch) {
            if (tr & kTraitOrangeSwitch) s.disabled = true;
            s.pressed = true;
        }
    }
    for (int32_t y = 0; y < h; ++y)
        for (int32_t x = 0; x < w; ++x)
            if (has(TilePos{x, y}, kTraitRedPyramid)) red_pyramids.push_back(TilePos{x, y});
    // Selbstlaufende Brücken und Fallen rechnen im Original aus der Levelzeit seit dem Laden (Gruntz.exe
    // FUN_00512aa0, FUN_004fc1e0); alles andere bewegt sich erst ab dem Levelstart. Battlez ist nicht geprüft.
    const uint32_t lead = battle ? 0 : lead_ms;
    // Selbstlaufende Auslöser (TriggerController.init).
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
    // Fallen und Scheinwerfer starten (StaticHazardController.init, SpotLightController.init).
    for (size_t i = 0; i < hazards.size() && !easy; ++i) hazard_start(i, lead);
    for (size_t i = 0; i < spots.size(); ++i) {
        int32_t x = 0, y = 0;
        spot_position(spots[i], 0, x, y);
        // Über allem wie im Original (z 850000, Gruntz y + 100000).
        replace_visual(spots[i].wwd_index, spots[i].visual, x, y, "AREA5/IMAGEZ/SPOTLIGHT", "", "brighten", 2);
        spot_check(i);
    }
    for (size_t i = 0; i < slimes.size(); ++i) {
        slime_target(slimes[i]);
        slime_tick(i);
    }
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
    for (size_t i = 0; i < droppers.size(); ++i) {
        DropperObj& d = droppers[i];
        replace_visual(d.wwd_index, d.visual, int32_t(d.x0), int32_t(d.y0),
                       area_dir() + "/IMAGEZ/OBJECTDROPPER/" + d.dir, area_dir() + "/ANIZ/OBJECTDROPPER.ANI", "@50", 2);
        dropper_tick(i);
    }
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
    // Eigene Grunts kommen durch ein Wurmloch (GruntController.init: Enter, TELEPORT_TIME).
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
    tile_changes.clear();
    // Easy Mode: bröckelnde Brücken (261, 262) werden fest (FUN_00481010). Nach dem Leeren, das Bild braucht sie.
    for (size_t i = 0; easy && i < tiles.size(); ++i)
        if (tiles[i] == 261 || tiles[i] == 262) set_tile(TilePos{int(i) % w, int(i) / w}, tiles[i] == 261 ? 257 : 259);
}

}  // namespace gruntz
