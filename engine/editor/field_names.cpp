#include "editor/field_names.h"

#include <algorithm>
#include <cctype>
#include <iterator>

#include "game/items.h"

namespace gruntz {
namespace {

using Namer = std::string (*)(int32_t value, const TileRules& rules);

std::string tool(int32_t v, const TileRules&) {
    return v == 0 ? "none" : tool_from_index(v);
}
std::string toy(int32_t v, const TileRules&) {
    return v == 0 ? "none" : toy_from_index(v);
}
std::string item(int32_t v, const TileRules&) {
    constexpr int32_t kTimeBomb = 99;  // pickup_item gives the same name to every number from 94 on
    return v == 0 ? "none" : v > kTimeBomb || (v >= 94 && v < kTimeBomb) ? "" : pickup_item(v);
}
std::string team(int32_t v, const TileRules&) {
    return team_color_name(v);
}
std::string behaviour(int32_t v, const TileRules&) {
    return v == 0 ? "none" : ai_name(v);
}
std::string puddle_color(int32_t v, const TileRules&) {
    return palette_color_name(v);
}
std::string spell(int32_t v, const TileRules&) {
    return spell_color_name(v);
}
std::string wormhole(int32_t v, const TileRules&) {
    return v == 0 ? "stays" : v == 1 ? "once" : "";
}
std::string turn(int32_t v, const TileRules&) {
    return v == 0 ? "left" : v == 1 ? "right" : "";
}
std::string slime_turn(int32_t v, const TileRules&) {
    return v == 0 ? "right" : v == 1 ? "left" : "";
}
std::string tile(int32_t v, const TileRules& rules) {
    return v == 0 ? "as it is" : rules.type_name(v);
}

// The meaning of the fields is read in game/game_load.cpp.
struct Entry {
    const char* logic;
    NamedField field;
    Namer namer;
};
constexpr Entry kEntries[] = {
    {"GruntStartingPoint", {"smarts", "team"}, team},
    {"GruntStartingPoint", {"powerup", "tool"}, tool},
    {"GruntStartingPoint", {"damage", "toy"}, toy},
    {"GruntStartingPoint", {"points", "behaviour"}, behaviour},
    {"GruntStartingPoint", {"direction", "sees, tiles"}, nullptr},
    {"InGameIcon", {"face_dir", "ms or spell"}, spell},
    {"InGameIcon", {"points", "megaphone"}, item},
    {"InGameIcon", {"score", "its order"}, nullptr},
    {"CoveredPowerup", {"powerup", "item"}, item},
    {"CoveredPowerup", {"smarts", "tile then"}, tile},
    {"GiantRock", {"powerup", "item below"}, item},
    {"TileTriggerSwitch", {"smarts", "needs"}, item},
    {"TileTrigger", {"points", "waits, ms"}, nullptr},
    {"TileTrigger", {"damage", "lasts, ms"}, nullptr},
    {"TileTrigger", {"health", "pause, ms"}, nullptr},
    {"TileSecretTrigger", {"smarts", "tile then"}, tile},
    {"TileSecretTrigger", {"points", "waits, ms"}, nullptr},
    {"TileSecretTrigger", {"damage", "lasts, ms"}, nullptr},
    {"SecretLevelTrigger", {"powerup", "needs tool"}, tool},
    {"SecretLevelTrigger", {"damage", "needs toy"}, item},
    {"GruntPuddle", {"score", "colour"}, puddle_color},
    {"ExitTrigger", {"smarts", "team"}, team},
    {"FortressFlag", {"smarts", "team"}, team},
    {"GruntCreationPoint", {"smarts", "team"}, team},
    {"WayPoint", {"smarts", "team"}, team},
    {"GuardPoint", {"smarts", "team"}, team},
    {"Teleporter", {"smarts", "wormhole"}, wormhole},
    {"RollingBall", {"speed", "ms per tile"}, nullptr},
    {"RollingBall", {"points", "breaks, ms"}, nullptr},
    {"ObjectDropper", {"speed", "ms per tile"}, nullptr},
    {"KitchenSlime", {"speed", "ms per tile"}, nullptr},
    {"KitchenSlime", {"direction", "turns"}, slime_turn},
    {"RainCloud", {"speed", "ms per tile"}, nullptr},
    {"RainCloud", {"damage", "stops, ms"}, nullptr},
    {"UFO", {"speed", "ms per tile"}, nullptr},
    {"UFO", {"damage", "stops, ms"}, nullptr},
    {"UFO", {"face_dir", "one turn, ms"}, nullptr},
    {"SpotLight", {"smarts", "radius"}, nullptr},
    {"SpotLight", {"damage", "half turn, ms"}, nullptr},
    {"SpotLight", {"direction", "turns"}, turn},
    {"StaticHazard", {"points", "waits, ms"}, nullptr},
    {"StaticHazard", {"damage", "pause, ms"}, nullptr},
    {"InGameText", {"smarts", "text number"}, nullptr},
};
constexpr int32_t kHighestNamed = 400;  // tiles go up to 329, items to 99

Namer namer_of(const std::string& logic, const std::string& field) {
    const Entry* const at = std::find_if(std::begin(kEntries), std::end(kEntries),
                                         [&](const Entry& e) { return logic == e.logic && field == e.field.field; });
    return at == std::end(kEntries) ? nullptr : at->namer;
}

std::string lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return text;
}

}  // namespace

std::vector<NamedField> named_fields(const std::string& logic) {
    std::vector<NamedField> fields;
    for (const Entry& e : kEntries)
        if (logic == e.logic) fields.push_back(e.field);
    return fields;
}

std::string value_name(const std::string& logic, const std::string& field, int32_t value, const TileRules& rules) {
    const Namer namer = namer_of(logic, field);
    return namer && value >= 0 ? namer(value, rules) : std::string();
}

std::optional<int32_t> value_of_name(const std::string& logic, const std::string& field, const std::string& name,
                                     const TileRules& rules) {
    const Namer namer = namer_of(logic, field);
    if (!namer || name.empty()) return std::nullopt;
    const std::string wanted = lower(name);
    for (int32_t v = 0; v <= kHighestNamed; ++v)
        if (lower(namer(v, rules)) == wanted) return v;
    return std::nullopt;
}

int32_t step_value(const std::string& logic, const std::string& field, ValueStep step, const TileRules& rules) {
    const Namer namer = namer_of(logic, field);
    if (!namer) return step.from;
    for (int32_t v = step.from + step.by; v >= 0 && v <= kHighestNamed; v += step.by)
        if (!namer(v, rules).empty()) return v;
    return step.from;
}

}  // namespace gruntz
