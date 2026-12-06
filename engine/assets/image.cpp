#include "assets/image.h"

#include <stdexcept>

namespace gruntz {
namespace {
constexpr size_t kPaletteBytes = 768;
constexpr size_t kPidHeaderSize = 32;
constexpr int kMaxImageSide = 4096;
}  // namespace

bool is_color_key(const Rgb& c) {
    return (c.r == 255 && c.g == 0 && c.b == 132) || (c.r == 252 && c.g == 2 && c.b == 132);
}

Palette Palette::decode(ByteView data) {
    if (data.size < kPaletteBytes) throw std::runtime_error("Palette kürzer als 768 Byte");
    Palette p;
    for (size_t i = 0; i < 256; ++i) p.colors[i] = Rgb{data.data[i * 3], data.data[i * 3 + 1], data.data[i * 3 + 2]};
    return p;
}

PidImage PidImage::decode(ByteView data) {
    ByteReader r(data);
    PidImage img;
    r.u32();  // immer 10
    img.flags = r.u32();
    img.width = r.i32();
    img.height = r.i32();
    img.offset_x = r.i32();
    img.offset_y = r.i32();
    if (img.width < 0 || img.height < 0 || img.width > kMaxImageSide || img.height > kMaxImageSide)
        throw std::runtime_error("PID: unplausible Bildgröße");

    size_t end = data.size;
    if (img.flags & kEmbeddedPalette) {
        if (data.size < kPidHeaderSize + kPaletteBytes)
            throw std::runtime_error("PID: zu kurz für eingebettete Palette");
        end = data.size - kPaletteBytes;
        img.palette = Palette::decode(data.from(end));
        img.has_palette = true;
    }
    const ByteView px = data.sub(kPidHeaderSize, end - kPidHeaderSize);
    const size_t count = size_t(img.width) * size_t(img.height);
    img.pixels.assign(count, 0);
    img.opaque.assign(count, 0);

    size_t pos = 0, i = 0;
    auto next = [&]() -> uint8_t {
        if (pos >= px.size) throw std::runtime_error("PID: Pixeldaten zu kurz");
        return px.data[pos++];
    };
    if (img.flags & kRle) {
        while (i < count) {
            const uint8_t b = next();
            if (b > 128) {
                i += b - 128;  // übersprungen = durchsichtig
            } else {
                for (int n = 0; n < b && i < count; ++n, ++i) {
                    img.pixels[i] = next();
                    img.opaque[i] = 1;
                }
            }
        }
    } else {
        while (i < count) {
            uint8_t b = next();
            int run = 1;
            if (b > 192) {
                run = b - 192;
                b = next();
            }
            for (int n = 0; n < run && i < count; ++n, ++i) {
                img.pixels[i] = b;
                img.opaque[i] = 1;
            }
        }
    }
    // Schlüsselfarbe Magenta ist durchsichtig, an welchem Index sie auch steht (Bäume in AREA1: Flags 129, Index 0
    // schwarz; Dizgruntled getImageRez.ts behandelt ff0084 und fc0284 genauso).
    if (img.has_palette) {
        bool key[256] = {};
        for (int c = 0; c < 256; ++c) key[c] = is_color_key(img.palette.colors[size_t(c)]);
        for (size_t k = 0; k < count; ++k)
            if (key[img.pixels[k]]) img.opaque[k] = 0;
    }
    return img;
}

}  // namespace gruntz
