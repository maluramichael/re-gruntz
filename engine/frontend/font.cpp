#include "frontend/font.h"

#include <algorithm>
#include <stdexcept>

#include "core/file.h"
#include "gfx/surface.h"
#include "mods/mod_text.h"

namespace gruntz {
namespace {
constexpr uint32_t kMaxGlyphs = 4096;
constexpr uint32_t kMaxSide = 512;

uint32_t blend(uint32_t dst, uint32_t src, unsigned alpha) {
    const unsigned inv = 255 - alpha;
    const unsigned r = (((src >> 16) & 0xff) * alpha + ((dst >> 16) & 0xff) * inv) / 255;
    const unsigned g = (((src >> 8) & 0xff) * alpha + ((dst >> 8) & 0xff) * inv) / 255;
    const unsigned b = ((src & 0xff) * alpha + (dst & 0xff) * inv) / 255;
    return (r << 16) | (g << 8) | b;
}
}  // namespace

BitmapFont BitmapFont::decode(ByteView data) {
    ByteReader r(data);
    const uint32_t count = r.u32();
    if (count == 0 || count > kMaxGlyphs) throw std::runtime_error("FNT: unplausible Zeichenzahl");
    BitmapFont f;
    f.glyphs_.resize(count);
    for (Glyph& g : f.glyphs_) {
        const uint32_t w = r.u32(), h = r.u32();
        if (w > kMaxSide || h > kMaxSide) throw std::runtime_error("FNT: unplausible Zeichengröße");
        g.width = int(w);
        g.height = int(h);
        const size_t n = size_t(w) * size_t(h);
        if (n > r.remaining()) throw std::runtime_error("FNT: Zeichen reicht über das Dateiende");
        g.coverage.resize(n);
        for (size_t i = 0; i < n; ++i) g.coverage[i] = r.u8();
        f.height_ = (std::max)(f.height_, g.height);
    }
    if (r.remaining() != 0) throw std::runtime_error("FNT: Daten hinter dem letzten Zeichen");
    return f;
}

BitmapFont BitmapFont::load(const std::string& path) {
    const std::vector<uint8_t> bytes = read_file(path);
    try {
        return decode(ByteView(bytes.data(), bytes.size()));
    } catch (const std::exception& ex) {
        throw std::runtime_error(path + ": " + ex.what());
    }
}

int BitmapFont::present_glyphs() const {
    int n = 0;
    for (const Glyph& g : glyphs_) n += g.width > 0 && g.height > 0;
    return n;
}

const BitmapFont::Glyph* BitmapFont::glyph(unsigned char c) const {
    if (c >= glyphs_.size()) return nullptr;
    const Glyph& g = glyphs_[c];
    return g.width > 0 && g.height > 0 ? &g : nullptr;
}

std::string BitmapFont::drawable(const std::string& utf8) const {
    std::string text = utf8_to_font_text(utf8);
    for (char& c : text)
        if (static_cast<unsigned char>(c) >= 0x80 && !glyph(static_cast<unsigned char>(c))) c = '?';
    return text;
}

int BitmapFont::text_width(const std::string& text) const {
    const Glyph* space = glyph(' ');
    const int gap = space ? space->width : height_ / 3;
    int w = 0;
    for (char ch : text) {
        const Glyph* g = glyph(static_cast<unsigned char>(ch));
        w += g ? g->width : gap;
    }
    return w;
}

void BitmapFont::draw(Surface& s, int x, int y, const std::string& text, uint32_t color) const {
    const Glyph* space = glyph(' ');
    const int gap = space ? space->width : height_ / 3;
    uint32_t* px = s.pixels();
    for (char ch : text) {
        const Glyph* g = glyph(static_cast<unsigned char>(ch));
        if (!g) {
            x += gap;
            continue;
        }
        const int x0 = (std::max)(x, 0), y0 = (std::max)(y, 0);
        const int x1 = (std::min)(x + g->width, s.width()), y1 = (std::min)(y + g->height, s.height());
        for (int yy = y0; yy < y1; ++yy) {
            const uint8_t* src = &g->coverage[size_t(yy - y) * size_t(g->width)];
            uint32_t* dst = px + size_t(yy) * size_t(s.width());
            for (int xx = x0; xx < x1; ++xx) {
                const unsigned a = src[xx - x];
                if (a == 255)
                    dst[xx] = color;
                else if (a)
                    dst[xx] = blend(dst[xx], color, a);
            }
        }
        x += g->width;
    }
}

void BitmapFont::draw_shadowed(Surface& s, int x, int y, const std::string& text, uint32_t color, int shadow) const {
    if (shadow) draw(s, x + shadow, y + shadow, text, rgb(0, 0, 0));
    draw(s, x, y, text, color);
}

void BitmapFont::draw_centered(Surface& s, int cx, int y, const std::string& text, uint32_t color, int shadow) const {
    draw_shadowed(s, cx - text_width(text) / 2, y, text, color, shadow);
}

void draw_prompt_line(Surface& s, const BitmapFont& f, const std::string& line, int x, int y) {
    f.draw(s, x + 2, y + 3, line, rgb(0, 0, 0));
    f.draw(s, x, y, line, rgb(255, 255, 0));
}

void draw_prompt(Surface& s, const BitmapFont& f, const std::string& text, int x, int y, int w, int h) {
    const std::vector<std::string> lines = wrap_text(f, text, w - 40);
    int top = y + (h - int(lines.size()) * f.height()) / 2;
    for (size_t i = 0; i < lines.size(); ++i) {
        // Umbrochene Zeilen zählen beim Zentrieren ihr Leerzeichen mit (so liegt die erste Zeile im Original).
        const std::string line = i + 1 < lines.size() ? lines[i] + " " : lines[i];
        draw_prompt_line(s, f, line, x + w / 2 - f.text_width(line) / 2, top);
        top += f.height();
    }
}

// Bricht Text an Leerzeichen um, sodass jede Zeile höchstens max_width breit ist.
std::vector<std::string> wrap_text(const BitmapFont& f, const std::string& text, int max_width) {
    std::vector<std::string> lines;
    std::string line, word;
    auto flush_word = [&]() {
        if (word.empty()) return;
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && f.text_width(candidate) > max_width) {
            lines.push_back(line);
            line = word;
        } else {
            line = candidate;
        }
        word.clear();
    };
    for (char c : text) {
        if (c == ' ')
            flush_word();
        else
            word += c;
    }
    flush_word();
    if (!line.empty() || lines.empty()) lines.push_back(line);
    return lines;
}

}  // namespace gruntz
