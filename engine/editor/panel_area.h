#pragma once

namespace gruntz {

// Where the content of the panel is drawn: its upper left corner in the picture and the pixels below it.
struct PanelArea {
    int x = 0, y = 0, height = 0;
};

}  // namespace gruntz
