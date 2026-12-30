#include "flow/level_play.h"

#include <algorithm>

#include "assets/exe_minimap.h"
#include "core/log.h"
#include "flow/minimap_colors.h"
#include "gfx/surface.h"

namespace gruntz {

bool LevelPlay::minimap_rect(MinimapRect& m) const {
    // Rechteck des Originals (FUN_004a3810 und seine Aufrufer): x 500 bis 620 bei 640 Breite, y 5 bis 125. Ganze Pixel
    // je Kachel, höchstens 3, darin mittig. Karten über 121 Kacheln (gibt es nicht) würden verkleinert.
    if (!bar_shown() || bar_->tab() == SideBar::Tab::Game) return false;
    constexpr int kBox = 121, kBoxX = 20, kBoxY = 5;
    const int tw = level_.main_plane().tiles_x, th = level_.main_plane().tiles_y;
    if (tw <= 0 || th <= 0) return false;
    const int whole = (std::min)(3, (std::min)(kBox / tw, kBox / th));
    m.scale = whole >= 1 ? double(whole) : (std::min)(double(kBox) / tw, double(kBox) / th);
    m.w = int(tw * m.scale);
    m.h = int(th * m.scale);
    m.x = bar_x() + kBoxX + kBox / 2 - m.w / 2;
    m.y = kBoxY + kBox / 2 - m.h / 2;
    return true;
}

void LevelPlay::draw_minimap(Surface& target) {
    // Übersichtskarte (Karte 3465): jede Kachel in der festen Farbe ihres Gebiets, gelesen an bekannten Stellen der
    // Gruntz.exe 1.01 (assets/exe_minimap.h, Karte 3493), sonst in der mittleren Farbe ihres Bilds.
    // Gruntz als Kachel in der Teamfarbe, weißer Rahmen um die sichtbaren Kacheln.
    MinimapRect m;
    if (!minimap_rect(m)) return;
    const double s = m.scale;
    const int mw = m.w, mh = m.h, ox = m.x, oy = m.y;
    const int tw = level_.main_plane().tiles_x, th = level_.main_plane().tiles_y;
    uint32_t* px = target.pixels();
    const int W = target.width(), H = target.height();
    if (!minimap_palette_) {
        load_texts();  // liest auch die Exe
        minimap_palette_ = exe_minimap_colors(exe_, area_);
        if (minimap_palette_->empty())
            log_line("Übersichtskarte: keine Farben aus Gruntz.exe 1.01, mittlere Kachelfarbe");
    }
    const std::vector<uint32_t>& palette = *minimap_palette_;
    for (int y = 0; y < mh; ++y) {
        const int ty = int(y / s);
        for (int x = 0; x < mw; ++x) {
            const int sx = ox + x, sy = oy + y;
            if (sx < 0 || sy < 0 || sx >= W || sy >= H) continue;
            const int32_t t = view_->tile(int(x / s), ty);
            px[sy * W + sx] = palette.empty()                        ? view_->tile_color(t)
                              : t >= 0 && size_t(t) < palette.size() ? palette[size_t(t)]
                                                                     : 0;
        }
    }
    const int cell = (std::max)(1, int(s));
    auto tile_box = [&](int tx, int ty, uint32_t c) {
        if (tx >= 0 && ty >= 0 && tx < tw && ty < th)
            target.fill_rect(ox + int(tx * s), oy + int(ty * s), cell, cell, c);
    };
    // Die Fläche 3 x 3 unter dem Fort bleibt im Original schwarz (an Level 1 gesehen).
    for (const TilePos& f : forts_)
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) tile_box(f.x + dx, f.y + dy, rgb(0, 0, 0));
    const std::vector<int32_t> sel = game_.selection();
    for (const GruntPose& p : poses_) {
        GruntInfo g;
        if (game_.grunt(p.id, g) && g.alive)
            tile_box(g.tile.x, g.tile.y,
                     minimap_grunt_color(p.color, std::find(sel.begin(), sel.end(), p.id) != sel.end()));
    }
    // Rahmen um alle angeschnittenen Kacheln, auf die Karte begrenzt.
    const int left_tile = (std::max)(0, cam_x() / Game::kTileSize), top_tile = (std::max)(0, cam_y() / Game::kTileSize);
    const int right_tile = (std::min)(tw - 1, (cam_x() + play_w() - 1) / Game::kTileSize);
    const int bottom_tile = (std::min)(th - 1, (cam_y() + view_h_ - 1) / Game::kTileSize);
    const int rx = ox + int(left_tile * s), ry = oy + int(top_tile * s);
    const int rw = (std::max)(2, ox + int(right_tile * s) + cell - rx),
              rh = (std::max)(2, oy + int(bottom_tile * s) + cell - ry);
    const uint32_t white = rgb(255, 255, 255);
    target.fill_rect(rx, ry, rw, 1, white);
    target.fill_rect(rx, ry + rh - 1, rw, 1, white);
    target.fill_rect(rx, ry, 1, rh, white);
    target.fill_rect(rx + rw - 1, ry, 1, rh, white);
}

}  // namespace gruntz

