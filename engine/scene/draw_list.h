#pragma once
// Zeichenliste der Szene: Sprites mit Ankerpunkt und Sortierschlüssel, einmal je Bild sortiert und gezeichnet.
#include <algorithm>
#include <cstdlib>
#include <vector>

#include "anim/object_anim.h"
#include "gfx/surface.h"

namespace gruntz {

struct DrawItem {
    const Sprite* sprite = nullptr;
    int x = 0, y = 0;   // Ankerpunkt in Weltpixeln (Mitte des Bilds = Anker + Versatz, Surface::blit_anchored)
    bool mirror = false;
    DrawLayer layer = DrawLayer::Sorted;
    int order = 0;      // Boden: floor_order; sortiert: WWD-z (Grunts 0)
    int sort_y = 0;     // Unterkante des Bilds in Weltpixeln
    int seq = 0;        // Einfügereihenfolge bei Gleichstand (z. B. Warlord nach Fort)
};

// Unterkante eines Sprites, das um (x, y) verankert ist (Dizgruntled draw/SpriteDrawer.ts getZIndex nutzt ebenso die
// Unterkante: rect.bottom + position.y).
inline int sprite_bottom(const Sprite& s, int y) { return y + s.offset_y + s.height - s.height / 2; }

inline void sort_draw_items(std::vector<DrawItem>& items) {
    std::sort(items.begin(), items.end(), [](const DrawItem& a, const DrawItem& b) {
        if (a.layer != b.layer) return a.layer < b.layer;
        if (a.order != b.order) return a.order < b.order;
        if (a.sort_y != b.sort_y) return a.sort_y < b.sort_y;
        return a.seq < b.seq;
    });
}

// Grob sichtbar im Bildausschnitt (Kamera cam_x/cam_y, Größe des Ziels)?
inline bool draw_item_visible(const DrawItem& d, const Surface& target, int cam_x, int cam_y) {
    const Sprite& s = *d.sprite;
    const int x = d.x - cam_x, y = d.y - cam_y;
    const int rx = s.width + std::abs(s.offset_x), ry = s.height + std::abs(s.offset_y);
    return x + rx >= 0 && y + ry >= 0 && x - rx <= target.width() && y - ry <= target.height();
}

}  // namespace gruntz
