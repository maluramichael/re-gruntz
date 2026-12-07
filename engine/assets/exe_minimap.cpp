#include "assets/exe_minimap.h"

#include <iterator>

namespace gruntz {

namespace {

constexpr int kTiles = 500;  // Größe der Farbtabelle des Originals

struct CodeRange {
    uint32_t at, size;
};
struct ColorAt {
    uint32_t red, green, blue;  // Dateistellen
};
struct TileSpan {
    uint16_t first, last, color;
};
struct AreaTable {
    const ColorAt* colors;
    const TileSpan* spans;
    size_t span_count;
};

#include "assets/exe_minimap_table.inc"

// Alle Stellen der Tabelle liegen in diesen Bereichen: stimmt der Prüfwert, passen auch die Stellen.
bool is_expected_build(const std::vector<uint8_t>& exe) {
    uint64_t hash = 0xCBF29CE484222325ULL;  // FNV-1a
    for (const CodeRange& r : kCode) {
        if (exe.size() < size_t(r.at) + r.size) return false;
        for (size_t i = r.at; i < size_t(r.at) + r.size; ++i) hash = (hash ^ exe[i]) * 0x100000001B3ULL;
    }
    return hash == kCodeHash;
}

}  // namespace

std::vector<uint32_t> exe_minimap_colors(const std::vector<uint8_t>& exe, int area) {
    if (area < 1 || area > 8 || !is_expected_build(exe)) return std::vector<uint32_t>();
    const AreaTable& table = kAreas[area - 1];
    std::vector<uint32_t> colors(kTiles, 0);
    for (size_t i = 0; i < table.span_count; ++i) {
        const TileSpan& span = table.spans[i];
        const ColorAt& c = table.colors[span.color];
        const uint32_t rgb = uint32_t(exe[c.red]) << 16 | uint32_t(exe[c.green]) << 8 | exe[c.blue];
        for (int t = span.first; t <= span.last; ++t) colors[size_t(t)] = rgb;
    }
    return colors;
}

}  // namespace gruntz
