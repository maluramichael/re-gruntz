#pragma once
// The values of a level object by name, one table for the diffs of mods (mods/level_diff.h) and the inspector of the
// editor. The names are part of the mod format: add new ones, never rename one.
#include <cstdint>
#include <string>
#include <vector>

#include "assets/world.h"

namespace gruntz {

template <class T>
struct FieldAccess {
    const T& (*read)(const WwdObject&) = nullptr;
    T& (*write)(WwdObject&) = nullptr;
    explicit constexpr operator bool() const { return read != nullptr; }
};

// Exactly one of the three is set.
struct ObjectField {
    const char* name = "";
    FieldAccess<int32_t> number;
    FieldAccess<uint32_t> bits;
    FieldAccess<std::string> text;
};

// Every value of WwdObject except its id, the ones an editor needs most first.
const std::vector<ObjectField>& object_fields();
const ObjectField* find_object_field(const std::string& name);

// Numbers decimal, bits as 0x..., text as it is.
std::string field_value(const WwdObject& object, const ObjectField& field);
// false for a value the field cannot hold: no number, beyond WwdLevel::kMaxNumber, text that is too long or has other
// characters than printable ASCII. The object is unchanged then.
bool set_field_value(WwdObject& object, const ObjectField& field, const std::string& value);

// A decimal number, or with "0x" a hexadecimal one. false for anything else, also when something follows the number.
bool parse_number(const std::string& text, int64_t& value);

}  // namespace gruntz
