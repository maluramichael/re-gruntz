#include "scene/level_view.h"

#include <algorithm>
#include <cstdio>
#include <string>

#include "assets/rez_archive.h"
#include "gfx/surface.h"

namespace gruntz {

namespace {
// Effekte der Spiellogik (Felsbruch, Erde, Brücke, Pyramide) liegen auf dem Boden über BehindCandy (10) und unter
// GruntCreationPoint (50). Eigene Festlegung: die Effekte ersetzen eine Kachel und gehören zum Boden.
constexpr int kEffectFloorOrder = 20;

// Die Exe sucht die Ebene beim Laden unter dem Namen "BACK" (0x55e0c0), die Level schreiben "Back".
bool is_back_plane(const WwdPlane& p) {
    return normalize_rez_path(p.name) == "BACK";
}
}  // namespace

std::string tile_folder(const WwdLevel& level, const WwdPlane& plane) {
    return normalize_rez_path(level.tile_directory) + "/" +
           (plane.image_sets.empty() ? std::string("ACTION") : plane.image_sets.front());
}

std::string tile_file(const std::string& folder, int32_t tile) {
    // Kacheldateien heißen nach ihrer Nummer, mindestens dreistellig ("001.PID", "323.PID"; belegt in AREA1..8).
    char name[24];
    std::snprintf(name, sizeof(name), "/%03d.PID", tile);
    return folder + name;
}

LevelView::LevelView(SpriteCache& sprites, const WwdLevel& level) : sprites_(sprites), grunts_(sprites) {
    for (const WwdPlane& plane : level.planes) {
        PlaneView pv;
        pv.plane = &plane;
        pv.tiles = plane.tiles;
        pv.tile_dir = tile_folder(level, plane);
        int32_t max_tile = -1;
        for (int32_t t : plane.tiles) max_tile = (std::max)(max_tile, t);
        pv.tile_sprites.assign(size_t(max_tile + 1), nullptr);
        pv.tile_loaded.assign(pv.tile_sprites.size(), false);
        for (int32_t t : plane.tiles) {
            if (t < 0 || pv.tile_loaded[size_t(t)]) continue;
            if (!tile_sprite(pv, t)) ++missing_tiles_;
        }
        if (&plane == &level.main_plane()) main_plane_ = planes_.size();
        if (&plane != &level.main_plane() && is_back_plane(plane)) {
            const WwdPlane& m = level.main_plane();
            pv.back = true;
            back_ = BackScroll(level.start_x, level.start_y, m.tiles_x * m.tile_width, m.tiles_y * m.tile_height,
                               plane.tiles_x * plane.tile_width, plane.tiles_y * plane.tile_height);
        }
        planes_.push_back(std::move(pv));

        if (&plane != &level.main_plane()) continue;
        width_ = plane.tiles_x * plane.tile_width;
        height_ = plane.tiles_y * plane.tile_height;
        for (size_t index = 0; index < plane.objects.size(); ++index) {
            const WwdObject& o = plane.objects[index];
            const std::vector<ObjectVisual> visuals = describe_object(level, o);
            if (visuals.empty()) {
                ++hidden_objects_;
                continue;
            }
            bool any = false;
            for (const ObjectVisual& v : visuals) {
                Placed p;
                p.x = o.x + v.dx;
                p.y = o.y + v.dy;
                p.wwd_index = int(index);
                p.mirror = (o.draw_flags & WwdObject::kMirror) != 0;
                p.layer = v.layer;
                p.order = v.layer == DrawLayer::Floor ? v.floor_order : o.z;
                p.mode = v.mode;
                p.images = v.images;
                p.animated = v.animated;
                const Sprite* first = nullptr;
                if (v.animated) {
                    p.clip = sprites.clip(v.images, v.ani, v.color);
                    p.ani = v.ani;
                    if (p.clip && !p.clip->first()) p.clip = nullptr;
                    if (p.clip) {
                        first = p.clip->first();
                        ++animated_;
                    } else {
                        // Keine ANI oder kein sichtbares Bild: Standbild des Objekts. Fall im Archiv:
                        // STATICHAZARDIDLE.ANI in AREA4/AREA8 besteht nur aus der Endmarke (Bild 0). Dizgruntled zeigt
                        // dann nichts, hier steht die Falle sichtbar still (vermutet: WAP behält bei Bild 0 das
                        // bisherige Objektbild).
                        ++animation_fallbacks_;
                    }
                }
                if (!p.clip) {
                    const std::string still_set = v.animated ? level.resolve_image_set(o.image_set) : v.images;
                    p.images = still_set;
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
                    p.sort_y = v.sort_at_anchor ? p.y : sprite_bottom(*first, p.y);
                }
                p.seq = int(objects_.size());
                objects_.push_back(p);
                any = true;
            }
            if (!any) ++unresolved_objects_;
        }
    }
    next_seq_ = int(objects_.size());
}

const Sprite* LevelView::tile_sprite(PlaneView& pv, int32_t t) {
    if (t < 0) return nullptr;
    if (size_t(t) >= pv.tile_sprites.size()) {
        pv.tile_sprites.resize(size_t(t) + 1, nullptr);
        pv.tile_loaded.resize(size_t(t) + 1, false);
    }
    if (!pv.tile_loaded[size_t(t)]) {
        pv.tile_loaded[size_t(t)] = true;
        pv.tile_sprites[size_t(t)] = sprites_.image(tile_file(pv.tile_dir, t));
    }
    return pv.tile_sprites[size_t(t)];
}

void LevelView::set_tile(int tx, int ty, int32_t tile) {
    if (planes_.empty()) return;
    PlaneView& pv = planes_[main_plane_];
    const WwdPlane& p = *pv.plane;
    if (tx < 0 || ty < 0 || tx >= p.tiles_x || ty >= p.tiles_y) return;
    pv.tiles[size_t(ty) * size_t(p.tiles_x) + size_t(tx)] = tile;
    tile_sprite(pv, tile);
}

uint32_t LevelView::tile_color(int32_t t) {
    if (t < 0 || planes_.empty()) return 0;
    if (size_t(t) >= tile_colors_.size()) tile_colors_.resize(size_t(t) + 1, -1);
    if (tile_colors_[size_t(t)] >= 0) return uint32_t(tile_colors_[size_t(t)]);
    uint64_t r = 0, g = 0, b = 0, n = 0;
    if (const Sprite* s = tile_sprite(planes_[main_plane_], t))
        for (size_t i = 0; i < s->pixels.size(); ++i) {
            if (!s->opaque[i]) continue;
            r += (s->pixels[i] >> 16) & 0xFF;
            g += (s->pixels[i] >> 8) & 0xFF;
            b += s->pixels[i] & 0xFF;
            ++n;
        }
    const uint32_t c = n ? uint32_t((r / n) << 16 | (g / n) << 8 | (b / n)) : 0;
    tile_colors_[size_t(t)] = c;
    return c;
}

int32_t LevelView::tile(int tx, int ty) const {
    if (planes_.empty()) return -1;
    const PlaneView& pv = planes_[main_plane_];
    const WwdPlane& p = *pv.plane;
    if (tx < 0 || ty < 0 || tx >= p.tiles_x || ty >= p.tiles_y) return -1;
    return pv.tiles[size_t(ty) * size_t(p.tiles_x) + size_t(tx)];
}

void LevelView::set_object_hidden(int wwd_index, bool hidden) {
    for (Placed& o : objects_)
        if (o.wwd_index == wwd_index && wwd_index >= 0) o.hidden = hidden;
}

void LevelView::set_object_look(int wwd_index, const std::string& images, const std::string& color) {
    for (Placed& o : objects_) {
        if (o.wwd_index != wwd_index || wwd_index < 0) continue;
        const std::string set = images.empty() ? o.images : images;
        if (o.clip) {
            if (const SpriteClip* c = sprites_.clip(set, o.ani, color)) {
                if (c->first()) o.clip = c;
            }
        } else if (const Sprite* s = sprites_.frame(set, 1, color)) {
            o.still = s;
        }
        if (!images.empty()) o.images = images;
        break;  // das Hauptbild; Zusatzbilder (Warlord auf dem Fort) bleiben
    }
}

void LevelView::play_extra(int wwd_index, const std::string& images, const std::string& ani, const std::string& color,
                           int32_t start_ms) {
    const SpriteClip* clip = sprites_.clip(images, ani, color);
    if (!clip || !clip->first() || wwd_index < 0) return;
    bool main_seen = false;
    for (Placed& o : objects_) {
        if (o.wwd_index != wwd_index) continue;
        if (!main_seen) {
            main_seen = true;  // das Hauptbild (Fort) bleibt
            continue;
        }
        o.clip = clip;
        o.still = nullptr;
        o.ani = ani;
        o.images = images;
        o.mode = PlayMode::Once;
        o.start_ms = start_ms;
        o.end_ms = start_ms + (std::max)(1, total_duration_ms(clip->timing));
    }
}

bool LevelView::object_hidden(int wwd_index) const {
    bool found = false;
    for (const Placed& o : objects_) {
        if (o.wwd_index != wwd_index || wwd_index < 0) continue;
        if (!o.hidden) return false;
        found = true;
    }
    return found;
}

void LevelView::add_item(int32_t item_id, const std::string& image_set, int x, int y, const std::string& ani,
                         const std::string& color, int layer) {
    // Wie ein InGameIcon (anim/object_anim: alle Bilder, Bodenreihenfolge 150), mit ani wie eine WWD-Pfütze.
    const SpriteClip* clip = image_set.empty() ? nullptr : sprites_.clip(image_set, ani, color);
    if (clip && !clip->first()) clip = nullptr;
    // ANI ohne sichtbares Bild (STATICHAZARDIDLE in AREA4/8): Standbild wie bei den WWD-Objekten.
    const Sprite* still = clip ? nullptr : sprites_.frame(image_set, 1, color);
    if (!clip && !still) return;
    Placed p;
    p.clip = clip;
    p.ani = clip ? ani : std::string();
    p.still = still;
    p.x = x;
    p.y = y;
    p.layer = DrawLayer::Floor;
    p.order = ani.empty() ? floor_order::kPickup : floor_order::kPuddle;
    if (layer > 0) {
        p.layer = layer == 1 ? DrawLayer::Sorted : DrawLayer::Overlay;
        p.order = 0;
    }
    p.sort_y = sprite_bottom(clip ? *clip->first() : *still, y);
    p.seq = next_seq_++;
    p.item_id = item_id;
    objects_.push_back(p);
}

void LevelView::drop_ended_effects(int32_t time_ms) {
    effects_.erase(
        std::remove_if(effects_.begin(), effects_.end(), [&](const Placed& e) { return time_ms >= e.end_ms; }),
        effects_.end());
}

std::vector<LevelView::AnimatedObject> LevelView::animated_in(int x0, int y0, int x1, int y1, int32_t time_ms) const {
    std::vector<AnimatedObject> out;
    for (const std::vector<Placed>* list : {&objects_, &effects_})
        for (const Placed& o : *list) {
            if (o.hidden || !o.clip || o.ani.empty() || o.x < x0 || o.x > x1 || o.y < y0 || o.y > y1) continue;
            out.push_back(AnimatedObject{o.seq, o.ani, o.x, o.y, time_ms - o.start_ms, o.mode});
        }
    return out;
}

void LevelView::move_item(int32_t item_id, int x, int y) {
    for (Placed& o : objects_)
        if (o.item_id == item_id && item_id != 0 && !o.hidden) {
            o.sort_y += y - o.y;
            o.x = x;
            o.y = y;
        }
}

void LevelView::set_item_look(int32_t item_id, const std::string& image_set, const std::string& ani,
                              const std::string& color) {
    const SpriteClip* clip = sprites_.clip(image_set, ani, color);
    if (item_id == 0 || !clip || !clip->first()) return;
    for (Placed& o : objects_)
        if (o.item_id == item_id) {
            o.clip = clip;
            o.ani = ani;
        }
}

void LevelView::remove_item(int32_t item_id) {
    // Ganz entfernen: Geschosse und Fallen tauschen ihre Bilder oft, sonst wächst die Liste das ganze Level lang.
    if (item_id == 0) return;
    objects_.erase(
        std::remove_if(objects_.begin(), objects_.end(), [&](const Placed& o) { return o.item_id == item_id; }),
        objects_.end());
}

bool LevelView::add_effect(const std::string& ani, const std::string& images, int x, int y, int32_t start_ms,
                           const std::string& light, bool on_top) {
    std::string ani_path = ani;
    if (!ani_path.empty() && (ani_path.size() < 4 || ani_path.compare(ani_path.size() - 4, 4, ".ANI") != 0))
        ani_path += ".ANI";
    const SpriteClip* clip = sprites_.clip(images, ani_path, light);
    if (!clip || !clip->first()) return false;
    Placed p;
    p.clip = clip;
    p.ani = ani_path;
    p.mode = PlayMode::Once;
    p.x = x;
    p.y = y;
    p.layer = light.empty() && !on_top ? DrawLayer::Floor : DrawLayer::Overlay;
    p.order = kEffectFloorOrder;
    p.sort_y = sprite_bottom(*clip->first(), y);
    p.seq = next_seq_++;
    p.start_ms = start_ms;
    p.end_ms = start_ms + (std::max)(1, total_duration_ms(clip->timing));
    effects_.push_back(p);
    return true;
}

void LevelView::draw_plane(Surface& target, const PlaneView& pv, int cam_x, int cam_y) const {
    const WwdPlane& p = *pv.plane;
    if ((p.flags & WwdPlane::kNoDraw) || p.tile_width <= 0 || p.tile_height <= 0 || p.tiles_x <= 0 || p.tiles_y <= 0)
        return;
    // Parallaxe: die Ebene bewegt sich mit move_percent der Kamera (100 = wie die Hauptebene). Ausnahme "Back".
    int px = cam_x * p.move_percent_x / 100;
    int py = cam_y * p.move_percent_y / 100;
    if (pv.back) {
        px = back_.x() - play_x_ - (play_w_ > 0 ? play_w_ : target.width()) / 2;
        py = back_.y() - target.height() / 2;
    }
    const bool wrap_x = (p.flags & WwdPlane::kWrapX) != 0, wrap_y = (p.flags & WwdPlane::kWrapY) != 0;
    const int tw = p.tile_width, th = p.tile_height;
    auto floor_div = [](int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); };
    const int tx0 = floor_div(px, tw), ty0 = floor_div(py, th);
    const int tx1 = floor_div(px + target.width() - 1, tw), ty1 = floor_div(py + target.height() - 1, th);
    for (int ty = ty0; ty <= ty1; ++ty) {
        int my = ty;
        if (wrap_y)
            my = ((ty % p.tiles_y) + p.tiles_y) % p.tiles_y;
        else if (ty < 0 || ty >= p.tiles_y)
            continue;
        for (int tx = tx0; tx <= tx1; ++tx) {
            int mx = tx;
            if (wrap_x)
                mx = ((tx % p.tiles_x) + p.tiles_x) % p.tiles_x;
            else if (tx < 0 || tx >= p.tiles_x)
                continue;
            const int32_t t = pv.tiles[size_t(my) * size_t(p.tiles_x) + size_t(mx)];
            if (t < 0 || size_t(t) >= pv.tile_sprites.size() || !pv.tile_sprites[size_t(t)]) continue;
            target.blit(*pv.tile_sprites[size_t(t)], tx * tw - px, ty * th - py);
        }
    }
}

void LevelView::draw(Surface& target, int cam_x, int cam_y, int32_t time_ms, const std::vector<GruntPose>& grunts) {
    for (const PlaneView& pv : planes_) draw_plane(target, pv, cam_x, cam_y);

    drop_ended_effects(time_ms);

    items_.clear();
    for (const std::vector<Placed>* list : {&objects_, &effects_}) {
        for (const Placed& o : *list) {
            if (o.hidden || (o.end_ms >= 0 && time_ms >= o.end_ms)) continue;
            const Sprite* s = o.clip ? o.clip->at(time_ms - o.start_ms, o.mode) : o.still;
            if (!s) continue;
            const DrawItem d{s, o.x, o.y, o.mirror, o.layer, o.order, o.sort_y, o.seq};
            if (draw_item_visible(d, target, cam_x, cam_y)) items_.push_back(d);
        }
    }
    int seq = next_seq_;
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
