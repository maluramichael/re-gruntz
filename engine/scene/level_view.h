#pragma once
#include <string>
#include <vector>

#include "assets/world.h"
#include "scene/sprite_cache.h"

namespace gruntz {

class Surface;

// Zeichnet ein Level: Kachelebenen (Hintergrund mit Parallaxe, dann die Hauptebene) und darüber
// die sichtbaren Objekte als Standbild, sortiert nach z und y. Noch ohne Animation und Spiellogik.
class LevelView {
public:
    LevelView(SpriteCache& sprites, const WwdLevel& level);

    // cam_x/cam_y: Weltpixel der Hauptebene in der linken oberen Bildecke.
    void draw(Surface& target, int cam_x, int cam_y) const;

    int width() const { return width_; }
    int height() const { return height_; }
    size_t object_count() const { return objects_.size(); }
    size_t missing_tiles() const { return missing_tiles_; }
    size_t hidden_objects() const { return hidden_objects_; }
    size_t unresolved_objects() const { return unresolved_objects_; }

private:
    struct PlaneView {
        const WwdPlane* plane = nullptr;
        std::vector<const Sprite*> tile_sprites;  // je Kachelnummer, nullptr = fehlt
    };
    struct Placed {
        const Sprite* sprite = nullptr;
        int x = 0, y = 0, z = 0;
        bool mirror = false;
    };

    void draw_plane(Surface& target, const PlaneView& pv, int cam_x, int cam_y) const;

    std::vector<PlaneView> planes_;
    std::vector<Placed> objects_;
    int width_ = 0;
    int height_ = 0;
    size_t missing_tiles_ = 0;
    size_t hidden_objects_ = 0;
    size_t unresolved_objects_ = 0;
};

// Objekte, die nur im Editor zu sehen sind (Bilder unter GAME/IMAGEZ/WAPWORLDONLY: Auslöser, Wegpunkte, Startpunkte).
bool is_editor_only_image(const std::string& image_set_path);

}  // namespace gruntz
