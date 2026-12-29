#pragma once
// PNG pictures of mods (docs/modding.md). The game itself has none. Read is what paint programs write: 8 bits per
// channel, grey, colour or palette, with or without alpha, not interlaced. Format: W3C PNG specification.
#include <cstdint>
#include <vector>

#include "core/bytes.h"

namespace gruntz {

struct PngImage {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;  // 4 bytes per pixel, rows from the top
};

bool is_png(ByteView data);
// Throws with the reason when the picture is broken or of a kind that is not read.
PngImage decode_png(ByteView data);

}  // namespace gruntz
