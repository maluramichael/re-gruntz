// Triggers of the rules: wormholes, switches, bridges, checkpoints, level end.
#include "game/game_impl.h"

namespace gruntz {

namespace {

constexpr bool kEphemeral = true;  // Wurmloch: verschwindet nach der Dauer
constexpr bool kPressed = true;    // Schalter: gedrückt
constexpr bool kReleased = false;  // Schalter: losgelassen
constexpr bool kUntimed = false;   // Schalter: ohne Zeitschaltung
constexpr uint32_t kWormholeGreenDelay = kWormholeEphemeral + kWormholeOpen + kWormholeClose;
constexpr uint32_t kTeleportSquash = 4600;
constexpr uint32_t kTinkleDelay = 3200;  // TINKLE_DELAY (FortController)
constexpr uint32_t kWinDelay = 4960;     // WIN_DELAY (FortController)

}  // namespace

// ---- Wurmlöcher (WormholeController, WormholeTriggerController, GruntController.teleport) ----
const char* Game::Impl::wormhole_color(const std::string& type) {
    return type == "Blue" ? "#0088FF" : type == "Red" ? "#FF0000" : "#00FF00";  // WormholeView.ts COLORS
}
Game::Impl::WormholeObj* Game::Impl::wormhole(int32_t id) {
    for (WormholeObj& wh : wormholes)
        if (wh.id == id) return &wh;
    return nullptr;
}
void Game::Impl::hide_wormhole(WormholeObj& wh) {
    if (!wh.visual && wh.wwd_index < 0) return;
    ObjectChange c;
    c.kind = ObjectChange::Kind::Removed;
    c.wwd_index = wh.visual ? -1 : wh.wwd_index;
    c.item_id = wh.visual;
    c.item = "WORMHOLE";
    object_changes.push_back(c);
    wh.visual = 0;
    wh.wwd_index = -1;
}
// Bild je Zustand: TELEPORTEROPEN, TELEPORTER, TELEPORTERCLOSE (WormholeView.ts ANI), Lichtfarbe nach Typ.
void Game::Impl::show_wormhole(WormholeObj& wh) {
    hide_wormhole(wh);
    ObjectChange c;
    c.kind = ObjectChange::Kind::Added;
    c.item_id = next_item_id++;
    c.x = tile_center(wh.tile.x);
    c.y = tile_center(wh.tile.y);
    c.item = "WORMHOLE";
    c.image_set = "GAME/IMAGEZ/WORMHOLE";
    c.ani = std::string("GAME/ANIZ/") +
            (wh.state == 0   ? "TELEPORTEROPEN"
             : wh.state == 2 ? "TELEPORTERCLOSE"
                             : "TELEPORTER") +
            ".ANI";
    c.color = wormhole_color(wh.type);
    object_changes.push_back(c);
    wh.visual = c.item_id;
}
void Game::Impl::spawn_wormhole(TilePos tile, TilePos target, const std::string& type, bool ephemeral,
                                uint32_t duration, const TilePos* exit) {
    WormholeObj wh;
    wh.id = next_wormhole++;
    wh.tile = tile;
    wh.target = target;
    if (exit) wh.exit = *exit, wh.has_exit = true;
    wh.type = type;
    wh.state = 0;
    wh.ephemeral = ephemeral;
    wh.duration = duration;
    show_wormhole(wh);
    wormholes.push_back(wh);
    sound("GAME/SOUNDZ/TELEPORTEROPEN", tile_center(tile.x), tile_center(tile.y));
    schedule(kWormholeOpen, Task{TaskKind::WormholeOpened, wh.id, 0, {}, 0});
}
void Game::Impl::wormhole_opened(int32_t id) {
    WormholeObj* wh = wormhole(id);
    if (!wh) return;
    wh->state = 1;
    show_wormhole(*wh);
    if (wh->duration) schedule(wh->duration, Task{TaskKind::WormholeClose, id, 0, {}, 0});
    if (wh->ephemeral) return;
    if (Grunt* g = grunt_on(wh->tile)) {
        if (g->alive() && !g->moving) {
            const TilePos target = wh->target;
            use_wormhole(id);
            teleport(*g, target);
        }
    }
}
// WormholeController.use: schließen, am Ziel ein kurzes Wurmloch, am Ausgang eines zurück, grüne öffnen neu.
void Game::Impl::use_wormhole(int32_t id) {
    WormholeObj* wh = wormhole(id);
    if (!wh) return;
    const WormholeObj copy = *wh;
    close_wormhole(id);
    spawn_wormhole(copy.target, copy.target, copy.type, kEphemeral, kWormholeEphemeral);
    if (copy.has_exit) spawn_wormhole(copy.exit, copy.tile, copy.type, kPermanent, 0);
    if (copy.type == "Green")
        schedule(kWormholeGreenDelay, Task{TaskKind::WormholeReopen, 0, 0, copy.tile, index(copy.target)});
}
void Game::Impl::close_wormhole(int32_t id) {
    WormholeObj* wh = wormhole(id);
    if (!wh || wh->state == 2) return;
    wh->state = 2;
    show_wormhole(*wh);
    sound("GAME/SOUNDZ/TELEPORTERCLOSE", tile_center(wh->tile.x), tile_center(wh->tile.y));
    schedule(kWormholeClose, Task{TaskKind::WormholeGone, id, 0, {}, 0});
}
void Game::Impl::wormhole_gone(int32_t id) {
    for (size_t i = 0; i < wormholes.size(); ++i)
        if (wormholes[i].id == id) {
            hide_wormhole(wormholes[i]);
            wormholes.erase(wormholes.begin() + std::ptrdiff_t(i));
            return;
        }
}
// GruntController.teleport: Grunt verschwindet, erscheint am Ziel (Eintritt), landet nach 4600 ms.
void Game::Impl::teleport(Grunt& g, TilePos target) {
    interrupt(g);
    if (valid(g.tile) && occ[size_t(index(g.tile))] == g.id) occ[size_t(index(g.tile))] = 0;
    g.walking = false;
    g.tile = target;
    set_action(g, GruntAction::Entrance);
    g.entrance_kind = "ONE";
    if (human(g.team)) voice(g, voices_entry());
    schedule_grunt(g, kTeleportSquash, TaskKind::FinishTeleport, target);
}
void Game::Impl::finish_teleport(Grunt& g, TilePos target) {
    if (Grunt* there = grunt_on(target))
        if (there->id != g.id) squash(*there);
    occ[size_t(index(target))] = g.id;
    schedule_grunt(g, kTeleportTime - kTeleportSquash, TaskKind::FinishEntrance);
}
// TileController.checkTile für Wurmloch und geheimen Auslöser. true, wenn der Grunt teleportiert wird.
// Geheimer Teleporter-Auslöser (SecretTeleporterTrigger): der erste Grunt auf der Kachel öffnet das Wurmloch.
void Game::Impl::fire_wormhole_trigger(Grunt& g, TilePos p) {
    for (size_t i = 0; i < wormhole_triggers.size(); ++i)
        if (wormhole_triggers[i].tile == p) {
            const WormholeTriggerObj t = wormhole_triggers[i];
            wormhole_triggers.erase(wormhole_triggers.begin() + std::ptrdiff_t(i));
            if (g.team == 0) found_secret_teleporter = true;  // gefunden = ausgelöst (vermutet)
            spawn_wormhole(t.enter, t.target, "Red", kPermanent, t.duration, &t.exit);
            voice(g, "VOICES/SECRETSPOT/SECRETSPOT", {"A", "B", "C", "D", "E", "F", "G"});
            break;
        }
}
bool Game::Impl::check_wormholes(Grunt& g, TilePos p) {
    for (size_t i = 0; i < secret_levels.size(); ++i) {
        const SecretLevelObj& s = secret_levels[i];
        if (!(s.tile == p) || g.team != 0 || (!s.tool.empty() && g.tool != s.tool) ||
            (!s.toy.empty() && g.toy != s.toy))
            continue;
        const int area = rules->area();
        GameEvent& e = push_event(GameEventKind::SecretLevel, tile_center(p.x), tile_center(p.y), g.id);
        e.detail = "AREA" + std::to_string(area) + "/WORLDZ/LEVEL" + std::to_string(100 + area) + ".WWD";
        voice(g, "VOICES/SECRETSPOT/SECRETSPOT", {"A", "B", "C", "D", "E", "F", "G"});
        secret_levels.erase(secret_levels.begin() + std::ptrdiff_t(i));
        break;
    }
    fire_wormhole_trigger(g, p);
    for (const WormholeObj& wh : wormholes)
        if (wh.tile == p && !wh.ephemeral && wh.state == 1) {
            const int32_t id = wh.id;
            const TilePos target = wh.target;
            use_wormhole(id);
            teleport(g, target);
            return true;
        }
    return false;
}

// ---- Schalter und Auslöser (SwitchController, TriggerController) ----
std::vector<LinkRef>* Game::Impl::links_of(TilePos p) {
    const auto it = links.find(index(p));
    return it == links.end() ? nullptr : &it->second;
}
// Verzögerung und Dauer eines Auslösers gelten nur für Zeit- und geheime Schalter. Alle anderen Schalter schalten
// sofort und bleibend, auch wenn im Level Werte stehen (Gruntz.exe 1.01, FUN_0046c000: die Schalterarten rufen den
// Auslöser direkt auf, nur Zeit und geheim hängen ihn an die Zeitliste, FUN_005129b0; Level 8: Todesbrücken am
// blauen Trittschalter mit Dauer 2500).
void Game::Impl::trigger_toggle(size_t ti, bool timed) {
    TriggerObj& t = triggers[ti];
    const int32_t current = tile_at(t.tile);
    if (!timed) {
        trigger_down(t);
        return;
    }
    if (t.delay)
        schedule(uint32_t(t.delay), Task{TaskKind::TriggerDown, int32_t(ti), ++t.gen_down, {}, 0});
    else
        trigger_down(t);
    if (t.duration)
        schedule(uint32_t(t.duration + t.delay), Task{TaskKind::TriggerUp, int32_t(ti), ++t.gen_up, {}, current});
}
void Game::Impl::trigger_down(TriggerObj& t) {
    if (t.set_tile)
        set_tile(t.tile, t.set_tile);
    else
        toggle_tile(t.tile);
    update_tile(t.tile);
}
void Game::Impl::trigger_up(TriggerObj& t, int32_t previous) {
    if (t.set_tile)
        set_tile(t.tile, previous);
    else
        toggle_tile(t.tile);
    update_tile(t.tile);
}
// elapsed: so viel dieses Umlaufs ist schon vorbei (nur beim Laden mit Vorlauf).
void Game::Impl::trigger_loop(size_t ti, uint32_t elapsed) {
    TriggerObj& t = triggers[ti];
    const bool down = !t.duration || elapsed < uint32_t(t.duration);  // noch in der umgeschalteten Hälfte
    if (down) {
        toggle_tile(t.tile);
        update_tile(t.tile);
    }
    if (t.duration) {
        if (down)
            schedule(uint32_t(t.duration) - elapsed, Task{TaskKind::TriggerDown, int32_t(ti), ++t.gen_down, {}, 0});
        if (t.release)
            schedule(uint32_t(t.duration + t.release) - elapsed,
                     Task{TaskKind::TriggerLoop, int32_t(ti), ++t.gen_loop, {}, 0});
    }
}
// Rote Pyramiden wechseln alle gemeinsam (SwitchController.toggleRedPyramids).
void Game::Impl::toggle_red_pyramids() {
    for (const TilePos& p : red_pyramids) {
        toggle_tile(p);
        update_tile(p);
    }
}
void Game::Impl::reach_checkpoint(CheckpointObj& c) {
    // Spielhilfe "Pressure Platez": die karierte Fahne geht hoch. Bild 1 liegt unten, die Bilder 2 bis 5 wehen
    // (CHECKPOINTFLAGSET.ANI).
    if (!c.reached)
        replace_visual(c.wwd_index, c.visual, tile_center(c.tile.x), tile_center(c.tile.y),
                       "GAME/IMAGEZ/CHECKPOINTFLAG", "GAME/ANIZ/CHECKPOINTFLAGSET.ANI", "", 1);
    c.reached = true;
    sound("GAME/SOUNDZ/FLAGRISE", tile_center(c.tile.x), tile_center(c.tile.y));
    push_event(GameEventKind::Checkpoint, tile_center(c.tile.x), tile_center(c.tile.y));
}
void Game::Impl::set_pressed(SwitchObj& s, bool pressed) {
    if (s.pressed == pressed) return;
    toggle_tile(s.tile);
    s.pressed = pressed;
}
SwitchObj* Game::Impl::switch_at(TilePos p) {
    for (SwitchObj& s : switches)
        if (s.tile == p) return &s;
    return nullptr;
}
namespace {
// Checkpoint switches demand a certain tool or toy (item = pickup number). true: g does not carry it.
bool lacks_switch_item(const SwitchObj& s, const Grunt* g) {
    const std::string need = pickup_item(s.item);
    const bool ok =
        g && (starts_with(need, "WARPSTONE") ? starts_with(g->tool, "WARPSTONEZ") : g->tool == need || g->toy == need);
    return !need.empty() && !ok;
}
}  // namespace

// A time switch stays down until all its triggers have run through.
void Game::Impl::lock_time_switch(SwitchObj& s, const std::vector<LinkRef>& refs) {
    s.disabled = true;
    int32_t max_time = 0;
    for (const LinkRef& r : refs)
        if (!r.checkpoint) max_time = std::max(max_time, triggers[r.index].delay + triggers[r.index].duration);
    const size_t si = size_t(&s - switches.data());
    schedule(uint32_t(max_time), Task{TaskKind::SwitchEnable, int32_t(si), ++s.gen_enable, {}, 0});
}

// A switch of several: it acts only once all others on the same tiles are down.
void Game::Impl::press_many_switch(const SwitchObj& s, const std::vector<LinkRef>& refs, uint64_t tr, bool timed) {
    if (!others_pressed(refs, s.tile)) return;
    for (const LinkRef& r : refs) {
        if (r.checkpoint)
            reach_checkpoint(checkpoints[r.index]);
        else
            trigger_toggle(r.index, timed);
    }
    if (tr & kTraitCheckpointSwitch)
        for (const LinkRef& r : refs)
            if (!r.checkpoint)
                for (const TilePos& sw : triggers[r.index].links)
                    if (SwitchObj* o = switch_at(sw)) o->disabled = true;
}

// An orange switch enables the disabled switches it links to and fires their triggers.
void Game::Impl::enable_linked_switches(const SwitchObj& s, bool timed) {
    for (const TilePos& sw : s.links) {
        SwitchObj* o = switch_at(sw);
        if (!o || !o->disabled) continue;
        enable_switch(*o);
        if (std::vector<LinkRef>* l = links_of(sw)) {
            const std::vector<LinkRef> copy = *l;
            for (const LinkRef& r : copy)
                if (!r.checkpoint) trigger_toggle(r.index, timed);
        }
    }
}

void Game::Impl::press_switch(SwitchObj& s, Grunt* g) {
    const uint64_t tr = traits_at(s.tile);
    if (!(tr & kTraitSwitch) || (tr & kTraitLowSwitch)) return;
    if ((tr & kTraitCheckpointSwitch) && s.item && lacks_switch_item(s, g)) return;
    const int32_t sx = tile_center(s.tile.x), sy = tile_center(s.tile.y);
    if (!(tr & kTraitCheckpointSwitch)) sound("GAME/SOUNDZ/SWITCHDOWN", sx, sy);
    set_pressed(s, kPressed);
    std::vector<LinkRef> refs;
    if (std::vector<LinkRef>* l = links_of(s.tile)) refs = *l;
    const bool timed = (tr & (kTraitTimeSwitch | kTraitSecretSwitch)) != 0;
    if (tr & kTraitTimeSwitch) lock_time_switch(s, refs);
    if (tr & kTraitManySwitch) {
        press_many_switch(s, refs, tr, timed);
    } else if (tr & kTraitRedSwitch) {
        toggle_red_pyramids();
    } else {
        for (const LinkRef& r : refs)
            if (!r.checkpoint) trigger_toggle(r.index, timed);
        if (tr & kTraitOrangeSwitch) enable_linked_switches(s, timed);
    }
    if (g && g->team == 0 && ((tr & kTraitSecretSwitch) || secret_switch_tiles.count(index(s.tile))))
        found_secret_switch = true;
    if (tr & kTraitSecretSwitch) {
        sound("GAME/SOUNDZ/SECRETSWITCH", sx, sy);
        if (g) voice(*g, "VOICES/SECRETSWITCH/SECRETSWITCH", {"A", "B", "C", "D", "E", "F", "G", "H"});
    }
    if (tr & (kTraitOneSwitch | kTraitOrangeSwitch | kTraitTimeSwitch | kTraitSecretSwitch)) s.disabled = true;
}
// Sind alle anderen Schalter, die dieselben Kacheln schalten, gedrückt?
bool Game::Impl::others_pressed(const std::vector<LinkRef>& refs, TilePos self) const {
    for (const LinkRef& r : refs) {
        if (r.checkpoint) continue;
        for (const TilePos& sw : triggers[r.index].links)
            if (sw != self && !has(sw, kTraitLowSwitch)) return false;
    }
    return true;
}
void Game::Impl::enable_switch(SwitchObj& s) {
    set_pressed(s, kReleased);
    s.disabled = false;
}
void Game::Impl::release_switch(SwitchObj& s) {
    if (s.disabled) return;
    const uint64_t tr = traits_at(s.tile);
    if (!(tr & kTraitLowSwitch)) return;
    if (!(tr & kTraitCheckpointSwitch)) sound("GAME/SOUNDZ/SWITCHUP", tile_center(s.tile.x), tile_center(s.tile.y));
    set_pressed(s, kReleased);
    std::vector<LinkRef> refs;
    if (std::vector<LinkRef>* l = links_of(s.tile)) refs = *l;
    if (tr & kTraitPurpleSwitch) {
        // Spielhilfe "Switchez": zurück nur, wenn vorher alle Schalter der Gruppe gedrückt waren.
        if (others_pressed(refs, s.tile))
            for (const LinkRef& r : refs)
                if (!r.checkpoint) trigger_toggle(r.index, kUntimed);
    } else if (tr & kTraitHoldSwitch) {
        if (tr & kTraitRedSwitch)
            toggle_red_pyramids();
        else
            for (const LinkRef& r : refs)
                if (!r.checkpoint) trigger_toggle(r.index, kUntimed);
    }
}

// ---- Ausgang (FortController) ----
void Game::Impl::win(Grunt& by) {
    if (exit_started) return;
    exit_started = true;
    voice(by, voices_exit());
    push_event(GameEventKind::LevelExit, tile_center(by.tile.x), tile_center(by.tile.y), by.id);
    survivors = 0;
    for (const Grunt& g : grunts)
        if (g.team == 0 && g.alive()) ++survivors;
    for (Grunt& g : grunts) {
        if (g.team != by.team || !g.alive()) continue;
        interrupt(g);
        g.walking = false;
        g.exiting = true;
        set_action(g, GruntAction::Exit);
    }
    for (std::vector<int32_t>& v : selection) v.clear();
    schedule(kTinkleDelay, Task{TaskKind::Tinkle, 0, 0, by.tile, 0});
    schedule(kWinDelay, Task{TaskKind::WinDone, 0, 0, {}, 0});
}

}  // namespace gruntz
