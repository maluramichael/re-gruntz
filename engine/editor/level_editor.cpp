#include "editor/level_editor.h"

#include <algorithm>
#include <exception>
#include <utility>

#include "anim/grunt_anim.h"
#include "anim/object_anim.h"
#include "assets/rez_archive.h"
#include "core/file.h"
#include "core/log.h"
#include "editor/level_building.h"
#include "editor/map_marks.h"
#include "editor/object_templates.h"
#include "flow/keys.h"
#include "flow/typed_text.h"
#include "gfx/surface.h"
#include "mods/level_files.h"
#include "mods/object_fields.h"

namespace gruntz {
namespace {

constexpr int kStatusHeight = 20;
constexpr double kScrollSpeed = 800;  // pixels per second
constexpr int kWheelRows = 3, kWheelPixels = 99;
constexpr uint32_t kShadow = rgb(0, 0, 0), kPanelBack = rgb(24, 26, 32);
constexpr uint32_t kText = rgb(232, 234, 240), kQuiet = rgb(150, 156, 170), kOpenTab = rgb(40, 96, 168);

struct TabText {
    const char* name;
    const char* help;
};
constexpr TabText kTabs[kEditorTabs] = {
    {"1 Edit", "Click: select, drag: move, Shift+click: connect, right click: tile"},
    {"2 Tilez", "Drag: paint, Shift+drag: fill, right click: take the tile"},
    {"3 Thingz", "Click: place, right click: select"},
    {"4 Gruntz", "Click: place, right click: select"},
};

LevelDiff saved_diff(const ModTarget& target, const std::string& level_path) {
    LevelDiff diff;
    if (!target.mods_dir.empty())
        diff = read_level_diff(target.mods_dir, target.folder, level_path).value_or(LevelDiff());
    diff.level = normalize_rez_path(level_path);
    return diff;
}

double clamped(double camera, int level_size, int view_size) {
    return (std::max)(0.0, (std::min)(camera, double((std::max)(0, level_size - view_size))));
}

}  // namespace

LevelEditor::LevelEditor(const GameData& data, const std::string& level_path, ModTarget target, PictureSize size)
    : data_(data),
      level_path_(level_path),
      target_(std::move(target)),
      document_(load_level(data, level_path), saved_diff(target_, level_path)),
      sprites_(data),
      font_(BitmapFont::load(path_join(data.folder(), "TINY.FNT"))),
      mouse_(document_, selection_),
      status_(kTabs[0].help),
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
    if (view_ && shown_revision_ == document_.revision()) return;
    shown_revision_ = document_.revision();
    view_ = std::make_unique<LevelView>(sprites_, document_.level());
    grunts_ = starting_grunt_poses(document_.level());
    without_picture_.clear();
    for (const WwdObject& o : document_.objects())
        without_picture_.push_back(o.logic != "GruntStartingPoint" && describe_object(document_.level(), o).empty());
    if (selection_.object && !document_.object(*selection_.object)) selection_.object.reset();
}

PicturePalette* LevelEditor::open_palette() const {
    switch (tab_) {
        case EditorTab::Tiles:
            return tiles_ ? &tiles_->palette : nullptr;
        case EditorTab::Things:
            return things_ ? &things_->palette : nullptr;
        case EditorTab::Gruntz:
            return gruntz_ ? &gruntz_->palette : nullptr;
        case EditorTab::Edit:
            break;
    }
    return nullptr;
}

void LevelEditor::open(EditorTab tab) {
    constexpr int kWidth = Inspector::kWidth;
    const auto pictures = [&](const std::vector<TemplateGroup>& groups) {
        return std::make_unique<ObjectPalette>(make_object_palette(sprites_, document_.level(), groups, kWidth));
    };
    if (tab == EditorTab::Tiles && !tiles_)
        tiles_ = std::make_unique<TilePalette>(make_tile_palette(sprites_, document_.level(), kWidth));
    if (tab == EditorTab::Things && !things_) things_ = pictures(thing_templates(data_, document_.level()));
    if (tab == EditorTab::Gruntz && !gruntz_) gruntz_ = pictures(grunt_templates());
    mouse_.stop();
    inspector_.cancel();
    tab_ = tab;
    status_ = kTabs[int(tab)].help;
}

