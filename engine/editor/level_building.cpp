#include "editor/level_building.h"

#include <algorithm>
#include <array>
#include <utility>

#include "assets/world.h"
#include "editor/object_places.h"
#include "game/object_links.h"
#include "game/tile_rules.h"

namespace gruntz {
namespace {

constexpr char kSwitch[] = "TileTriggerSwitch", kTrigger[] = "TileTrigger", kSecretTrigger[] = "TileSecretTrigger",
               kFlag[] = "CheckpointTrigger", kBricks[] = "Brickz", kGiantRock[] = "GiantRock";
constexpr int32_t kSwitchedMs = 5000;  // how long a time or secret switch lasts, a usual value of the original levels
constexpr int32_t kSelfRunningMs = 2000;
constexpr int32_t kPlainGround = 1;
constexpr int32_t kGiantRockTile = 286;  // GROCK_TL, the other eight follow row by row
constexpr size_t kRockTiles = 9;

// Everything done while it lives is one step for undo.
class OneStep {
public:
    explicit OneStep(LevelDocument& document) : document_(document), first_(document.steps_done()) {}
    ~OneStep() { document_.join_steps(first_); }
    OneStep(const OneStep&) = delete;
    OneStep& operator=(const OneStep&) = delete;
    OneStep(OneStep&&) = delete;
    OneStep& operator=(OneStep&&) = delete;

private:
    LevelDocument& document_;
    size_t first_;
};

TileRules rules_of(const LevelDocument& document) {
    return TileRules(level_area_number(document.level()));
}

int32_t number_at(const LevelDocument& document, TilePos p) {
    return document.tile(p.x, p.y).value_or(WwdPlane::kEmptyTile);
}

TilePos tile_of(const WwdObject& o) {
    return tile_at(o.x, o.y);
}

WwdObject new_object(const std::string& logic, const std::string& image_set, TilePos tile) {
    WwdObject o;
    o.logic = logic;
    o.image_set = image_set;
    o.i = -1;  // like every object of the original levels
    o.x = tile_center(tile.x);
    o.y = tile_center(tile.y);
    return o;
}

void add_missing(LevelDocument& document, const WwdObject& o) {
    if (!object_on_tile(document, o.logic, tile_of(o))) document.add_object(o);
}

void add_what_the_tile_needs(LevelDocument& document, const TileRules& rules, TilePos p, int32_t number) {
    if (rules.has(number, kTraitSwitch | kTraitLowSwitch))
        add_missing(document, new_object(kSwitch, "GAME_WAPWORLDONLY_SWITCH", p));
    if (rules.has(number, kTraitBrickz)) add_missing(document, new_object(kBricks, "GAME_WAPWORLDONLY_BRICK", p));
    if (rules.has(number, kTraitAuto)) {
        WwdObject bridge = new_object(kTrigger, "GAME_WAPWORLDONLY_TRIGGER", p);
        bridge.damage = kSelfRunningMs;
        add_missing(document, bridge);
    }
}

// The tiles below a giant rock, row by row.
std::array<int32_t*, kRockTiles> tiles_below(WwdObject& rock) {
    WwdRect &a = rock.move_rect, &b = rock.hit_rect, &c = rock.attack_rect;
    return {&a.left, &a.top, &a.right, &b.left, &b.top, &b.right, &c.left, &c.top, &c.right};
}

TilePos rock_tile(TilePos center, size_t n) {
    return {center.x - 1 + int32_t(n % 3), center.y - 1 + int32_t(n / 3)};
}

void lift_rock(LevelDocument& document, WwdObject rock) {
    const auto below = tiles_below(rock);
    std::vector<TileChange> tiles;
    for (size_t n = 0; n < below.size(); ++n) {
        const TilePos p = rock_tile(tile_of(rock), n);
        if (number_at(document, p) == kGiantRockTile + int32_t(n)) tiles.push_back({p.x, p.y, *below[n]});
    }
    document.set_tiles(tiles);
}

// false when a part of it would lie outside of the level.
bool drop_rock(LevelDocument& document, WwdObject& rock) {
    const auto below = tiles_below(rock);
    std::vector<TileChange> tiles;
    for (size_t n = 0; n < below.size(); ++n) {
        const TilePos p = rock_tile(tile_of(rock), n);
        const std::optional<int32_t> number = document.tile(p.x, p.y);
        if (!number) return false;
        *below[n] = *number;
        tiles.push_back({p.x, p.y, kGiantRockTile + int32_t(n)});
    }
    document.set_tiles(tiles);
    return true;
}

// Puts the object there, false: outside of the level or another one of its kind is in the way.
bool stand(const LevelDocument& document, WwdObject& o, int x, int y) {
    const TilePos tile = tile_at(x, y);
    if (!document.tile(tile.x, tile.y)) return false;
    o.x = x;
    o.y = y;
    if (stands_free(o.logic)) return true;
    if (object_on_tile(document, o.logic, tile)) return false;
    o.x = tile_center(tile.x);
    o.y = tile_center(tile.y);
    return true;
}

// ---- Connecting ----

enum class LinkResult { Linked, Unlinked, Full };

LinkResult toggle_link(WwdObject& o, TilePos tile) {
    std::vector<TilePos> links = read_links(o);
    const auto at = std::find(links.begin(), links.end(), tile);
    const bool linked = at != links.end();
    if (linked)
        links.erase(at);
    else
        links.push_back(tile);
    if (!write_links(o, links)) return LinkResult::Full;
    return linked ? LinkResult::Unlinked : LinkResult::Linked;
}

Connection told(LinkResult result) {
    if (result == LinkResult::Full) return {false, "Not connected: at most 12 switches move one thing"};
    return {true, result == LinkResult::Linked ? "Connected" : "Connection removed"};
}

struct Ends {
    TilePos from, to;
};

class Connector {
public:
    Connector(LevelDocument& document, Ends ends) : document_(document), rules_(rules_of(document)), ends_(ends) {}

