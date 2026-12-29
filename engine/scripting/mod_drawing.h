#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace gruntz {

class BitmapFont;
class LevelPlay;
class Surface;

namespace scripting {

// Something a mod shows over the play field (the ui functions of docs/modding.md).
struct ModDrawing {
    enum class Kind : uint8_t { Text, Rect, GruntText, GruntBar };
    Kind kind = Kind::Text;
    int32_t grunt_id = 0;  // GruntText and GruntBar go with this grunt
    int x = 0, y = 0;      // Text and Rect: pixels from the upper left corner of the play field
    int w = 0, h = 0;      // Rect: size; GruntBar: value w of h
    uint32_t color = 0;    // 0xRRGGBB
    std::string text;      // Windows-1252
};

// font may be nullptr, then no text is shown.
void draw_mod_drawings(const std::vector<ModDrawing>& drawings, const LevelPlay& level, const BitmapFont* font,
                       Surface& target);

}  // namespace scripting
}  // namespace gruntz
