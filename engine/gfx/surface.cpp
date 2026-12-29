#include "gfx/surface.h"

#include <algorithm>
#include <array>
#include <stdexcept>

#include "assets/image.h"
#include "assets/png.h"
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

Sprite Sprite::from_brighten(const PidImage& img) {
    Sprite s = from_light(img, 0);
    s.brighten = true;
    // Auch Index 0 zählt (er rundet den Grund), durchsichtig sind nur die übersprungenen Pixel.
    for (size_t i = 0; i < img.pixels.size(); ++i) s.opaque[i] = img.opaque.empty() || img.opaque[i];
    return s;
}

Sprite Sprite::from_darken(const PidImage& img) {
    Sprite s = from_brighten(img);
    s.brighten = false;
    s.darken = true;
    return s;
}

Sprite Sprite::from_png(const PngImage& img, int offset_x, int offset_y) {
    Sprite s;
    s.width = img.width;
    s.height = img.height;
    s.offset_x = offset_x;
    s.offset_y = offset_y;
    const size_t count = img.rgba.size() / 4;
    s.pixels.resize(count);
    s.opaque.resize(count);
    s.alpha.resize(count);
    bool soft = false;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* const p = &img.rgba[i * 4];
        s.pixels[i] = rgb(p[0], p[1], p[2]);
        s.opaque[i] = p[3] > 0 ? 1 : 0;
        s.alpha[i] = p[3];
        soft = soft || (p[3] > 0 && p[3] < 255);
    }
    if (!soft) s.alpha.clear();
    return s;
}

void Sprite::fade(int percent) {
    if (percent >= 100) return;
    if (alpha.empty()) {
        alpha.resize(opaque.size());
        for (size_t i = 0; i < alpha.size(); ++i) alpha[i] = opaque[i] ? 255 : 0;
    }
    for (uint8_t& a : alpha) a = uint8_t(a * percent / 100);
}

namespace {
// Gruntz.exe: Grund je Farbanteil auf 4 Bit, davon (15 - Stufe) / 15, dazu Stufe * 32 / 15 (Farbe 0x202020).
uint32_t darkened(uint32_t c, uint32_t level) {
    uint32_t out = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        const uint32_t step = ((c >> shift) & 0xff) >> 4;
        out |= (step * (15 - level) / 15 * 16 + level * 32 / 15) << shift;
    }
    return out;
}

// Gruntz.exe: Grund je Farbanteil auf 4 Bit (Mitte des Schritts), mal 1 + 2 * (16 * Stufe) / 255, höchstens 255.
uint32_t brightened(uint32_t c, uint32_t level) {
    uint32_t out = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        const uint32_t step = ((c >> shift) & 0xf0) | 8;
        out |= (std::min)(255u, step * (255 + 32 * level) / 255) << shift;
    }
    return out;
}

// Where a pixel falls between the cells of the small grid, along one axis.
struct GridSample {
    int first, second;
    float weight;
};

GridSample grid_sample(int pixel, int size, int cells) {
    const float f = (std::max)(0.0f, (float(pixel) + 0.5f) * float(cells) / float(size) - 0.5f);
    const int first = (std::min)(cells - 1, int(f));
    return {first, (std::min)(cells - 1, first + 1), f - float(first)};
}
}  // namespace

Surface::Surface(int width, int height) : width_(width), height_(height), pixels_(size_t(width) * size_t(height)) {
    if (width <= 0 || height <= 0) throw std::invalid_argument("Surface: Größe muss positiv sein");
}

void Surface::clear(uint32_t color) {
    std::fill(pixels_.begin(), pixels_.end(), color);
}

void Surface::fill_rect(int x, int y, int w, int h, uint32_t color) {
    const int x0 = (std::max)(x, 0), y0 = (std::max)(y, 0);
    const int x1 = (std::min)(x + w, width_), y1 = (std::min)(y + h, height_);
    for (int yy = y0; yy < y1; ++yy)
        std::fill(&pixels_[size_t(yy) * width_ + x0], &pixels_[size_t(yy) * width_ + x1], color);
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
            if (s.brighten) {
                dst[xx] = brightened(dst[xx], s.alpha[i] / 16u);
                continue;
            }
            if (s.darken) {
                dst[xx] = darkened(dst[xx], s.alpha[i] / 16u);
                continue;
            }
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

void Surface::fill_backdrop(int rx, int ry, int rw, int rh) {
    // Inhalt auf 32x24 mitteln (Kästchen), dann bilinear über das ganze Bild ziehen, halb so hell.
    const int gw = 32, gh = 24;
    const int x0 = (std::max)(0, rx), y0 = (std::max)(0, ry);
    const int x1 = (std::min)(width_, rx + rw), y1 = (std::min)(height_, ry + rh);
    if (x1 <= x0 || y1 <= y0 || (x0 == 0 && y0 == 0 && x1 == width_ && y1 == height_)) return;
    std::vector<std::array<float, 3>> grid(size_t(gw * gh));  // blue, green, red
    for (int gy = 0; gy < gh; ++gy)
        for (int gx = 0; gx < gw; ++gx) {
            const int ax = x0 + (x1 - x0) * gx / gw, bx = (std::max)(ax + 1, x0 + (x1 - x0) * (gx + 1) / gw);
            const int ay = y0 + (y1 - y0) * gy / gh, by = (std::max)(ay + 1, y0 + (y1 - y0) * (gy + 1) / gh);
            unsigned long long r = 0, g = 0, b = 0, n = 0;
            for (int y = ay; y < by; ++y)
                for (int x = ax; x < bx; ++x) {
                    const uint32_t c = pixels_[size_t(y) * width_ + x];
                    r += (c >> 16) & 0xff;
                    g += (c >> 8) & 0xff;
                    b += c & 0xff;
                    ++n;
                }
            // Whole numbers, cut off, not rounded.
            const uint8_t blue = uint8_t(b / n / 2), green = uint8_t(g / n / 2), red = uint8_t(r / n / 2);
            grid[size_t(gy * gw + gx)] = {float(blue), float(green), float(red)};
        }
    // This runs for every menu frame in a wide window: the columns are worked out once, and the channels go through
    // int, because float to uint32_t is a slow library call on 32 bit x86.
    std::vector<GridSample> columns;
    columns.reserve(size_t(width_));
    for (int x = 0; x < width_; ++x) columns.push_back(grid_sample(x, width_, gw));
    for (int y = 0; y < height_; ++y) {
        const bool inside_row = y >= y0 && y < y1;
        const GridSample row = grid_sample(y, height_, gh);
        for (int x = 0; x < width_; ++x) {
            if (inside_row && x >= x0 && x < x1) {
                x = x1 - 1;  // Inhalt bleibt
                continue;
            }
            const GridSample& col = columns[size_t(x)];
            const auto& a = grid[size_t(row.first * gw + col.first)];
            const auto& b = grid[size_t(row.first * gw + col.second)];
            const auto& c = grid[size_t(row.second * gw + col.first)];
            const auto& d = grid[size_t(row.second * gw + col.second)];
            uint32_t out = 0;
            for (int i = 0; i < 3; ++i) {
                const float top = a[i] + (b[i] - a[i]) * col.weight;
                const float bottom = c[i] + (d[i] - c[i]) * col.weight;
                out |= uint32_t(int(top + (bottom - top) * row.weight)) << (i * 8);
            }
            pixels_[size_t(y) * width_ + x] = out;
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
