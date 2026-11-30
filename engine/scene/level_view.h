#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "anim/object_anim.h"
#include "assets/world.h"
#include "game/grunt_pose.h"
#include "scene/draw_list.h"
#include "scene/grunt_view.h"
#include "scene/sprite_cache.h"

namespace gruntz {

class Surface;

// Zeichnet ein Level: Kachelebenen (Hintergrund mit Parallaxe, dann die Hauptebene), darüber die Objekte (animiert nach
// anim/object_anim.h) und die Grunts der Spiellogik. Reihenfolge: Boden (BehindCandy, Pfützen, Pickups), dann Objekte
// und Grunts nach WWD-z und Unterkante y, zuletzt Anzeigen (Lebensbalken).
class LevelView {
public:
    LevelView(SpriteCache& sprites, const WwdLevel& level);

    // cam_x/cam_y: Weltpixel der Hauptebene in der linken oberen Bildecke.
    // time_ms: Levelzeit für die Objektanimationen (alle beginnen bei 0, Dizgruntled ebenso).
    // grunts: Posen der Spiellogik (engine/game) oder der Vorschau (starting_grunt_poses).
    void draw(Surface& target, int cam_x, int cam_y, int32_t time_ms = 0,
              const std::vector<GruntPose>& grunts = std::vector<GruntPose>());

    int width() const { return width_; }
    int height() const { return height_; }
    size_t object_count() const { return objects_.size(); }
    size_t animated_objects() const { return animated_; }
    size_t missing_tiles() const { return missing_tiles_; }
    size_t hidden_objects() const { return hidden_objects_; }
    size_t unresolved_objects() const { return unresolved_objects_; }
    // Animationen, die nicht ladbar waren und als Standbild gezeichnet werden.
    size_t animation_fallbacks() const { return animation_fallbacks_; }
    GruntRenderer& grunts() { return grunts_; }

private:
    struct PlaneView {
        const WwdPlane* plane = nullptr;
        std::vector<const Sprite*> tile_sprites;  // je Kachelnummer, nullptr = fehlt
    };
    struct Placed {
        const SpriteClip* clip = nullptr;  // animiert
        const Sprite* still = nullptr;     // Standbild
        PlayMode mode = PlayMode::Loop;
        int x = 0, y = 0;
        bool mirror = false;
        DrawLayer layer = DrawLayer::Sorted;
        int order = 0;   // Boden: floor_order, sonst WWD-z
        int sort_y = 0;  // Unterkante des ersten Bilds
        int seq = 0;
    };

    void draw_plane(Surface& target, const PlaneView& pv, int cam_x, int cam_y) const;

    GruntRenderer grunts_;
    std::vector<PlaneView> planes_;
    std::vector<Placed> objects_;
    std::vector<DrawItem> items_;  // Zeichenliste, je Bild neu gefüllt
    int width_ = 0;
    int height_ = 0;
    size_t animated_ = 0;
    size_t missing_tiles_ = 0;
    size_t hidden_objects_ = 0;
    size_t unresolved_objects_ = 0;
    size_t animation_fallbacks_ = 0;
};

}  // namespace gruntz
