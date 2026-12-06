// Teamfarben der Übersichtskarte, an Aufnahmen des Originals gemessen (siehe minimap_colors.h).
#include "flow/minimap_colors.h"

namespace gruntz {
namespace {

struct Team {
    const char* name;
    uint32_t normal, bright;
};
const Team kTeams[] = {
    {"ORANGE", 0xC06000, 0xFF8000},  {"GREEN", 0x00C000, 0x00FF00},    {"BLUE", 0x0000C0, 0x0000FF},
    {"RED", 0xC00000, 0xFF0000},     {"PURPLE", 0x600060, 0x800080},   {"YELLOW", 0xC0C000, 0xFFFF00},
    {"HOTPINK", 0xC00060, 0xFF0080}, {"BLACK", 0x202020, 0x404040},    {"DKBLUE", 0x000060, 0x000080},
    {"DKGREEN", 0x006000, 0x008000}, {"TURQ", 0x006060, 0x008080},     {"DKRED", 0x600000, 0x800000},
    {"PINK", 0xC000C0, 0xFF00FF},    {"DKYELLOW", 0x606000, 0x808000}, {"GREY", 0x606060, 0x808080},
    {"CYAN", 0x00C0C0, 0x00FFFF},    {"WHITE", 0xC0C0C0, 0xFFFFFF},
};

}  // namespace

uint32_t minimap_grunt_color(const std::string& team_color, bool bright) {
    for (const Team& t : kTeams)
        if (team_color == t.name) return bright ? t.bright : t.normal;
    return bright ? kTeams[0].bright : kTeams[0].normal;
}

}  // namespace gruntz
