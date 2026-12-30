#include "editor/map_mouse.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "editor/level_building.h"
#include "editor/object_places.h"

namespace gruntz {
namespace {

constexpr int kReach = 16;         // half a tile: how far from its position an object can be clicked
constexpr int kDragThreshold = 4;  // pixels, a click may tremble that much

// The tiles between two, both included, for a mouse that moves faster than one tile per picture.
std::vector<TilePos> tiles_between(TilePos a, TilePos b) {
    const int steps = (std::max)(std::abs(b.x - a.x), std::abs(b.y - a.y));
    std::vector<TilePos> tiles;
    for (int i = 0; i <= steps; ++i)
        tiles.push_back(steps ? TilePos{a.x + (b.x - a.x) * i / steps, a.y + (b.y - a.y) * i / steps} : a);
    return tiles;
}

}  // namespace

std::string MapMouse::press(int x, int y, bool shift, const Brush& brush) {
    if (brush.object) return place(*brush.object, x, y);
    if (!brush.tile) return shift && selected_tile(document_, selection_) ? connect(x, y) : press_object(x, y);
    drag_ = Drag{shift ? Kind::Fill : Kind::Paint, x, y, x, y, document_.steps_done(), *brush.tile};
    dragging_ = true;
    return shift ? "" : move(x, y);
}

std::string MapMouse::move(int x, int y) {
    if (!dragging_) return "";
    const TilePos before = tile_at(drag_.x, drag_.y), now = tile_at(x, y);
    drag_.x = x;
    drag_.y = y;
    if (drag_.kind == Kind::Paint && paint_tiles(document_, tiles_between(before, now), drag_.tile)) return "Painted";
    return "";
}

std::string MapMouse::release() {
    if (!dragging_) return "";
    std::string told;
    if (drag_.kind == Kind::Fill) told = fill();
    if (drag_.kind == Kind::Object) told = drop_object();
    stop();
    return told;
}

void MapMouse::stop() {
    if (dragging_ && drag_.kind == Kind::Paint) document_.join_steps(drag_.first_step);
    dragging_ = false;
}

std::string MapMouse::press_object(int x, int y) {
    const std::vector<ObjectKey> found = objects_at(x, y);
    const bool again = selection_.object && std::find(found.begin(), found.end(), *selection_.object) != found.end();
    if (!again) select_at(x, y);
    if (!selection_.object) return "";
    drag_ = Drag{Kind::Object, x, y, x, y};
    dragging_ = true;
    drag_.select_next = again;
    return "";
}

std::string MapMouse::drop_object() {
    if (!moved()) {
        if (drag_.select_next) select_at(drag_.x, drag_.y);
        return "";
    }
    const std::optional<WwdObject> target = dragged();
    const WwdObject* now = selection_.object ? document_.object(*selection_.object) : nullptr;
    if (!target || !now || (target->x == now->x && target->y == now->y)) return "";
    return move_object(document_, *selection_.object, target->x, target->y) ? "Moved" : "Not moved: no room there";
}

bool MapMouse::moved() const {
    return (std::max)(std::abs(drag_.x - drag_.from_x), std::abs(drag_.y - drag_.from_y)) > kDragThreshold;
}

std::optional<WwdObject> MapMouse::dragged() const {
    const WwdObject* now = selection_.object ? document_.object(*selection_.object) : nullptr;
    if (!now || !dragging_ || drag_.kind != Kind::Object || !moved()) return std::nullopt;
    WwdObject o = *now;
    if (stands_free(o.logic)) {
        o.x += drag_.x - drag_.from_x;
        o.y += drag_.y - drag_.from_y;
        return o;
    }
    const TilePos tile = tile_at(drag_.x, drag_.y);
    if (tile == tile_at(o.x, o.y)) return o;
    o.x = tile_center(tile.x);
    o.y = tile_center(tile.y);
    return o;
}

std::string MapMouse::fill() {
    const TilePos a = tile_at(drag_.from_x, drag_.from_y), b = tile_at(drag_.x, drag_.y), size = level_size(document_);
    const int left = (std::max)(0, (std::min)(a.x, b.x)), right = (std::min)(size.x - 1, (std::max)(a.x, b.x));
    const int top = (std::max)(0, (std::min)(a.y, b.y)), bottom = (std::min)(size.y - 1, (std::max)(a.y, b.y));
    std::vector<TilePos> tiles;
    for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x) tiles.push_back({x, y});
    return paint_tiles(document_, tiles, drag_.tile) ? "Filled " + std::to_string(tiles.size()) + " tiles" : "";
}