Brush LevelEditor::brush() const {
    Brush brush;
    const PicturePalette* shown = palette();
    if (!shown || !shown->selected()) return brush;
    const size_t item = *shown->selected();
    if (tab_ == EditorTab::Tiles) brush.tile = tiles_->numbers[item];
    if (tab_ == EditorTab::Things) brush.object = things_->objects[item];
    if (tab_ == EditorTab::Gruntz) brush.object = gruntz_->objects[item];
    return brush;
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
    if (!inspector_.editing() && (in.scroll_x || in.scroll_y)) {
        const double step = kScrollSpeed * ms / 1000.0;
        cam_x_ = clamped(cam_x_ + in.scroll_x * step, view_->width(), map_width());
        cam_y_ = clamped(cam_y_ + in.scroll_y * step, view_->height(), height_ - kStatusHeight);
    }
    if (in.wheel && palette())
        open_palette()->scroll(-in.wheel * kWheelPixels, panel_height());
    else if (in.wheel)
        inspector_.scroll(-in.wheel * kWheelRows, panel_height());
    point(in.pointer);
    press_keys(in);
    if (in.escape && !escape_before_) press_escape();
    escape_before_ = in.escape;
    refresh();
    inspector_.show(document_, selection_);
}

void LevelEditor::press_keys(const EditorInput& in) {
    if (in.keys.empty()) return;
    leaving_ = false;
    for (const int k : in.keys) {
        if (in.ctrl)
            press_shortcut(k);
        else
            press_key(k, in);
    }
}

void LevelEditor::press_key(int k, const EditorInput& in) {
    if (!inspector_.editing()) {
        if (k >= '1' && k < '1' + kEditorTabs) open(EditorTab(k - '1'));
        if (k == key::kDelete && selection_.object && remove_object(document_, *selection_.object)) tell("Removed");
        return;
    }
    if (k == key::Back) {
        inspector_.erase();
    } else if (k == key::Enter) {
        take_entry();
    } else if (k == key::Tab) {
        const std::string name = inspector_.edited_name();
        take_entry();
        inspector_.show(document_, selection_);
        inspector_.edit_next(name, panel_height());
    } else if (k == key::Up || k == key::Down) {
        inspector_.step(k == key::Down ? 1 : -1);
    } else if (k == key::Minus && in.pointer.shift) {
        inspector_.type("_");
    } else {
        inspector_.type(typed_text({k}, in.pointer.shift));
    }
}

void LevelEditor::press_shortcut(int k) {
    mouse_.stop();
    if (k == 'S') {
        take_entry();
        save();
    } else if (k == 'Z' || k == 'Y') {
        inspector_.cancel();
        const bool moved = k == 'Z' ? document_.undo() : document_.redo();
        status_ = moved ? (k == 'Z' ? "Undone" : "Done again") : "Nothing to change";
    } else if (k == 'C') {
        const WwdObject* o = selection_.object ? document_.object(*selection_.object) : nullptr;
        if (o) copied_ = *o;
        status_ = o ? "Copied, Ctrl+V puts it where the mouse is" : "No object selected";
    } else if (k == 'V') {
        paste();
    }
}

void LevelEditor::paste() {
    if (!copied_) return tell("Nothing copied yet");
    if (before_.x < 0 || before_.x >= map_width() || before_.y >= height_ - kStatusHeight)
        return tell("Point to the place first");
    int x = 0, y = 0;
    surface_to_world(before_.x, before_.y, cam_x(), cam_y(), x, y);
    tell(mouse_.place(*copied_, x, y));
}

