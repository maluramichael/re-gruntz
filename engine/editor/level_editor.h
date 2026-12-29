#pragma once
// The level editor (gruntz -editor, docs/editor.md): shows a level without the game running in it, selects objects and
// tiles, changes their values in the inspector and saves the differences as a mod. Knows no window, like Session.
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "editor/inspector.h"
#include "editor/level_document.h"
#include "flow/pointer.h"
#include "frontend/font.h"
#include "scene/level_view.h"
#include "scene/sprite_cache.h"

namespace gruntz {

class GameData;

struct EditorInput {
    PointerInput pointer;   // picture pixels
    std::vector<int> keys;  // pressed in this frame (flow/keys.h)
    bool ctrl = false;
    bool escape = false;             // held
    int wheel = 0;                   // notches, up is positive
    int scroll_x = 0, scroll_y = 0;  // -1, 0, 1: arrow keys
};

// Where the changes go: <mods_dir>/<folder>. Without mods_dir nothing can be saved.
struct ModTarget {
    std::string mods_dir, folder;
};

struct PictureSize {
    int width = 0, height = 0;
};

class LevelEditor {
public:
    // Continues with what the mod already changes in this level. Throws when the level or its diff cannot be read.
    LevelEditor(const GameData& data, const std::string& level_path, ModTarget target, PictureSize size);

    void update(int ms, const EditorInput& in);
    void draw(Surface& target);

    void set_size(int width, int height);
    void set_camera(int x, int y);
    int cam_x() const { return int(cam_x_); }
    int cam_y() const { return int(cam_y_); }

    bool quit() const { return quit_; }
    const LevelDocument& document() const { return document_; }
    const Selection& selection() const { return selection_; }
    const Inspector& inspector() const { return inspector_; }
    const std::string& status() const { return status_; }

private:
    int map_width() const { return width_ - Inspector::kWidth; }
    void press_keys(const EditorInput& in);
    void press_shortcut(int key);
    void press_escape();
    void point(const PointerInput& in);
    void select_at(int world_x, int world_y);
    void select_tile(int world_x, int world_y);
    std::vector<ObjectKey> objects_at(int world_x, int world_y) const;
    void take_entry();
    void save();
    void refresh();  // after every change of the document
    void draw_markers(Surface& target) const;
    void draw_status(Surface& target) const;

    std::string level_path_;
    ModTarget target_;
    LevelDocument document_;
    SpriteCache sprites_;
    BitmapFont font_;
    std::unique_ptr<LevelView> view_;
    std::vector<GruntPose> grunts_;
    std::vector<bool> without_picture_;  // per object
    Inspector inspector_;
    Selection selection_;
    std::string status_;
    int width_ = 0, height_ = 0;
    double cam_x_ = 0, cam_y_ = 0;
    int32_t time_ms_ = 0;
    PointerInput before_;
    bool escape_before_ = false, leaving_ = false, quit_ = false;
};

}  // namespace gruntz
