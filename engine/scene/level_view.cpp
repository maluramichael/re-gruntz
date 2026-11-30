#include "scene/level_view.h"

#include <algorithm>
#include <cstdio>
#include <string>

#include "assets/rez_archive.h"
#include "gfx/surface.h"

namespace gruntz {

LevelView::LevelView(SpriteCache& sprites, const WwdLevel& level) : grunts_(sprites) {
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
            const std::vector<ObjectVisual> visuals = describe_object(level, o);
            if (visuals.empty()) {
                ++hidden_objects_;
                continue;
            }
            bool any = false;
            for (const ObjectVisual& v : visuals) {
                Placed p;
                p.x = o.x;
                p.y = o.y;
                p.mirror = (o.draw_flags & WwdObject::kMirror) != 0;
                p.layer = v.layer;
                p.order = v.layer == DrawLayer::Floor ? v.floor_order : o.z;
                p.mode = v.mode;
                const Sprite* first = nullptr;
                if (v.animated) {
                    p.clip = sprites.clip(v.images, v.ani, v.color);
                    if (p.clip && !p.clip->first()) p.clip = nullptr;
                    if (p.clip) {
                        first = p.clip->first();
                        ++animated_;
                    } else {
                        // Keine ANI oder kein sichtbares Bild: Standbild des Objekts. Fall im Archiv: STATICHAZARDIDLE.ANI
                        // in AREA4/AREA8 besteht nur aus der Endmarke (Bild 0). Dizgruntled zeigt dann nichts, hier steht
                        // die Falle sichtbar still (vermutet: WAP behält bei Bild 0 das bisherige Objektbild).
                        ++animation_fallbacks_;
                    }
                }
                if (!p.clip) {
                    const std::string still_set = v.animated ? level.resolve_image_set(o.image_set) : v.images;
                    if (!still_set.empty() && !is_editor_only_image(still_set))
                        p.still = sprites.frame(still_set, v.still_frame, v.color);
                    first = p.still;
                }
                if (!first) continue;
                // Zusatzbilder (Warlord auf dem Fort, Glitzern über dem Pickup) liegen direkt über dem Hauptbild:
                // gleicher Sortierschlüssel, Reihenfolge über seq (Dizgruntled FortView.ts: zIndexOffset +1000).
                if (any) {
                    p.layer = objects_.back().layer;
                    p.order = objects_.back().order;
                    p.sort_y = objects_.back().sort_y;
                } else {
                    p.sort_y = sprite_bottom(*first, p.y);
                }
                p.seq = int(objects_.size());
                objects_.push_back(p);
                any = true;
            }
            if (!any) ++unresolved_objects_;
        }
    }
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

void LevelView::draw(Surface& target, int cam_x, int cam_y, int32_t time_ms, const std::vector<GruntPose>& grunts) {
    for (const PlaneView& pv : planes_) draw_plane(target, pv, cam_x, cam_y);

    items_.clear();
    for (const Placed& o : objects_) {
        const Sprite* s = o.clip ? o.clip->at(time_ms, o.mode) : o.still;
        if (!s) continue;
        DrawItem d{s, o.x, o.y, o.mirror, o.layer, o.order, o.sort_y, o.seq};
        if (draw_item_visible(d, target, cam_x, cam_y)) items_.push_back(d);
    }
    int seq = int(objects_.size());
    for (const GruntPose& g : grunts) {
        const size_t before = items_.size();
        grunts_.collect(g, time_ms, items_, seq);
        // Unsichtbare Teile gleich wieder entfernen (Sortierung bleibt klein).
        items_.erase(std::remove_if(items_.begin() + std::ptrdiff_t(before), items_.end(),
                                    [&](const DrawItem& d) { return !draw_item_visible(d, target, cam_x, cam_y); }),
                     items_.end());
    }
    sort_draw_items(items_);
    for (const DrawItem& d : items_) target.blit_anchored(*d.sprite, d.x - cam_x, d.y - cam_y, d.mirror);
}

}  // namespace gruntz