void LevelEditor::press_escape() {
    if (inspector_.editing()) {
        inspector_.cancel();
    } else if (tab_ != EditorTab::Edit) {
        open(EditorTab::Edit);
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
    if (mouse_.dragging()) {
        int x = 0, y = 0;
        surface_to_world(in.x, in.y, cam_x(), cam_y(), x, y);
        tell(in.left ? mouse_.move(x, y) : mouse_.release());
        return;
    }
    if ((!left && !right) || in.x < 0) return;
    if (in.x >= map_width()) {
        take_entry();
        if (left) press_panel(in.x - map_width(), in.y);
    } else if (in.y < height_ - kStatusHeight) {
        take_entry();
        press_map(in, left);
    }
}

void LevelEditor::press_panel(int x, int y) {
    if (y < kTabHeight) return open(EditorTab((std::min)(x * kEditorTabs / Inspector::kWidth, kEditorTabs - 1)));
    PicturePalette* shown = open_palette();
    if (!shown) {
        // The value that was just taken is not in the rows yet.
        inspector_.show(document_, selection_);
        return inspector_.click(y - kTabHeight, panel_height());
    }
    const std::optional<size_t> item = shown->at(x, y - kTabHeight);
    if (!item) return;
    shown->select(*item, panel_height());
    status_ = kTabs[int(tab_)].help;
}

void LevelEditor::press_map(const PointerInput& in, bool left) {
    int x = 0, y = 0;
    surface_to_world(in.x, in.y, cam_x(), cam_y(), x, y);
    if (!left) return pick(x, y);
    if (tab_ != EditorTab::Edit && !palette()->selected()) return tell("Choose something at the right first");
    tell(mouse_.press(x, y, in.shift, brush()));
}

void LevelEditor::pick(int x, int y) {
    if (tab_ == EditorTab::Tiles) {
        const TilePos tile = tile_at(x, y);
        const auto at = std::find(tiles_->numbers.begin(), tiles_->numbers.end(), document_.tile(tile.x, tile.y));
        if (at != tiles_->numbers.end()) tiles_->palette.select(size_t(at - tiles_->numbers.begin()), panel_height());
    } else if (tab_ == EditorTab::Edit) {
        mouse_.select_tile(x, y);
    } else {
        open(EditorTab::Edit);
        mouse_.select_at(x, y);
    }
}

void LevelEditor::tell(const std::string& status) {
    if (!status.empty()) status_ = status;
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
    MapMarks marks(target, {cam_x(), cam_y(), map_width(), height_});
    marks.draw_objects(document_.objects(), without_picture_);
    marks.draw_connections(document_, selection_);
    marks.draw_selection(document_, selection_);
    if (const auto area = mouse_.preview()) marks.draw_area(*area);
    draw_status(target);

    target.fill_rect(map_width(), 0, Inspector::kWidth, height_, kPanelBack);
    const PanelArea area{map_width(), kTabHeight, panel_height()};
    if (const PicturePalette* shown = palette())
        shown->draw(target, font_, area);
    else
        inspector_.draw(target, font_, area);
    draw_tabs(target);
}

void LevelEditor::draw_tabs(Surface& target) const {
    constexpr int kWidth = Inspector::kWidth / kEditorTabs;
    target.fill_rect(map_width(), 0, Inspector::kWidth, kTabHeight, kPanelBack);
    for (int i = 0; i < kEditorTabs; ++i) {
        const int x = map_width() + i * kWidth;
        const bool open = i == int(tab_);
        if (open) target.fill_rect(x, 0, kWidth, kTabHeight - 1, kOpenTab);
        const std::string name = kTabs[i].name;
        font_.draw(target, x + (kWidth - font_.text_width(name)) / 2, 2, name, open ? kText : kQuiet);
    }
}

// The name of the picture below the mouse.
std::string LevelEditor::hovered() const {
    const PicturePalette* shown = palette();
    if (!shown || before_.x < map_width() || before_.y < kTabHeight) return "";
    const std::optional<size_t> item = shown->at(before_.x - map_width(), before_.y - kTabHeight);
    return item ? shown->label(*item) : std::string();
}

void LevelEditor::draw_status(Surface& target) const {
    target.fill_rect(0, height_ - kStatusHeight, map_width(), kStatusHeight, kPanelBack);
    const std::string name = hovered();
    font_.draw(target, 6, height_ - kStatusHeight + 2,
               (document_.modified() ? "* " : "") + (name.empty() ? status_ : name), kText);
}

}  // namespace gruntz
