#include "scene/level_view.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "assets/rez_archive.h"
#include "gfx/surface.h"

namespace gruntz {

bool is_editor_only_image(const std::string& image_set_path) {
    return image_set_path.compare(0, 25, "GAME/IMAGEZ/WAPWORLDONLY/") == 0 || image_set_path == "GAME/IMAGEZ/WAPWORLDONLY";
}

LevelView::LevelView(SpriteCache& sprites, const WwdLevel& level) {
    const std::string tile_root = normalize_rez_path(level.tile_directory);
    for (const WwdPlane& plane : level.planes) {
        PlaneView pv;
        pv.plane = &plane;
        const std::string set = plane.image_sets.empty() ? std::string("ACTION") : plane.image_sets.front();
        int32_t max_tile = -1;
        for (int32_t t : plane.tiles) max_tile = (std::max)(max_tile, t);
        pv.tile_sprites.assign(size_t(max_tile + 1), nullptr);
        std::vector<bool> seen(pv.tile_sprites.size(), false);
        for (int32_t t : plane.tiles) {
            if (t < 0 || seen[size_t(t)]) continue;
            seen[size_t(t)] = true;
            // Kacheldateien heißen nach ihrer Nummer, mindestens dreistellig ("001.PID", "323.PID"; belegt in AREA1..8).
            char name[24];
            std::snprintf(name, sizeof(name), "/%03d.PID", t);
            pv.tile_sprites[size_t(t)] = sprites.image(tile_root + "/" + set + name);
            if (!pv.tile_sprites[size_t(t)]) ++missing_tiles_;
        }
        planes_.push_back(std::move(pv));

        if (&plane != &level.main_plane()) continue;
        width_ = plane.tiles_x * plane.tile_width;
        height_ = plane.tiles_y * plane.tile_height;
        for (const WwdObject& o : plane.objects) {
            if (o.image_set.empty() || (o.draw_flags & WwdObject::kNoDraw)) {
                ++hidden_objects_;
                continue;
            }
            const std::string set_path = level.resolve_image_set(o.image_set);
            if (is_editor_only_image(set_path)) {
                ++hidden_objects_;
                continue;
            }
            const Sprite* s = set_path.empty() ? nullptr : sprites.frame(set_path, o.i);
            if (!s) {
                ++unresolved_objects_;
                continue;
            }
            objects_.push_back({s, o.x, o.y, o.z, (o.draw_flags & WwdObject::kMirror) != 0});
        }
    }
    std::stable_sort(objects_.begin(), objects_.end(), [](const Placed& a, const Placed& b) {
        return a.z != b.z ? a.z < b.z : a.y < b.y;
    });
}

void LevelView::draw_plane(Surface& target, const PlaneView& pv, int cam_x, int cam_y) const {
    const WwdPlane& p = *pv.plane;
    if ((p.flags & WwdPlane::kNoDraw) || p.tile_width <= 0 || p.tile_height <= 0 || p.tiles_x <= 0 || p.tiles_y <= 0) return;
    // Parallaxe: die Ebene bewegt sich mit move_percent der Kamera (100 = wie die Hauptebene).
    const int px = cam_x * p.move_percent_x / 100;
    const int py = cam_y * p.move_percent_y / 100;
    const bool wrap_x = (p.flags & WwdPlane::kWrapX) != 0, wrap_y = (p.flags & WwdPlane::kWrapY) != 0;
    const int tw = p.tile_width, th = p.tile_height;
    auto floor_div = [](int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); };
    const int tx0 = floor_div(px, tw), ty0 = floor_div(py, th);
    const int tx1 = floor_div(px + target.width() - 1, tw), ty1 = floor_div(py + target.height() - 1, th);
    for (int ty = ty0; ty <= ty1; ++ty) {
        int my = ty;
        if (wrap_y) my = ((ty % p.tiles_y) + p.tiles_y) % p.tiles_y;
        else if (ty < 0 || ty >= p.tiles_y) continue;
        for (int tx = tx0; tx <= tx1; ++tx) {
            int mx = tx;
            if (wrap_x) mx = ((tx % p.tiles_x) + p.tiles_x) % p.tiles_x;
            else if (tx < 0 || tx >= p.tiles_x) continue;
            const int32_t t = p.tile(mx, my);
            if (t < 0 || size_t(t) >= pv.tile_sprites.size() || !pv.tile_sprites[size_t(t)]) continue;
            target.blit(*pv.tile_sprites[size_t(t)], tx * tw - px, ty * th - py);
        }
    }
}

void LevelView::draw(Surface& target, int cam_x, int cam_y) const {
    for (const PlaneView& pv : planes_) draw_plane(target, pv, cam_x, cam_y);
    for (const Placed& o : objects_) {
        const Sprite& s = *o.sprite;
        const int x = o.x - cam_x, y = o.y - cam_y;
        if (x + s.width + std::abs(s.offset_x) < 0 || y + s.height + std::abs(s.offset_y) < 0) continue;
        if (x - s.width - std::abs(s.offset_x) > target.width() || y - s.height - std::abs(s.offset_y) > target.height()) continue;
        target.blit_anchored(s, x, y, o.mirror);
    }
}

}  // namespace gruntz
