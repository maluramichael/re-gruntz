#include "anim/team_color.h"

#include <stdexcept>

#include "assets/rez_archive.h"

namespace gruntz {
namespace {

uint32_t pack(const Rgb& c) {
    return (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | c.b;
}
Rgb unpack(uint32_t v) {
    return Rgb{uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)};
}

bool load_palette(const GameData& data, const std::string& name, Palette& out) {
    const RezEntry* e = data.find("GRUNTZ/PALETTEZ/" + name + ".PAL");
    if (!e) return false;
    out = Palette::decode(data.data(*e));
    return true;
}

}  // namespace

TeamColorMap::TeamColorMap(const GameData& data, const std::string& color) : color_(color) {
    if (!load_palette(data, "GREENTOOL", green_tool_))
        throw std::runtime_error("Teamfarbe: GRUNTZ/PALETTEZ/GREENTOOL.PAL fehlt");
    if (!load_palette(data, color + "TOOL", color_tool_))
        throw std::runtime_error("Teamfarbe: GRUNTZ/PALETTEZ/" + color + "TOOL.PAL fehlt");
    has_toy_ = load_palette(data, "GREENTOY", green_toy_) && load_palette(data, color + "TOY", color_toy_);
    for (size_t i = 0; i < 256; ++i)
        if (!(green_tool_.colors[i] == color_tool_.colors[i]))
            tool_map_[pack(green_tool_.colors[i])] = pack(color_tool_.colors[i]);
}

int TeamColorMap::apply(Palette& palette) const {
    int changed = 0;
    if (has_toy_) {
        bool is_toy = true;
        for (size_t i = 0; i < 256 && is_toy; ++i) is_toy = palette.colors[i] == green_toy_.colors[i];
        if (is_toy) {
            for (size_t i = 0; i < 256; ++i)
                if (!(palette.colors[i] == color_toy_.colors[i])) {
                    palette.colors[i] = color_toy_.colors[i];
                    ++changed;
                }
            return changed;
        }
    }
    for (Rgb& c : palette.colors) {
        if (is_color_key(c)) continue;
        auto it = tool_map_.find(pack(c));
        if (it == tool_map_.end()) continue;
        c = unpack(it->second);
        ++changed;
    }
    return changed;
}

}  // namespace gruntz