    Connection toggle() {
        if (!is_switch(ends_.from)) std::swap(ends_.from, ends_.to);
        if (!is_switch(ends_.from)) return {false, "Not connected: one of the two has to be a switch"};
        if (has(ends_.from, kTraitRedSwitch)) return {false, "Not needed: a red switch moves all red pyramids"};
        const bool orange = has(ends_.from, kTraitOrangeSwitch) && has(ends_.to, kTraitOrangeSwitch);
        const std::string logic = moving_logic();
        if (!orange && logic.empty()) return {false, "Not connected: this tile is no bridge, pyramid, arrow or flag"};
        const OneStep step(document_);
        add_missing(document_, new_object(kSwitch, "GAME_WAPWORLDONLY_SWITCH", ends_.from));
        if (orange) return orange_pair();
        if (const auto there = object_on_tile(document_, logic, ends_.to)) return change(*there);
        return add(logic);
    }

private:
    bool has(TilePos p, uint64_t trait) const { return rules_.has(number_at(document_, p), trait); }
    bool is_switch(TilePos p) const {
        return has(p, kTraitSwitch | kTraitLowSwitch) || object_on_tile(document_, kSwitch, p);
    }
    // A switch below a rock or a mound counts as secret too, as in the original levels.
    bool secret() const {
        return has(ends_.from, kTraitSecretSwitch) || !has(ends_.from, kTraitSwitch | kTraitLowSwitch);
    }

    // The kind of object at the target that keeps the link, "" when nothing can move there.
    std::string moving_logic() const {
        if (has(ends_.to, kTraitTrigger) || object_on_tile(document_, kTrigger, ends_.to)) return kTrigger;
        if (object_on_tile(document_, kFlag, ends_.to)) return kFlag;
        return secret() ? kSecretTrigger : "";
    }

    void give_time(WwdObject& o) const {
        if (o.logic != kFlag && !o.damage && (secret() || has(ends_.from, kTraitTimeSwitch))) o.damage = kSwitchedMs;
    }

    Connection change(const ObjectKey& key) {
        WwdObject o = *document_.object(key);
        const LinkResult result = toggle_link(o, ends_.from);
        if (result == LinkResult::Full) return told(result);
        const bool useless = o.logic != kFlag && !has(ends_.to, kTraitAuto) && read_links(o).empty();
        if (result == LinkResult::Linked) give_time(o);
        if (useless)
            document_.remove_object(key);
        else
            document_.set_object(key, o);
        return told(result);
    }

    Connection add(const std::string& logic) {
        WwdObject o = new_object(logic, "GAME_WAPWORLDONLY_TRIGGER", ends_.to);
        if (logic == kSecretTrigger) o.smarts = kPlainGround;
        give_time(o);
        const LinkResult result = toggle_link(o, ends_.from);
        if (result == LinkResult::Linked && !document_.add_object(o)) return {false, "Not connected: the mod is full"};
        return told(result);
    }

