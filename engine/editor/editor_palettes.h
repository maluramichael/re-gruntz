#pragma once
// The three palettes of the editor and what each of their pictures stands for.
#include <cstdint>
#include <vector>

#include "assets/world.h"
#include "editor/picture_palette.h"

namespace gruntz {

class SpriteCache;
struct TemplateGroup;

struct TilePalette {
    PicturePalette palette;
    std::vector<int32_t> numbers;  // per item
};
// Every tile that has a picture in the area of the level.
TilePalette make_tile_palette(SpriteCache& sprites, const WwdLevel& level, int width);

struct ObjectPalette {
    PicturePalette palette;
    std::vector<WwdObject> objects;  // per item
};
ObjectPalette make_object_palette(SpriteCache& sprites, const WwdLevel& level, const std::vector<TemplateGroup>& groups,
                                  int width);

}  // namespace gruntz
