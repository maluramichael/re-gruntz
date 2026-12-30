#include "editor/object_places.h"

#include <algorithm>
#include <iterator>

#include "assets/world.h"

namespace gruntz {
namespace {

using Value = int32_t& (*)(WwdObject&);

// Which numbers name a tile is read in game/game_load.cpp.
struct PlaceRule {
    const char* logic;
    const char* name;
    Value x, y;
};

constexpr PlaceRule kRules[] = {
    {"Teleporter", "leads to", [](WwdObject& o) -> int32_t& { return o.speed_x; },
     [](WwdObject& o) -> int32_t& { return o.speed_y; }},
    {"SecretTeleporterTrigger", "opens at", [](WwdObject& o) -> int32_t& { return o.score; },
     [](WwdObject& o) -> int32_t& { return o.points; }},
    {"SecretTeleporterTrigger", "leads to", [](WwdObject& o) -> int32_t& { return o.speed_x; },
     [](WwdObject& o) -> int32_t& { return o.speed_y; }},
    {"SecretTeleporterTrigger", "way back at", [](WwdObject& o) -> int32_t& { return o.powerup; },
     [](WwdObject& o) -> int32_t& { return o.damage; }},
    {"KitchenSlime", "other corner", [](WwdObject& o) -> int32_t& { return o.speed_x; },
     [](WwdObject& o) -> int32_t& { return o.speed_y; }},
};
constexpr int32_t kObjectGuard = 6;  // GruntStartingPoint.points, game/items.h ai_name
constexpr PlaceRule kGuardRule = {"GruntStartingPoint", "guards", [](WwdObject& o) -> int32_t& { return o.min_x; },
                                  [](WwdObject& o) -> int32_t& { return o.max_x; }};

// The way of a rain cloud or a UFO: up to six points, one with x 0 is none.
struct WayPointValues {
    int32_t *x, *y;
};
std::vector<WayPointValues> way_values(WwdObject& o) {
    std::vector<WayPointValues> values;
    for (WwdRect* r : {&o.move_rect, &o.hit_rect, &o.attack_rect}) {
        values.push_back({&r->left, &r->top});
        values.push_back({&r->right, &r->bottom});
    }
    return values;
}

bool has_way(const WwdObject& o) {
    return o.logic == "RainCloud" || o.logic == "UFO";
}

std::vector<PlaceRule> rules_of(const WwdObject& o) {
    std::vector<PlaceRule> rules;
    std::copy_if(std::begin(kRules), std::end(kRules), std::back_inserter(rules),
                 [&](const PlaceRule& r) { return o.logic == r.logic; });
    if (o.logic == kGuardRule.logic && o.points == kObjectGuard) rules.push_back(kGuardRule);
    return rules;
}

std::string set_way_point(WwdObject& o, TilePos tile) {
    if (tile.x == 0) return "";
    std::vector<WayPointValues> way = way_values(o);
    const auto end = std::find_if(way.begin(), way.end(), [](const WayPointValues& p) { return *p.x == 0; });
    if (end != way.begin() && TilePos{*(end - 1)->x, *(end - 1)->y} == tile) {
        *(end - 1)->x = *(end - 1)->y = 0;
        return "Last point of the way removed";
    }
    if (end == way.end()) return "";
    *end->x = tile.x;
    *end->y = tile.y;
    return "Point " + std::to_string(end - way.begin() + 1) + " of the way";
}

}  // namespace

std::vector<ObjectPlace> object_places(const WwdObject& object) {
    WwdObject o = object;
    std::vector<ObjectPlace> places;
    for (const PlaceRule& r : rules_of(o)) places.push_back({r.name, {r.x(o), r.y(o)}});
    if (has_way(o))
        for (const WayPointValues& p : way_values(o))
            if (*p.x) places.push_back({"way " + std::to_string(places.size() + 1), {*p.x, *p.y}});
    return places;
}

bool has_places(const WwdObject& object) {
    return has_way(object) || !rules_of(object).empty();
}

std::string set_place(WwdObject& object, size_t turn, TilePos tile) {
    if (has_way(object)) return set_way_point(object, tile);
    const std::vector<PlaceRule> rules = rules_of(object);
    if (rules.empty()) return "";
    const PlaceRule& rule = rules[turn % rules.size()];
    rule.x(object) = tile.x;
    rule.y(object) = tile.y;
    return object.logic + " " + rule.name + " " + std::to_string(tile.x) + ", " + std::to_string(tile.y);
}

void shift_places(WwdObject& object, TilePos by, TilePos level_size) {
    const auto shift = [&](int32_t& x, int32_t& y, int32_t lowest_x) {
        x = (std::max)(lowest_x, (std::min)(x + by.x, level_size.x - 1));
        y = (std::max)(0, (std::min)(y + by.y, level_size.y - 1));
    };
    constexpr int32_t kNoWayPoint = 0;
    for (const PlaceRule& r : rules_of(object)) shift(r.x(object), r.y(object), 0);
    if (has_way(object))
        for (const WayPointValues& p : way_values(object))
            if (*p.x != kNoWayPoint) shift(*p.x, *p.y, kNoWayPoint + 1);
}

}  // namespace gruntz
