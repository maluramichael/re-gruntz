#include "mods/object_fields.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iterator>

namespace gruntz {
namespace {

constexpr size_t kMaxTextLength = 128;  // the longest text in the original levels has 41 characters

template <class F>
constexpr ObjectField number(const char* name, F access) {
    return {name, {access, access}, {}, {}};
}
template <class F>
constexpr ObjectField bits(const char* name, F access) {
    return {name, {}, {access, access}, {}};
}
template <class F>
constexpr ObjectField text(const char* name, F access) {
    return {name, {}, {}, {access, access}};
}

constexpr ObjectField kFields[] = {
    text("logic", [](auto& o) -> auto& { return o.logic; }),
    text("image_set", [](auto& o) -> auto& { return o.image_set; }),
    text("sound", [](auto& o) -> auto& { return o.sound; }),
    text("name", [](auto& o) -> auto& { return o.name; }),
    number("x", [](auto& o) -> auto& { return o.x; }),
    number("y", [](auto& o) -> auto& { return o.y; }),
    number("z", [](auto& o) -> auto& { return o.z; }),
    number("frame", [](auto& o) -> auto& { return o.i; }),
    number("score", [](auto& o) -> auto& { return o.score; }),
    number("points", [](auto& o) -> auto& { return o.points; }),
    number("powerup", [](auto& o) -> auto& { return o.powerup; }),
    number("damage", [](auto& o) -> auto& { return o.damage; }),
    number("smarts", [](auto& o) -> auto& { return o.smarts; }),
    number("health", [](auto& o) -> auto& { return o.health; }),
    number("direction", [](auto& o) -> auto& { return o.direction; }),
    number("face_dir", [](auto& o) -> auto& { return o.face_dir; }),
    number("speed", [](auto& o) -> auto& { return o.speed; }),
    number("counter", [](auto& o) -> auto& { return o.counter; }),
    number("time_delay", [](auto& o) -> auto& { return o.time_delay; }),
    number("frame_delay", [](auto& o) -> auto& { return o.frame_delay; }),
    number("width", [](auto& o) -> auto& { return o.width; }),
    number("height", [](auto& o) -> auto& { return o.height; }),
    number("speed_x", [](auto& o) -> auto& { return o.speed_x; }),
    number("speed_y", [](auto& o) -> auto& { return o.speed_y; }),
    number("tweak_x", [](auto& o) -> auto& { return o.tweak_x; }),
    number("tweak_y", [](auto& o) -> auto& { return o.tweak_y; }),
    number("min_x", [](auto& o) -> auto& { return o.min_x; }),
    number("min_y", [](auto& o) -> auto& { return o.min_y; }),
    number("max_x", [](auto& o) -> auto& { return o.max_x; }),
    number("max_y", [](auto& o) -> auto& { return o.max_y; }),
    number("move_res_x", [](auto& o) -> auto& { return o.move_res_x; }),
    number("move_res_y", [](auto& o) -> auto& { return o.move_res_y; }),
    number("move_left", [](auto& o) -> auto& { return o.move_rect.left; }),
    number("move_top", [](auto& o) -> auto& { return o.move_rect.top; }),
    number("move_right", [](auto& o) -> auto& { return o.move_rect.right; }),
    number("move_bottom", [](auto& o) -> auto& { return o.move_rect.bottom; }),
    number("hit_left", [](auto& o) -> auto& { return o.hit_rect.left; }),
    number("hit_top", [](auto& o) -> auto& { return o.hit_rect.top; }),
    number("hit_right", [](auto& o) -> auto& { return o.hit_rect.right; }),
    number("hit_bottom", [](auto& o) -> auto& { return o.hit_rect.bottom; }),
    number("attack_left", [](auto& o) -> auto& { return o.attack_rect.left; }),
    number("attack_top", [](auto& o) -> auto& { return o.attack_rect.top; }),
    number("attack_right", [](auto& o) -> auto& { return o.attack_rect.right; }),
    number("attack_bottom", [](auto& o) -> auto& { return o.attack_rect.bottom; }),
    number("clip_left", [](auto& o) -> auto& { return o.clip_rect.left; }),
    number("clip_top", [](auto& o) -> auto& { return o.clip_rect.top; }),
    number("clip_right", [](auto& o) -> auto& { return o.clip_rect.right; }),
    number("clip_bottom", [](auto& o) -> auto& { return o.clip_rect.bottom; }),
    number("user_rect1_left", [](auto& o) -> auto& { return o.user_rect1.left; }),
    number("user_rect1_top", [](auto& o) -> auto& { return o.user_rect1.top; }),
    number("user_rect1_right", [](auto& o) -> auto& { return o.user_rect1.right; }),
    number("user_rect1_bottom", [](auto& o) -> auto& { return o.user_rect1.bottom; }),
    number("user_rect2_left", [](auto& o) -> auto& { return o.user_rect2.left; }),
    number("user_rect2_top", [](auto& o) -> auto& { return o.user_rect2.top; }),
    number("user_rect2_right", [](auto& o) -> auto& { return o.user_rect2.right; }),
    number("user_rect2_bottom", [](auto& o) -> auto& { return o.user_rect2.bottom; }),
    number("user_value1", [](auto& o) -> auto& { return o.user_values[0]; }),
    number("user_value2", [](auto& o) -> auto& { return o.user_values[1]; }),
    number("user_value3", [](auto& o) -> auto& { return o.user_values[2]; }),
    number("user_value4", [](auto& o) -> auto& { return o.user_values[3]; }),
    number("user_value5", [](auto& o) -> auto& { return o.user_values[4]; }),
    number("user_value6", [](auto& o) -> auto& { return o.user_values[5]; }),
    number("user_value7", [](auto& o) -> auto& { return o.user_values[6]; }),
    number("user_value8", [](auto& o) -> auto& { return o.user_values[7]; }),
    bits("add_flags", [](auto& o) -> auto& { return o.add_flags; }),
    bits("dynamic_flags", [](auto& o) -> auto& { return o.dynamic_flags; }),
    bits("draw_flags", [](auto& o) -> auto& { return o.draw_flags; }),
    bits("user_flags", [](auto& o) -> auto& { return o.user_flags; }),
    bits("object_type", [](auto& o) -> auto& { return o.object_type; }),
    bits("hit_type_flags", [](auto& o) -> auto& { return o.hit_type_flags; }),
};

bool plain_text(const std::string& value) {
    return value.size() <= kMaxTextLength &&
           std::all_of(value.begin(), value.end(), [](char c) { return c >= 0x20 && c < 0x7f; });
}

}  // namespace

const std::vector<ObjectField>& object_fields() {
    static const std::vector<ObjectField> fields(std::begin(kFields), std::end(kFields));
    return fields;
}

const ObjectField* find_object_field(const std::string& name) {
    for (const ObjectField& f : object_fields())
        if (name == f.name) return &f;
    return nullptr;
}

std::string field_value(const WwdObject& object, const ObjectField& field) {
    if (field.text) return field.text.read(object);
    if (field.number) return std::to_string(field.number.read(object));
    char hex[16];
    std::snprintf(hex, sizeof(hex), "0x%x", unsigned(field.bits.read(object)));
    return hex;
}

bool set_field_value(WwdObject& object, const ObjectField& field, const std::string& value) {
    if (field.text) {
        if (!plain_text(value)) return false;
        field.text.write(object) = value;
        return true;
    }
    int64_t n = 0;
    if (!parse_number(value, n)) return false;
    if (field.number) {
        if (n < -WwdLevel::kMaxNumber || n > WwdLevel::kMaxNumber) return false;
        field.number.write(object) = int32_t(n);
        return true;
    }
    if (n < 0 || n > 0xFFFFFFFFLL) return false;
    field.bits.write(object) = uint32_t(n);
    return true;
}

bool parse_number(const std::string& text, int64_t& value) {
    const bool negative = !text.empty() && text[0] == '-';
    const std::string digits = text.substr(negative ? 1 : 0);
    const bool hex = digits.compare(0, 2, "0x") == 0;
    const char* const allowed = hex ? "0123456789abcdefABCDEF" : "0123456789";
    const std::string body = digits.substr(hex ? 2 : 0);
    if (body.empty() || body.size() > 10 || body.find_first_not_of(allowed) != std::string::npos) return false;
    const int64_t n = std::strtoll(body.c_str(), nullptr, hex ? 16 : 10);
    value = negative ? -n : n;
    return true;
}

}  // namespace gruntz