std::string MapMouse::place(const WwdObject& object, int x, int y) {
    const std::optional<ObjectKey> key = place_object(document_, object, x, y);
    if (!key) return "Not placed: no room there";
    selection_ = Selection();
    selection_.object = *key;
    return "Placed";
}

// Shift and click: an object that names tiles gets the next one, everything else is about switches.
std::string MapMouse::connect(int x, int y) {
    const TilePos tile = tile_at(x, y);
    const WwdObject* now = selection_.object ? document_.object(*selection_.object) : nullptr;
    if (!now || !has_places(*now)) return connect_tiles(document_, *selected_tile(document_, selection_), tile).message;
    if (!document_.tile(tile.x, tile.y)) return "Not possible: outside of the level";
    if (placed_for_ != selection_.object) next_place_ = 0;
    placed_for_ = selection_.object;
    WwdObject o = *now;
    std::string told = set_place(o, next_place_, tile);
    if (told.empty()) return "Not possible there";
    ++next_place_;
    document_.set_object(*selection_.object, o);
    return told;
}

void MapMouse::select_at(int x, int y) {
    const std::vector<ObjectKey> found = objects_at(x, y);
    if (found.empty()) return select_tile(x, y);
    auto at = selection_.object ? std::find(found.begin(), found.end(), *selection_.object) : found.end();
    if (at != found.end()) ++at;
    selection_ = Selection();
    selection_.object = at == found.end() ? found.front() : *at;
}

void MapMouse::select_tile(int x, int y) {
    const TilePos tile = tile_at(x, y);
    selection_ = Selection();
    if (document_.tile(tile.x, tile.y)) selection_.tile = std::make_pair(tile.x, tile.y);
}

std::vector<ObjectKey> MapMouse::objects_at(int x, int y) const {
    std::vector<std::pair<int, size_t>> close;
    const std::vector<WwdObject>& objects = document_.objects();
    for (size_t i = 0; i < objects.size(); ++i) {
        const int distance = (std::max)(std::abs(objects[i].x - x), std::abs(objects[i].y - y));
        if (distance <= kReach) close.emplace_back(distance, i);
    }
    std::sort(close.begin(), close.end());
    std::vector<ObjectKey> keys;
    keys.reserve(close.size());
    for (const auto& c : close) keys.push_back(document_.key(c.second));
    return keys;
}

std::optional<MarkedArea> MapMouse::preview() const {
    if (!dragging_ || drag_.kind == Kind::Paint) return std::nullopt;
    if (drag_.kind == Kind::Object) {
        const std::optional<WwdObject> o = dragged();
        if (!o) return std::nullopt;
        return MarkedArea{o->x - kReach, o->y - kReach, o->x + kReach - 1, o->y + kReach - 1};
    }
    const TilePos a = tile_at(drag_.from_x, drag_.from_y), b = tile_at(drag_.x, drag_.y);
    constexpr int kSize = Game::kTileSize;
    return MarkedArea{(std::min)(a.x, b.x) * kSize, (std::min)(a.y, b.y) * kSize,
                      ((std::max)(a.x, b.x) + 1) * kSize - 1, ((std::max)(a.y, b.y) + 1) * kSize - 1};
}

}  // namespace gruntz
