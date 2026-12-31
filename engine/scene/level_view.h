#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "anim/object_anim.h"
#include "assets/world.h"
#include "game/grunt_pose.h"
#include "scene/back_scroll.h"
#include "scene/draw_list.h"
#include "scene/grunt_view.h"
#include "scene/sprite_cache.h"

namespace gruntz {

class Surface;

// Where the pictures of a plane's tiles lie in the archive, "AREA1/TILEZ/ACTION", and the file of one number in there.
std::string tile_folder(const WwdLevel& level, const WwdPlane& plane);
std::string tile_file(const std::string& folder, int32_t tile);

// Zeichnet ein Level: Kachelebenen (Hintergrund, dann die Hauptebene), darüber die Objekte (animiert nach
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
    // Spielfeld im Ziel von draw, wenn eine Seitenleiste daneben liegt: linke Kante und Breite (0: das ganze Ziel).
    // Die Ebene "Back" richtet sich nach der Mitte des Spielfelds, nicht nach der des Bilds.
    void set_play_area(int x, int w) {
        play_x_ = x;
        play_w_ = w;
    }
    // Ein Spielschritt für die Ebene "Back" (scene/back_scroll.h), unabhängig vom Zeichnen; Werte wie BackScroll::step.
    void scroll_back(int cam_x, int cam_y, int screen_w, int screen_h, int play_w, int64_t now_ms) {
        back_.step(cam_x, cam_y, screen_w, screen_h, play_w, now_ms);
    }

    // ---- Änderungen aus der Spiellogik (engine/game: take_tile_changes, take_object_changes, Ereignis Animation) ----
    // Neue Kachelnummer der Hauptebene an (tx, ty) in Kacheln; das Bild wird bei Bedarf nachgeladen.
    void set_tile(int tx, int ty, int32_t tile);
    int32_t tile(int tx, int ty) const;  // aktuelle Kachel der Hauptebene, -1 außerhalb

    // Mittlere Farbe der deckenden Pixel einer Kachel der Hauptebene (Minimap), schwarz ohne Bild.
    uint32_t tile_color(int32_t tile);
    // WWD-Objekt der Hauptebene (Index in main_plane().objects) aus- oder wieder einblenden (aufgehobener Gegenstand).
    void set_object_hidden(int wwd_index, bool hidden);
    // Neue Teamfarbe (und, wenn gesetzt, neuer Bildersatz) eines Objekts der Hauptebene (Battlez: Fort erobert).
    void set_object_look(int wwd_index, const std::string& images, const std::string& color);
    bool object_hidden(int wwd_index) const;
    // Zusatzbilder eines Objekts (Warlord auf dem Fort) spielen ani einmal ab start_ms und verschwinden danach.
    void play_extra(int wwd_index, const std::string& images, const std::string& ani, const std::string& color,
                    int32_t start_ms);
    // Neuer Gegenstand am Boden (freigelegt unter Fels oder Ziegel): alle Bilder des Bildersatzes je 100 ms wie ein
    // InGameIcon, Bodenreihenfolge der Pickups. remove_item blendet ihn über dieselbe Nummer wieder aus.
    // ani und color (Teamfarbe): Grunt-Pfütze (Bodenreihenfolge kPuddle, Dizgruntled GruntPuddleView), sonst
    // Gegenstand.
    void add_item(int32_t item_id, const std::string& image_set, int x, int y, const std::string& ani = std::string(),
                  const std::string& color = std::string(), int layer = 0);
    void move_item(int32_t item_id, int x, int y);
    // Other picture or colour for an item in place, its animation runs on (flash of the rain cloud).
    void set_item_look(int32_t item_id, const std::string& image_set, const std::string& ani, const std::string& color);
    void remove_item(int32_t item_id);
    // Effekt einmal abspielen (Felsbruch, Erde, Brücke, Pyramide): ani ohne Endung, Bilder images, ab Levelzeit
    // start_ms. Liegt auf dem Boden über den BehindCandy-Objekten und verschwindet nach seiner Dauer. false, wenn nicht
    // ladbar. light ("#RRGGBB"): Lichtbilder in dieser Farbe, ganz oben (Zielmarke, Dizgruntled zIndex 300300).
    // on_top: ebenfalls ganz oben, in den Farben des Bilds (Einschlag eines Geschosses).
    bool add_effect(const std::string& ani, const std::string& images, int x, int y, int32_t start_ms,
                    const std::string& light = std::string(), bool on_top = false);
    size_t effect_count() const { return effects_.size(); }
    // Removes the effects whose time is over. The logic step calls it as well as draw(): runs that never draw (tests,
    // -headless, -solve) kept every effect of the level, and animated_in() went through all of them on every step.
    void drop_ended_effects(int32_t time_ms);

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
    // Animierte Objekte mit ANI im Rechteck (Weltpixel) samt Zeit in ihrer Animation, für die Ereignistöne
    // (LevelPlay::object_animation_sounds). key bleibt je Objekt gleich.
    struct AnimatedObject {
        int key = 0;
        std::string ani;
        int x = 0, y = 0;
        int32_t local_ms = 0;
        PlayMode mode = PlayMode::Loop;
    };
    std::vector<AnimatedObject> animated_in(int x0, int y0, int x1, int y1, int32_t time_ms) const;

private:
    struct PlaneView {
        const WwdPlane* plane = nullptr;
        std::vector<int32_t> tiles;               // Kopie der Kachelnummern (Hauptebene: von der Logik änderbar)
        std::vector<const Sprite*> tile_sprites;  // je Kachelnummer, nullptr = fehlt
        std::vector<bool> tile_loaded;            // Bild schon gesucht
        std::string tile_dir;                     // z. B. "AREA1/TILEZ/ACTION"
        bool back = false;                        // Ebene "Back": Eigenbewegung statt Parallaxe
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
        int wwd_index = -1;   // Objekt der Hauptebene, -1 bei neuen Gegenständen und Effekten
        int32_t item_id = 0;  // neuer Gegenstand (add_item)
        bool hidden = false;
        int32_t start_ms = 0;  // Effekt: Beginn in Levelzeit
        int32_t end_ms = -1;   // Effekt: Ende in Levelzeit, -1 = bleibt
        std::string ani;       // ANI-Pfad (für die Ereignistöne), leer bei Bildfolgen ohne ANI
        std::string images;    // Bildersatz des Hauptbilds (für set_object_look)
        bool animated = false;
    };

    const Sprite* tile_sprite(PlaneView& pv, int32_t t);
    void draw_plane(Surface& target, const PlaneView& pv, int cam_x, int cam_y) const;

    SpriteCache& sprites_;
    GruntRenderer grunts_;
    size_t main_plane_ = 0;
    BackScroll back_;  // steht hier, damit der Kontrollpunkt (Kopie der Ansicht) sie mitnimmt
    int play_x_ = 0, play_w_ = 0;
    std::vector<Placed> effects_;
    int next_seq_ = 0;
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
    std::vector<int64_t> tile_colors_;  // je Kachelnummer, -1 = noch nicht berechnet
};

}  // namespace gruntz
