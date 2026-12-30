#pragma once
// The left mouse button on the map of the editor: select, move and connect, or paint and place with a brush. Places
// are pixels of the level. A drag is one step for undo.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "editor/inspector.h"
#include "editor/level_document.h"
#include "editor/map_marks.h"

namespace gruntz {

// What the open tab puts into the level. Neither of the two: select, move and connect.
struct Brush {
    std::optional<int32_t> tile;
    std::optional<WwdObject> object;
};

class MapMouse {
public:
    MapMouse(LevelDocument& document, Selection& selection) : document_(document), selection_(selection) {}

    // Each one says what happened, "" when there is nothing to tell.
    std::string press(int x, int y, bool shift, const Brush& brush);
    std::string move(int x, int y);
    std::string place(const WwdObject& object, int x, int y);
    std::string release();
    // Ends a drag without what release would do.
    void stop();
    bool dragging() const { return dragging_; }

    void select_tile(int x, int y);
    // The nearest object, on the same place again the next one below it. Without an object: the tile.
    void select_at(int x, int y);

    // Where a dragged object would stand, or what a dragged rectangle covers.
    std::optional<MarkedArea> preview() const;

private:
    enum class Kind { Paint, Fill, Object };
    struct Drag {
        Kind kind = Kind::Paint;
        int from_x = 0, from_y = 0, x = 0, y = 0;
        size_t first_step = 0;
        int32_t tile = 0;
        bool select_next = false;  // a click without moving goes on to the object below
    };
    std::vector<ObjectKey> objects_at(int x, int y) const;
    std::string press_object(int x, int y);
    std::string connect(int x, int y);
    std::string drop_object();
    std::string fill();
    bool moved() const;
    // The dragged object at its new place.
    std::optional<WwdObject> dragged() const;

    LevelDocument& document_;
    Selection& selection_;
    Drag drag_;
    bool dragging_ = false;
    size_t next_place_ = 0;  // which of the tiles an object names is set next
    std::optional<ObjectKey> placed_for_;
};

}  // namespace gruntz
