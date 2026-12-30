#pragma once
// Puts the game's picture on a device context with GDI (every XP has it), with the performance display of anvil on top.
#include "platform/win_types.h"

namespace re::perf {
struct Image;
}  // namespace re::perf

namespace gruntz {

class Surface;

// s stretched to dest (may reach beyond the window). overlay (nullptr: none) is in the coordinates of dc.
void gdi_blit(HDC dc, const Surface& s, const RECT& dest, const re::perf::Image* overlay);

}  // namespace gruntz
