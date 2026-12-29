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

// decltype and not auto&: clang 18 turns a generic lambda that returns auto& into no function pointer.
constexpr ObjectField kFields[] = {
    text("logic", [](auto& o) -> decltype((o.logic)) { return o.logic; }),
    text("image_set", [](auto& o) -> decltype((o.image_set)) { return o.image_set; }),
    text("sound", [](auto& o) -> decltype((o.sound)) { return o.sound; }),
    text("name", [](auto& o) -> decltype((o.name)) { return o.name; }),
    number("x", [](auto& o) -> decltype((o.x)) { return o.x; }),
    number("y", [](auto& o) -> decltype((o.y)) { return o.y; }),
    number("z", [](auto& o) -> decltype((o.z)) { return o.z; }),
    number("frame", [](auto& o) -> decltype((o.i)) { return o.i; }),
    number("score", [](auto& o) -> decltype((o.score)) { return o.score; }),
    number("points", [](auto& o) -> decltype((o.points)) { return o.points; }),
    number("powerup", [](auto& o) -> decltype((o.powerup)) { return o.powerup; }),
    number("damage", [](auto& o) -> decltype((o.damage)) { return o.damage; }),
    number("smarts", [](auto& o) -> decltype((o.smarts)) { return o.smarts; }),
    number("health", [](auto& o) -> decltype((o.health)) { return o.health; }),
    number("direction", [](auto& o) -> decltype((o.direction)) { return o.direction; }),
    number("face_dir", [](auto& o) -> decltype((o.face_dir)) { return o.face_dir; }),
    number("speed", [](auto& o) -> decltype((o.speed)) { return o.speed; }),
    number("counter", [](auto& o) -> decltype((o.counter)) { return o.counter; }),
    number("time_delay", [](auto& o) -> decltype((o.time_delay)) { return o.time_delay; }),
    number("frame_delay", [](auto& o) -> decltype((o.frame_delay)) { return o.frame_delay; }),
    number("width", [](auto& o) -> decltype((o.width)) { return o.width; }),
    number("height", [](auto& o) -> decltype((o.height)) { return o.height; }),
    number("speed_x", [](auto& o) -> decltype((o.speed_x)) { return o.speed_x; }),
    number("speed_y", [](auto& o) -> decltype((o.speed_y)) { return o.speed_y; }),
    number("tweak_x", [](auto& o) -> decltype((o.tweak_x)) { return o.tweak_x; }),
    number("tweak_y", [](auto& o) -> decltype((o.tweak_y)) { return o.tweak_y; }),
    number("min_x", [](auto& o) -> decltype((o.min_x)) { return o.min_x; }),
    number("min_y", [](auto& o) -> decltype((o.min_y)) { return o.min_y; }),
    number("max_x", [](auto& o) -> decltype((o.max_x)) { return o.max_x; }),
    number("max_y", [](auto& o) -> decltype((o.max_y)) { return o.max_y; }),
    number("move_res_x", [](auto& o) -> decltype((o.move_res_x)) { return o.move_res_x; }),
    number("move_res_y", [](auto& o) -> decltype((o.move_res_y)) { return o.move_res_y; }),
    number("move_left", [](auto& o) -> decltype((o.move_rect.left)) { return o.move_rect.left; }),
    number("move_top", [](auto& o) -> decltype((o.move_rect.top)) { return o.move_rect.top; }),
    number("move_right", [](auto& o) -> decltype((o.move_rect.right)) { return o.move_rect.right; }),
    number("move_bottom", [](auto& o) -> decltype((o.move_rect.bottom)) { return o.move_rect.bottom; }),
    number("hit_left", [](auto& o) -> decltype((o.hit_rect.left)) { return o.hit_rect.left; }),
    number("hit_top", [](auto& o) -> decltype((o.hit_rect.top)) { return o.hit_rect.top; }),
    number("hit_right", [](auto& o) -> decltype((o.hit_rect.right)) { return o.hit_rect.right; }),
    number("hit_bottom", [](auto& o) -> decltype((o.hit_rect.bottom)) { return o.hit_rect.bottom; }),
    number("attack_left", [](auto& o) -> decltype((o.attack_rect.left)) { return o.attack_rect.left; }),
    number("attack_top", [](auto& o) -> decltype((o.attack_rect.top)) { return o.attack_rect.top; }),
    number("attack_right", [](auto& o) -> decltype((o.attack_rect.right)) { return o.attack_rect.right; }),
    number("attack_bottom", [](auto& o) -> decltype((o.attack_rect.bottom)) { return o.attack_rect.bottom; }),
    number("clip_left", [](auto& o) -> decltype((o.clip_rect.left)) { return o.clip_rect.left; }),
    number("clip_top", [](auto& o) -> decltype((o.clip_rect.top)) { return o.clip_rect.top; }),
    number("clip_right", [](auto& o) -> decltype((o.clip_rect.right)) { return o.clip_rect.right; }),
    number("clip_bottom", [](auto& o) -> decltype((o.clip_rect.bottom)) { return o.clip_rect.bottom; }),
    number("user_rect1_left", [](auto& o) -> decltype((o.user_rect1.left)) { return o.user_rect1.left; }),
    number("user_rect1_top", [](auto& o) -> decltype((o.user_rect1.top)) { return o.user_rect1.top; }),
    number("user_rect1_right", [](auto& o) -> decltype((o.user_rect1.right)) { return o.user_rect1.right; }),
    number("user_rect1_bottom", [](auto& o) -> decltype((o.user_rect1.bottom)) { return o.user_rect1.bottom; }),
    number("user_rect2_left", [](auto& o) -> decltype((o.user_rect2.left)) { return o.user_rect2.left; }),
    number("user_rect2_top", [](auto& o) -> decltype((o.user_rect2.top)) { return o.user_rect2.top; }),
    number("user_rect2_right", [](auto& o) -> decltype((o.user_rect2.right)) { return o.user_rect2.right; }),
    number("user_rect2_bottom", [](auto& o) -> decltype((o.user_rect2.bottom)) { return o.user_rect2.bottom; }),
    number("user_value1", [](auto& o) -> decltype((o.user_values[0])) { return o.user_values[0]; }),
    number("user_value2", [](auto& o) -> decltype((o.user_values[1])) { return o.user_values[1]; }),
    number("user_value3", [](auto& o) -> decltype((o.user_values[2])) { return o.user_values[2]; }),
    number("user_value4", [](auto& o) -> decltype((o.user_values[3])) { return o.user_values[3]; }),
    number("user_value5", [](auto& o) -> decltype((o.user_values[4])) { return o.user_values[4]; }),
    number("user_value6", [](auto& o) -> decltype((o.user_values[5])) { return o.user_values[5]; }),
    number("user_value7", [](auto& o) -> decltype((o.user_values[6])) { return o.user_values[6]; }),
    number("user_value8", [](auto& o) -> decltype((o.user_values[7])) { return o.user_values[7]; }),
    bits("add_flags", [](auto& o) -> decltype((o.add_flags)) { return o.add_flags; }),
    bits("dynamic_flags", [](auto& o) -> decltype((o.dynamic_flags)) { return o.dynamic_flags; }),
    bits("draw_flags", [](auto& o) -> decltype((o.draw_flags)) { return o.draw_flags; }),
    bits("user_flags", [](auto& o) -> decltype((o.user_flags)) { return o.user_flags; }),
    bits("object_type", [](auto& o) -> decltype((o.object_type)) { return o.object_type; }),
    bits("hit_type_flags", [](auto& o) -> decltype((o.hit_type_flags)) { return o.hit_type_flags; }),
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
