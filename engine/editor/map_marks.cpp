#include "editor/map_marks.h"

#include <algorithm>
#include <cstdlib>

#include "editor/level_building.h"
#include "editor/object_places.h"
#include "gfx/surface.h"

namespace gruntz {
namespace {

constexpr int kHalfTile = Game::kTileSize / 2, kHalfBox = 6;
constexpr uint32_t kObject = rgb(255, 160, 64), kSelected = rgb(255, 255, 255), kShadow = rgb(0, 0, 0);
constexpr uint32_t kSwitchLine = rgb(64, 232, 255), kPlaceLine = rgb(255, 224, 64);

MarkedArea area_of(TilePos tile) {
    const int left = tile.x * Game::kTileSize, top = tile.y * Game::kTileSize;
    return {left, top, left + Game::kTileSize - 1, top + Game::kTileSize - 1};
}

MarkedArea around(int x, int y, int half) {
    return {x - half, y - half, x + half - 1, y + half - 1};
}

}  // namespace

void MapMarks::frame(const MarkedArea& a, uint32_t color) {
    const int x = a.left - view_.cam_x, y = a.top - view_.cam_y, w = a.right - a.left + 1, h = a.bottom - a.top + 1;
    target_.fill_rect(x, y, w, 1, color);
    target_.fill_rect(x, y + h - 1, w, 1, color);
    target_.fill_rect(x, y, 1, h, color);
    target_.fill_rect(x + w - 1, y, 1, h, color);
}

// With a square at the second one.
void MapMarks::line(TilePos from, TilePos to, uint32_t color) {
    const int x0 = tile_center(from.x) - view_.cam_x, y0 = tile_center(from.y) - view_.cam_y;
    const int x1 = tile_center(to.x) - view_.cam_x, y1 = tile_center(to.y) - view_.cam_y;
    const int steps = (std::max)(1, (std::max)(std::abs(x1 - x0), std::abs(y1 - y0)));
    for (int i = 0; i <= steps; ++i)
        target_.fill_rect(x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps, 2, 2, color);
    target_.fill_rect(x1 - 5, y1 - 5, 10, 10, kShadow);
    target_.fill_rect(x1 - 4, y1 - 4, 8, 8, color);
}

void MapMarks::draw_objects(const std::vector<WwdObject>& objects, const std::vector<bool>& without_picture) {
    for (size_t i = 0; i < objects.size(); ++i) {
        const WwdObject& o = objects[i];
        const int x = o.x - view_.cam_x, y = o.y - view_.cam_y;
        if (!without_picture[i] || x < -kHalfTile || y < -kHalfTile || x > view_.width + kHalfTile ||
            y > view_.height + kHalfTile)
            continue;
        frame(around(o.x + 1, o.y + 1, kHalfBox), kShadow);
        frame(around(o.x, o.y, kHalfBox), kObject);
    }
}

void MapMarks::draw_connections(const LevelDocument& document, const Selection& selection) {
    const std::optional<TilePos> tile = selected_tile(document, selection);
    if (!tile) return;
    for (const TileLink& l : links_of_tile(document, *tile)) line(l.from, l.to, kSwitchLine);
    const WwdObject* o = selection.object ? document.object(*selection.object) : nullptr;
    if (!o) return;
    TilePos from = *tile;
    const bool one_way = o->logic == "RainCloud" || o->logic == "UFO";  // point after point
    for (const ObjectPlace& p : object_places(*o)) {
        line(from, p.tile, kPlaceLine);
        if (one_way) from = p.tile;
    }
}

void MapMarks::draw_selection(const LevelDocument& document, const Selection& selection) {
    if (const WwdObject* o = selection.object ? document.object(*selection.object) : nullptr)
        draw_area(around(o->x, o->y, kHalfTile));
    else if (selection.tile)
        draw_area(area_of({selection.tile->first, selection.tile->second}));
}

void MapMarks::draw_area(const MarkedArea& a) {
    frame({a.left + 1, a.top + 1, a.right + 1, a.bottom + 1}, kShadow);
    frame(a, kSelected);
}

std::optional<TilePos> selected_tile(const LevelDocument& document, const Selection& selection) {
    if (const WwdObject* o = selection.object ? document.object(*selection.object) : nullptr)
        return tile_at(o->x, o->y);
    if (selection.tile) return TilePos{selection.tile->first, selection.tile->second};
    return std::nullopt;
}

}  // namespace gruntz
