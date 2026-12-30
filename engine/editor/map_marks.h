#pragma once
// What the editor draws over the level: boxes for objects without a picture, the frame of the selection, lines to
// everything the selection is connected with.
#include <cstdint>
#include <optional>
#include <vector>

#include "editor/inspector.h"
#include "editor/level_document.h"

namespace gruntz {

class Surface;

// A part of the level in pixels, both corners belong to it.
struct MarkedArea {
    int left = 0, top = 0, right = 0, bottom = 0;
};

// The camera is the upper left corner of the picture in the level.
struct MapView {
    int cam_x = 0, cam_y = 0, width = 0, height = 0;
};

class MapMarks {
public:
    MapMarks(Surface& target, const MapView& view) : target_(target), view_(view) {}

    void draw_objects(const std::vector<WwdObject>& objects, const std::vector<bool>& without_picture);
    void draw_connections(const LevelDocument& document, const Selection& selection);
    void draw_selection(const LevelDocument& document, const Selection& selection);
    void draw_area(const MarkedArea& area);

private:
    void frame(const MarkedArea& area, uint32_t color);
    void line(TilePos from, TilePos to, uint32_t color);

    Surface& target_;
    MapView view_;
};

// The tile of the selection, that of the object or the selected one.
std::optional<TilePos> selected_tile(const LevelDocument& document, const Selection& selection);

}  // namespace gruntz