    // Each of the two names the other one.
    Connection orange_pair() {
        add_missing(document_, new_object(kSwitch, "GAME_WAPWORLDONLY_SWITCH", ends_.to));
        const auto from = object_on_tile(document_, kSwitch, ends_.from),
                   to = object_on_tile(document_, kSwitch, ends_.to);
        if (!from || !to || *from == *to) return {false, "Not connected"};
        WwdObject a = *document_.object(*from), b = *document_.object(*to);
        const LinkResult result = toggle_link(a, ends_.to);
        const std::vector<TilePos> back = read_links(b);
        const bool named = std::find(back.begin(), back.end(), ends_.from) != back.end();
        if (named != (result == LinkResult::Linked) && toggle_link(b, ends_.from) == LinkResult::Full)
            return told(LinkResult::Full);
        if (result == LinkResult::Full) return told(result);
        document_.set_object(*from, a);
        document_.set_object(*to, b);
        return told(result);
    }

    LevelDocument& document_;
    TileRules rules_;
    Ends ends_;
};

}  // namespace

TilePos level_size(const LevelDocument& document) {
    const WwdPlane& plane = document.level().main_plane();
    return {plane.tiles_x, plane.tiles_y};
}

std::optional<ObjectKey> object_on_tile(const LevelDocument& document, const std::string& logic, TilePos tile) {
    const std::vector<WwdObject>& objects = document.objects();
    const auto at = std::find_if(objects.begin(), objects.end(),
                                 [&](const WwdObject& o) { return o.logic == logic && tile_of(o) == tile; });
    if (at == objects.end()) return std::nullopt;
    return document.key(size_t(at - objects.begin()));
}

bool paint_tiles(LevelDocument& document, const std::vector<TilePos>& tiles, int32_t number) {
    const OneStep step(document);
    std::vector<TileChange> changes;
    changes.reserve(tiles.size());
    for (const TilePos& p : tiles) changes.push_back({p.x, p.y, number});
    if (!document.set_tiles(changes)) return false;
    const TileRules rules = rules_of(document);
    for (const TilePos& p : tiles)
        if (document.tile(p.x, p.y)) add_what_the_tile_needs(document, rules, p, number);
    return true;
}

bool stands_free(const std::string& logic) {
    return logic == "EyeCandy" || logic == "EyeCandyAni" || logic == "BehindCandy" || logic == "BehindCandyAni" ||
           logic == "DoNothing" || logic == "GlobalAmbientSound" || logic == "FortressFlag";
}

std::optional<ObjectKey> place_object(LevelDocument& document, WwdObject wanted, int x, int y) {
    const OneStep step(document);
    const TilePos before = tile_of(wanted);
    if (!stand(document, wanted, x, y)) return std::nullopt;
    const TilePos now = tile_of(wanted);
    shift_places(wanted, {now.x - before.x, now.y - before.y}, level_size(document));
    if (wanted.logic == kGiantRock && !drop_rock(document, wanted)) return std::nullopt;
    return document.add_object(wanted);
}

bool move_object(LevelDocument& document, const ObjectKey& key, int x, int y) {
    const WwdObject* now = document.object(key);
    if (!now) return false;
    const WwdObject before = *now;
    WwdObject moved = before;
    if (!stand(document, moved, x, y)) return false;
    if (moved.logic != kGiantRock) return document.set_object(key, moved);
    const TilePos center = tile_of(moved), size = level_size(document);
    if (center.x < 1 || center.y < 1 || center.x + 1 >= size.x || center.y + 1 >= size.y) return false;
    const OneStep step(document);
    lift_rock(document, before);
    return drop_rock(document, moved) && document.set_object(key, moved);
}

bool remove_object(LevelDocument& document, const ObjectKey& key) {
    const WwdObject* now = document.object(key);
    if (!now) return false;
    const WwdObject before = *now;
    const OneStep step(document);
    if (before.logic == kGiantRock) lift_rock(document, before);
    return document.remove_object(key);
}

Connection connect_tiles(LevelDocument& document, TilePos a, TilePos b) {
    if (a == b) return {false, "Not connected: the same tile"};
    if (!document.tile(a.x, a.y) || !document.tile(b.x, b.y)) return {false, "Not connected: outside of the level"};
    return Connector(document, {a, b}).toggle();
}

std::vector<TileLink> links_of_tile(const LevelDocument& document, TilePos tile) {
    std::vector<TileLink> links;
    for (const WwdObject& o : document.objects()) {
        const bool is_switch = o.logic == kSwitch;
        if (!is_switch && o.logic != kTrigger && o.logic != kSecretTrigger && o.logic != kFlag) continue;
        const TilePos own = tile_of(o);
        for (const TilePos& other : read_links(o))
            if (own == tile || other == tile) links.push_back(is_switch ? TileLink{own, other} : TileLink{other, own});
    }
    return links;
}

}  // namespace gruntz
