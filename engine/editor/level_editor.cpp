#include "editor/level_editor.h"

#include <algorithm>
#include <cstdlib>
#include <exception>

#include "anim/grunt_anim.h"
#include "assets/rez_archive.h"
#include "core/file.h"
#include "core/log.h"
#include "flow/keys.h"
#include "flow/typed_text.h"
#include "gfx/surface.h"
#include "mods/level_files.h"
#include "mods/object_fields.h"

namespace gruntz {
namespace {

constexpr int kReach = 16;  // half a tile: how far from its position an object can be clicked
constexpr int kStatusHeight = 20;
constexpr double kScrollSpeed = 800;  // pixels per second
constexpr int kWheelRows = 3;
constexpr uint32_t kMarker = rgb(255, 160, 64), kSelected = rgb(255, 255, 255), kShadow = rgb(0, 0, 0);
constexpr uint32_t kStatusBack = rgb(24, 26, 32), kStatusText = rgb(232, 234, 240);
constexpr char kHelp[] = "Click: object, right click: tile, Ctrl+Z / Y: undo, redo, Ctrl+S: save, Esc: leave";

LevelDiff saved_diff(const ModTarget& target, const std::string& level_path) {
    LevelDiff diff;
    if (!target.mods_dir.empty())
        diff = read_level_diff(target.mods_dir, target.folder, level_path).value_or(LevelDiff());
    diff.level = normalize_rez_path(level_path);
    return diff;
}

// The upper left corner and the length of a side.
struct Square {
    int x = 0, y = 0, size = 0;
};

void draw_frame(Surface& s, const Square& q, uint32_t color) {
    s.fill_rect(q.x, q.y, q.size, 1, color);
    s.fill_rect(q.x, q.y + q.size - 1, q.size, 1, color);
    s.fill_rect(q.x, q.y, 1, q.size, color);
    s.fill_rect(q.x + q.size - 1, q.y, 1, q.size, color);
}

double clamped(double camera, int level_size, int view_size) {
    return (std::max)(0.0, (std::min)(camera, double((std::max)(0, level_size - view_size))));
}

}  // namespace

LevelEditor::LevelEditor(const GameData& data, const std::string& level_path, ModTarget target, PictureSize size)
    : level_path_(level_path),
      target_(std::move(target)),
      document_(load_level(data, level_path), saved_diff(target_, level_path)),
      sprites_(data),
      font_(BitmapFont::load(path_join(data.folder(), "TINY.FNT"))),
      status_(kHelp),
      width_(size.width),
      height_(size.height) {
    refresh();
    set_camera(document_.level().start_x - map_width() / 2, document_.level().start_y - height_ / 2);
    if (document_.other_original()) status_ = "This mod was made for another version of the level";
    if (document_.skipped())
        status_ = std::to_string(document_.skipped()) + " changes of the mod do not fit this level";
    log_line("Editor: %s, mod %s, %zu tiles and %zu objects changed", level_path_.c_str(), target_.folder.c_str(),
             document_.diff().tiles.size(), document_.diff().objects.size());
}

void LevelEditor::refresh() {
    view_ = std::make_unique<LevelView>(sprites_, document_.level());
    grunts_ = starting_grunt_poses(document_.level());
    without_picture_.clear();
    for (const WwdObject& o : document_.objects())
        without_picture_.push_back(describe_object(document_.level(), o).empty());
    if (selection_.object && !document_.object(*selection_.object)) selection_.object.reset();
    inspector_.show(document_, selection_);
}

void LevelEditor::set_size(int width, int height) {
    width_ = width;
    height_ = height;
    set_camera(cam_x(), cam_y());
}

void LevelEditor::set_camera(int x, int y) {
    cam_x_ = clamped(x, view_->width(), map_width());
    cam_y_ = clamped(y, view_->height(), height_ - kStatusHeight);
}

void LevelEditor::update(int ms, const EditorInput& in) {
    time_ms_ += ms;
    if (in.scroll_x || in.scroll_y) {
        const double step = kScrollSpeed * ms / 1000.0;
        cam_x_ = clamped(cam_x_ + in.scroll_x * step, view_->width(), map_width());
        cam_y_ = clamped(cam_y_ + in.scroll_y * step, view_->height(), height_ - kStatusHeight);
    }
    if (in.wheel) inspector_.scroll(-in.wheel * kWheelRows, height_);
    point(in.pointer);
    press_keys(in);
    if (in.escape && !escape_before_) press_escape();
    escape_before_ = in.escape;
}

void LevelEditor::press_keys(const EditorInput& in) {
    if (!in.keys.empty()) leaving_ = false;
    if (in.ctrl) {
        for (const int k : in.keys) press_shortcut(k);
        return;
    }
    for (const int k : in.keys) {
        if (k == key::Back)
            inspector_.erase();
        else if (k == key::Enter)
            take_entry();
        else if (k == key::Tab && inspector_.editing()) {
            const std::string name = inspector_.edited_name();
            take_entry();
            inspector_.edit_next(name, height_);
        } else if (k == key::kDelete && !inspector_.editing() && selection_.object &&
                   document_.remove_object(*selection_.object))
            refresh();
        else if (k == key::Minus && in.pointer.shift)
            inspector_.type("_");
        else
            inspector_.type(typed_text({k}, in.pointer.shift));
    }
}

void LevelEditor::press_shortcut(int k) {
    if (k == 'S') {
        take_entry();
        save();
    } else if (k == 'Z' || k == 'Y') {
        inspector_.cancel();
        const bool moved = k == 'Z' ? document_.undo() : document_.redo();
        status_ = moved ? (k == 'Z' ? "Undone" : "Done again") : "Nothing to change";
        if (moved) refresh();
    }
}

void LevelEditor::press_escape() {
    if (inspector_.editing()) {
        inspector_.cancel();
    } else if (!document_.modified() || leaving_) {
        quit_ = true;
    } else {
        leaving_ = true;
        status_ = "Not saved yet: Ctrl+S saves, Esc again leaves without saving";
    }
}

void LevelEditor::point(const PointerInput& in) {
    const bool left = in.left && !before_.left, right = in.right && !before_.right;
    before_ = in;
    if ((!left && !right) || in.x < 0) return;
    if (in.x >= map_width()) {
        take_entry();
        if (left) inspector_.click(in.y, height_);
        return;
    }
    if (in.y >= height_ - kStatusHeight) return;
    take_entry();
    int x = 0, y = 0;
    surface_to_world(in.x, in.y, cam_x(), cam_y(), x, y);
    if (left)
        select_at(x, y);
    else
        select_tile(x, y);
    inspector_.show(document_, selection_);
}

// The nearest object, with every further click on the same place the next one below.
void LevelEditor::select_at(int world_x, int world_y) {
    const std::vector<ObjectKey> found = objects_at(world_x, world_y);
    if (found.empty()) return select_tile(world_x, world_y);
    auto at = selection_.object ? std::find(found.begin(), found.end(), *selection_.object) : found.end();
    if (at != found.end()) ++at;
    selection_ = Selection();
    selection_.object = at == found.end() ? found.front() : *at;
}

void LevelEditor::select_tile(int world_x, int world_y) {
    const WwdPlane& plane = document_.level().main_plane();
    selection_ = Selection();
    if (plane.tile_width <= 0 || plane.tile_height <= 0) return;
    const int x = world_x / plane.tile_width, y = world_y / plane.tile_height;
    if (document_.tile(x, y)) selection_.tile = std::make_pair(x, y);
}

std::vector<ObjectKey> LevelEditor::objects_at(int world_x, int world_y) const {
    std::vector<std::pair<int, size_t>> near_ones;
    const std::vector<WwdObject>& objects = document_.objects();
    for (size_t i = 0; i < objects.size(); ++i) {
        const int distance = (std::max)(std::abs(objects[i].x - world_x), std::abs(objects[i].y - world_y));
        if (distance <= kReach) near_ones.emplace_back(distance, i);
    }
    std::sort(near_ones.begin(), near_ones.end());
    std::vector<ObjectKey> keys;
    keys.reserve(near_ones.size());
    for (const auto& n : near_ones) keys.push_back(document_.key(n.second));
    return keys;
}

void LevelEditor::take_entry() {
    const std::optional<Inspector::Entry> entry = inspector_.take_entry();
    if (!entry) return;
    bool changed = false;
    if (selection_.object) {
        changed = document_.set_field(*selection_.object, entry->name, entry->value);
    } else if (selection_.tile) {
        int64_t number = 0;
        if (parse_number(entry->value, number) && number >= WwdPlane::kEmptyTile && number <= WwdLevel::kMaxTileNumber)
            changed = document_.set_tile(selection_.tile->first, selection_.tile->second, int32_t(number));
    }
    status_ = changed ? entry->name + " = " + entry->value : entry->name + " not changed";
    if (changed) refresh();
}

void LevelEditor::save() {
    if (target_.mods_dir.empty()) {
        status_ = "Not saved: no folder for mods (-mods)";
        return;
    }
    try {
        write_level_diff(target_.mods_dir, target_.folder, document_.diff());
        document_.mark_saved();
        status_ = "Saved as mod " + target_.folder;
        log_line("Editor: %s saved in %s", level_path_.c_str(), path_join(target_.mods_dir, target_.folder).c_str());
    } catch (const std::exception& ex) {
        status_ = "Not saved: " + std::string(ex.what());
        log_line("Editor: %s", status_.c_str());
    }
}

void LevelEditor::draw(Surface& target) {
    target.clear(kShadow);
    view_->draw(target, cam_x(), cam_y(), time_ms_, grunts_);
    draw_markers(target);
    draw_status(target);
    inspector_.draw(target, font_, map_width(), height_);
}

// Objects without a picture as a box, and a frame around what is selected.
void LevelEditor::draw_markers(Surface& target) const {
    const std::vector<WwdObject>& objects = document_.objects();
    for (size_t i = 0; i < objects.size(); ++i) {
        if (!without_picture_[i]) continue;
        const int x = objects[i].x - cam_x(), y = objects[i].y - cam_y();
        if (x < -kReach || y < -kReach || x > map_width() + kReach || y > height_ + kReach) continue;
        draw_frame(target, {x - 5, y - 5, 12}, kShadow);
        draw_frame(target, {x - 6, y - 6, 12}, kMarker);
    }
    int x = 0, y = 0;
    if (const WwdObject* o = selection_.object ? document_.object(*selection_.object) : nullptr) {
        x = o->x - kReach;
        y = o->y - kReach;
    } else if (selection_.tile) {
        x = selection_.tile->first * document_.level().main_plane().tile_width;
        y = selection_.tile->second * document_.level().main_plane().tile_height;
    } else {
        return;
    }
    draw_frame(target, {x - cam_x() + 1, y - cam_y() + 1, 2 * kReach}, kShadow);
    draw_frame(target, {x - cam_x(), y - cam_y(), 2 * kReach}, kSelected);
}

void LevelEditor::draw_status(Surface& target) const {
    target.fill_rect(0, height_ - kStatusHeight, map_width(), kStatusHeight, kStatusBack);
    font_.draw(target, 6, height_ - kStatusHeight + 2, (document_.modified() ? "* " : "") + status_, kStatusText);
}

}  // namespace gruntz
