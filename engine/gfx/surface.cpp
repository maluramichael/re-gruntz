#include "gfx/surface.h"

#include <algorithm>
#include <stdexcept>

#include "assets/image.h"
#include "core/file.h"

namespace gruntz {

Sprite Sprite::from_pid(const PidImage& img, const Palette* fallback, const uint8_t* remap) {
    const Palette* pal = img.has_palette ? &img.palette : fallback;
    Sprite s;
    s.width = img.width;
    s.height = img.height;
    s.offset_x = img.offset_x;
    s.offset_y = img.offset_y;
    s.opaque = img.opaque;
    s.pixels.resize(img.pixels.size());
    for (size_t i = 0; i < img.pixels.size(); ++i) {
        const uint8_t index = remap ? remap[img.pixels[i]] : img.pixels[i];
        if (pal) {
            const Rgb& c = pal->colors[index];
            s.pixels[i] = rgb(c.r, c.g, c.b);
        } else {
            s.pixels[i] = rgb(index, index, index);  // ohne Palette als Graustufe, damit es auffällt
        }
    }
    return s;
}

Sprite Sprite::from_light(const PidImage& img, uint32_t color) {
    Sprite s;
    s.width = img.width;
    s.height = img.height;
    s.offset_x = img.offset_x;
    s.offset_y = img.offset_y;
    s.pixels.assign(img.pixels.size(), color);
    s.alpha.resize(img.pixels.size());
    s.opaque.resize(img.pixels.size());
    for (size_t i = 0; i < img.pixels.size(); ++i) {
        const bool on = img.opaque.empty() || img.opaque[i];
        s.alpha[i] = on ? img.pixels[i] : 0;
        s.opaque[i] = s.alpha[i] != 0;
    }
    return s;
}

Surface::Surface(int width, int height) : width_(width), height_(height), pixels_(size_t(width) * size_t(height)) {
    if (width <= 0 || height <= 0) throw std::invalid_argument("Surface: Größe muss positiv sein");
}

void Surface::clear(uint32_t color) { std::fill(pixels_.begin(), pixels_.end(), color); }

void Surface::fill_rect(int x, int y, int w, int h, uint32_t color) {
    const int x0 = (std::max)(x, 0), y0 = (std::max)(y, 0);
    const int x1 = (std::min)(x + w, width_), y1 = (std::min)(y + h, height_);
    for (int yy = y0; yy < y1; ++yy) std::fill(&pixels_[size_t(yy) * width_ + x0], &pixels_[size_t(yy) * width_ + x1], color);
}

void Surface::blit(const Sprite& s, int x, int y, bool mirror) {
    const int x0 = (std::max)(x, 0), y0 = (std::max)(y, 0);
    const int x1 = (std::min)(x + s.width, width_), y1 = (std::min)(y + s.height, height_);
    for (int yy = y0; yy < y1; ++yy) {
        const size_t src_row = size_t(yy - y) * size_t(s.width);
        uint32_t* dst = &pixels_[size_t(yy) * width_];
        for (int xx = x0; xx < x1; ++xx) {
            const int sx = mirror ? s.width - 1 - (xx - x) : xx - x;
            const size_t i = src_row + size_t(sx);
            if (!s.opaque[i]) continue;
            if (s.alpha.empty()) {
                dst[xx] = s.pixels[i];
                continue;
            }
            const uint32_t a = s.alpha[i], na = 255 - a, src = s.pixels[i], d = dst[xx];
            dst[xx] = ((((src >> 16) & 0xff) * a + ((d >> 16) & 0xff) * na) / 255 << 16) |
                      ((((src >> 8) & 0xff) * a + ((d >> 8) & 0xff) * na) / 255 << 8) |
                      (((src & 0xff) * a + (d & 0xff) * na) / 255);
        }
    }
}

void Surface::blit_anchored(const Sprite& s, int ax, int ay, bool mirror) {
    const int ox = mirror ? -s.offset_x : s.offset_x;
    blit(s, ax + ox - s.width / 2, ay + s.offset_y - s.height / 2, mirror);
}

void Surface::save_bmp(const std::string& path) const {
    const uint32_t row = uint32_t((width_ * 3 + 3) & ~3);
    const uint32_t image_size = row * uint32_t(height_);
    std::vector<uint8_t> out(54 + image_size, 0);
    auto put32 = [&](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i) out[at + i] = uint8_t(v >> (8 * i));
    };
    out[0] = 'B';
    out[1] = 'M';
    put32(2, uint32_t(out.size()));
    put32(10, 54);
    put32(14, 40);
    put32(18, uint32_t(width_));
    put32(22, uint32_t(height_));
    out[26] = 1;
    out[28] = 24;
    put32(34, image_size);
    for (int y = 0; y < height_; ++y) {
        uint8_t* dst = &out[54 + size_t(height_ - 1 - y) * row];
        for (int x = 0; x < width_; ++x) {
            const uint32_t c = pixels_[size_t(y) * width_ + x];
            dst[x * 3 + 0] = uint8_t(c);
            dst[x * 3 + 1] = uint8_t(c >> 8);
            dst[x * 3 + 2] = uint8_t(c >> 16);
        }
    }
    write_file(path, out);
}

}  // namespace gruntz
