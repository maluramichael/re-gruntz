#include "game/object_links.h"

#include <algorithm>
#include <array>

#include "assets/world.h"

namespace gruntz {
namespace {

constexpr int32_t kColumn = 256;

template <class Object>
auto link_values(Object& o) {
    auto &m = o.move_rect, &h = o.hit_rect, &a = o.attack_rect;
    return std::array<decltype(&m.left), kMaxLinks>{&m.left,  &m.top,    &m.right, &m.bottom, &h.left,  &h.top,
                                                    &h.right, &h.bottom, &a.left,  &a.top,    &a.right, &a.bottom};
}

bool can_be_written(const TilePos& p) {
    return p.x >= 0 && p.y >= 0 && p.y < kColumn && (p.x || p.y);
}

}  // namespace

std::vector<TilePos> read_links(const WwdObject& object) {
    std::vector<TilePos> links;
    for (const int32_t* value : link_values(object))
        if (*value) links.push_back(TilePos{*value / kColumn, *value % kColumn});
    return links;
}

bool write_links(WwdObject& object, const std::vector<TilePos>& links) {
    if (links.size() > kMaxLinks || !std::all_of(links.begin(), links.end(), can_be_written)) return false;
    const auto values = link_values(object);
    for (size_t i = 0; i < values.size(); ++i) *values[i] = i < links.size() ? links[i].x * kColumn + links[i].y : 0;
    return true;
}

}  // namespace gruntz
