// Items of the rules: pick up, reveal, megaphone, help books.
#include "game/game_impl.h"

namespace gruntz {

namespace {

constexpr bool kFastBomb = true;       // Zeitbombe: kurze Zündschnur
constexpr uint32_t kHelpDelay = 1160;  // HELP_DELAY (PickupController)
constexpr uint32_t kMegaphoneDelay = 1000;
// ATTRIBUTEZ [Powerupz] GhostTime, SuperSpeedTime, InvulnerabilityTime, DeathTouchTime, ReactiveArmorTime, RoidzTime.
// Ein Chip im Level kann eine eigene Dauer tragen (WWD face_dir, Dizgruntled effectTime).
constexpr uint32_t kPowerupDuration = 20000;

}  // namespace

// ---- Aufheben (PickupController) ----
std::string Game::Impl::pickup_animation_name(const std::string& item) {
    if (item == "MEGAPHONEZ") return "MEGAPHONE";
    if (starts_with(item, "WARPSTONEZ")) return "WARPSTONE";
    if (starts_with(item, "SECRET") && item.size() == 7) return item.substr(6);
    return item;
}
void Game::Impl::remove_item(ItemObj& it) {
    remove_visual(it.peek);
    it.present = false;
    ObjectChange c;
    c.kind = ObjectChange::Kind::Removed;
    c.wwd_index = it.wwd_index;
    c.item_id = it.id;
    c.x = tile_center(it.tile.x);
    c.y = tile_center(it.tile.y);
    c.item = it.item;
    object_changes.push_back(c);
}
void Game::Impl::count_found(const std::string& item) {
    const ItemType type = item_type(item);
    if (type == ItemType::Tool && !is_warpstone(item))
        ++found_tools;
    else if (type == ItemType::Toy)
        ++found_toys;
    else if (type == ItemType::Powerup)
        ++found_powerups;
}
void Game::Impl::count_battle_pickup(Grunt& g, ItemType type, const std::string& item) {
    if (type == ItemType::Tool)
        ++bt[g.team].tools;
    else if (type == ItemType::Toy)
        ++bt[g.team].toys;
    else if (type == ItemType::Powerup)
        ++bt[g.team].powerups;
    else if (type == ItemType::Curse)
        apply_curse(g, item);
}

void Game::Impl::take_powerup(Grunt& g, const ItemObj& it) {
    g.powerup = it.item;
    if (it.item == "DEATHTOUCH") g.rate = 800;
    ++g.powerup_gen;
    // Conversion has no default duration, it wears the Grunt down until his death. That a duration on the chip
    // (Battlez maps) ends it too is assumed.
    const bool conversion = it.item == "CONVERSION";
    if (conversion) {
        g.rate = tool_info(g.tool).rate;  // a replaced DEATHTOUCH would never end otherwise
        schedule(kConversionTick, Task{TaskKind::ConversionHurt, g.id, g.powerup_gen, {}, 0});
    }
    if (!conversion || it.effect_ms)
        schedule(it.effect_ms ? it.effect_ms : kPowerupDuration,
                 Task{TaskKind::EndPowerup, g.id, g.powerup_gen, {}, 0});
}

void Game::Impl::use_utility(Grunt& g, const ItemObj& it) {
    if (it.item == "TOYBOX" && !it.toy.empty()) {
        g.toy = it.toy;
        g.spell = it.spell;
    } else if (it.item == "STOPWATCH") {
        add_time(easy ? 2 * kStopwatchMs : kStopwatchMs);  // FUN_0044DC20
    } else if (it.item == "MEGAPHONEZ" && human(g.team)) {
        schedule(kMegaphoneDelay, Task{TaskKind::Megaphone, g.team, 0, {}, 0});
    } else if (it.item == "HEALTH1")
        g.health = std::min(20, g.health + 5);
    else if (it.item == "HEALTH2")
        g.health = std::min(20, g.health + 10);
    else if (it.item == "HEALTH3")
        g.health = 20;
}

void Game::Impl::take_item(Grunt& g, const ItemObj& it, ItemType type) {
    switch (type) {
        case ItemType::Tool:
            g.tool = it.item;
            g.rate = tool_info(it.item).rate;
            g.walk_use_tool = false;
            if (it.item == "WINGZ") g.flight = 20;
            if (it.spell) g.spell = it.spell;  // PickupController: the spell goes to the Grunt
            break;
        case ItemType::Toy:
            g.toy = it.item;
            if (it.spell) g.spell = it.spell;
            break;
        case ItemType::Powerup:
            take_powerup(g, it);
            break;
        case ItemType::Utility:
            use_utility(g, it);
            break;
        case ItemType::Reward:
            if (g.team == 0) {
                if (it.item == "COIN")
                    ++coins;
                else if (starts_with(it.item, "SECRET"))
                    letters += it.item.substr(6);
            }
            break;
        default:
            break;
    }
}

void Game::Impl::pickup(Grunt& g, ItemObj& it) {
    interrupt(g);
    remove_item(it);
    if (it.item == "TOYBOX" && it.team != g.team && !it.toy.empty()) {
        // PickupController: a box of another team -> the Grunt plays with it at once.
        g.walking = false;
        play_toy(g, it.toy, it.spell, kForeignToy);
        return;
    }
    const ItemType type = item_type(it.item);
    // Game help "Completing a Questz Level": found tools, toys and powerups. What comes out of the Grunt machine
    // (without an item number) is not found: it already counted with the megaphone (Gruntz.exe 1.01, 0x00465d50 and
    // 0x004d1b90).
    if (g.team == 0 && it.id) count_found(it.item == "MEGAPHONEZ" ? next_megaphone_item() : it.item);
    if (battle && g.team >= 0 && g.team < 4) count_battle_pickup(g, type, it.item);
    take_item(g, it, type);
    set_action(g, GruntAction::Item);
    const int32_t x = tile_center(g.tile.x), y = tile_center(g.tile.y);
    GameEvent& e = push_event(GameEventKind::Pickup, x, y, g.id);
    e.detail = it.item;
    e.animation = "GRUNTZ/ANIZ/PICKUPS/" + pickup_animation_name(it.item);
    e.images = "GRUNTZ/IMAGEZ/PICKUPS";
    sound(type == ItemType::Powerup || starts_with(it.item, "SECRET") ? "GAME/SOUNDZ/POWERUP" : "GAME/SOUNDZ/TREASURE",
          x, y);
    if (it.item == "MEGAPHONEZ") {
        const std::string next = next_megaphone_item();
        if (!next.empty()) voice(g, "VOICES/MEGAPHONEZ/" + pickup_voice_name(next) + "PHONEZ", {"A", "B"});
    } else if (item_type(it.item) != ItemType::Reward || it.item == "COIN") {
        voice(g, "VOICES/PICKUPZ/" + pickup_voice_name(it.item) + "PICKUP", {"A", "B"});
    }
    schedule_grunt(g, kPickupDelay, TaskKind::FinishPickup);
}
// Gruntz.exe FUN_004D5400: unter Kachel und Fels zählt nur ein Megaphon (powerup 0x32), die Reste in points
// anderer Gegenstände nicht. Gegenstand = points, Reihenfolge = score.
void Game::Impl::add_megaphone_item(const WwdObject& o) {
    if (pickup_item(o.powerup) == "MEGAPHONEZ" && !pickup_item(o.points).empty())
        megaphone_items.emplace(o.score, pickup_item(o.points));
}

// TeamController.megaphone: nächster Gegenstand der Liste kommt in die erste freie Zeile seiner Art.
std::string Game::Impl::next_megaphone_item() const {
    return megaphone_items.empty() ? std::string() : megaphone_items.begin()->second;
}
void Game::Impl::megaphone(int team) {
    if (megaphone_items.empty() || team < 0 || team > 3) return;
    const std::string item = megaphone_items.begin()->second;
    megaphone_items.erase(megaphone_items.begin());
    const ItemType type = item_type(item);
    const int row = type == ItemType::Tool ? 0 : type == ItemType::Toy ? 1 : 2;
    for (int s = 0; s < 4; ++s)
        if (slots[team][row * 4 + s].empty()) {
            slots[team][row * 4 + s] = item;
            slot_time[team][row * 4 + s] = now;
            return;
        }
}
void Game::Impl::pickup_help(Grunt& g, ItemObj& it) {
    interrupt(g);
    remove_item(it);
    set_action(g, GruntAction::Item);
    GameEvent& e = push_event(GameEventKind::Help, tile_center(g.tile.x), tile_center(g.tile.y), g.id);
    e.detail = std::to_string(it.help_text);
    e.animation = "GRUNTZ/ANIZ/PICKUPS/HELPBOX";
    e.images = "GRUNTZ/IMAGEZ/PICKUPS";
    e.only_team = g.team;
    voice(g, "VOICES/PICKUPZ/HELPBOOKPICKUPA", {});
    schedule_grunt(g, kHelpDelay, TaskKind::FinishPickup);
}
void Game::Impl::finish_pickup(Grunt& g) {
    if (starts_with(g.tool, "WARPSTONE") && g.action == GruntAction::Item)
        sound("GAME/SOUNDZ/WARPSTONEFLY", tile_center(g.tile.x), tile_center(g.tile.y));
    set_idle(g);
    check_idle(g);
}
// team gilt nur für Spielzeugkisten (Besitzer und Farbe), spell für die Farbe von Stab und Rolle.
ItemObj& Game::Impl::add_item(TilePos p, const std::string& item, int team, int spell) {
    ItemObj it;
    it.id = next_item_id++;
    it.tile = p;
    it.item = item;
    it.team = team;
    it.spell = spell;
    items.push_back(it);
    show_item(it);
    return items.back();
}
// Die Spielzeugkiste hat eigene Bilder außerhalb der Symbole und trägt die Farbe ihres Teams (Spielhilfe "Toy
// Boxez").
void Game::Impl::show_item(const ItemObj& it) {
    ObjectChange c;
    c.kind = ObjectChange::Kind::Added;
    c.item_id = it.id;
    c.x = tile_center(it.tile.x);
    c.y = tile_center(it.tile.y);
    c.item = it.item;
    const auto img = item_images.find(it.item);
    if (it.item == "TOYBOX") {
        c.image_set = "GAME/IMAGEZ/TOYBOX";
        c.color = team_color_name(it.team);
    } else if (img != item_images.end()) {
        c.image_set = img->second;
        if (!battle && (it.item == "WAND" || it.item == "SCROLL")) c.color = spell_color_name(it.spell);
    } else {
        ++missing;
    }
    object_changes.push_back(c);
}
// HiddenPickupController.reveal: Gegenstand erscheint, Kachel wird umgeschaltet (oder auf reveal_tile gesetzt).
void Game::Impl::reveal(ItemObj& it) {
    if (!it.hidden || !it.present) return;
    it.present = false;
    const TilePos p = it.tile;
    const std::string item = it.item == "WARPSTONE" ? "WARPSTONEZ1" : it.item;  // ohne Levelnummer: Stufe 1 (vermutet)
    const int32_t next = it.reveal_tile;
    if (item == "TIMEBOMB") spawn_time_bomb(p, kFastBomb);
    if (!item.empty() && item != "TIMEBOMB") {
        const std::string toy = it.toy;
        const int team = it.team, spell = it.spell;
        const uint32_t effect = it.effect_ms;
        ItemObj& added = add_item(p, item, team, spell);  // it kann danach ungültig sein (Vektor wächst)
        added.toy = toy;
        added.effect_ms = effect;
    }
    toggle_tile(p, next);
    update_tile(p);
}
ItemObj* Game::Impl::hidden_item_at(TilePos p) {
    for (ItemObj& it : items)
        if (it.hidden && it.present && it.tile == p) return &it;
    return nullptr;
}

}  // namespace gruntz
