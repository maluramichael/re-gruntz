#pragma once
// What the values of an object mean to a player: "tool" for powerup of a grunt, and "CLUB" for its value 4. For the
// inspector of the editor, the mod keeps the names and numbers of mods/object_fields.h.
#include <optional>
#include <string>
#include <vector>

#include "assets/world.h"
#include "game/tile_rules.h"

namespace gruntz {

struct NamedField {
    const char* field;
    const char* label;
};
// The values that matter most for an object of this kind, in the order to show them. Empty: nothing is known.
std::vector<NamedField> named_fields(const std::string& logic);

// "CLUB" for 4, "" without a name.
std::string value_name(const std::string& logic, const std::string& field, int32_t value, const TileRules& rules);
// The other way round, upper or lower case does not matter.
std::optional<int32_t> value_of_name(const std::string& logic, const std::string& field, const std::string& name,
                                     const TileRules& rules);
// The next value with a name, `by` is 1 or -1. The same value when there is none.
struct ValueStep {
    int32_t from = 0;
    int by = 1;  // or -1
};
int32_t step_value(const std::string& logic, const std::string& field, ValueStep step, const TileRules& rules);

}  // namespace gruntz
