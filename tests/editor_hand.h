#pragma once
// Mouse and keys of a user of the level editor, for the tests of it.
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "check.h"
#include "editor/level_editor.h"
#include "flow/keys.h"

namespace gruntz::test {

constexpr int kEditorWidth = 800, kEditorHeight = 480;

// In the picture.
struct Spot {
    int x = 0, y = 0;
};

struct Hand {
    LevelEditor& editor;

    void frame(const EditorInput& in) const { editor.update(20, in); }
    void click(int x, int y) const { press(x, y, &PointerInput::left); }
    void right_click(int x, int y) const { press(x, y, &PointerInput::right); }
    void press(int x, int y, bool PointerInput::* button) const {
        EditorInput in;
        in.pointer.x = x;
        in.pointer.y = y;
        in.pointer.*button = true;
        frame(in);
        in.pointer.*button = false;
        frame(in);
    }
    void keys(const std::vector<int>& codes) const {
        EditorInput in;
        in.keys = codes;
        frame(in);
    }
    // With the mouse at (x, y).
    void ctrl(int key, int x = -1, int y = -1) const {
        EditorInput in;
        in.ctrl = true;
        in.keys = {key};
        in.pointer.x = x;
        in.pointer.y = y;
        frame(in);
    }
    void escape() const {
        EditorInput in;
        in.escape = true;
        frame(in);
        frame(EditorInput());
    }
    void click_row(const std::string& name) const {
        const auto& rows = editor.inspector().rows();
        const auto at = std::find_if(rows.begin(), rows.end(), [&](const Inspector::Row& r) { return r.name == name; });
        check(at != rows.end(), "the inspector shows " + name);
        click(kEditorWidth - 20,
              LevelEditor::kTabHeight + Inspector::kListTop + int(at - rows.begin()) * Inspector::kRowHeight + 4);
    }
    void drag(Spot from, Spot to) const { stroke(from, to, PointerInput()); }
    void shift_drag(Spot from, Spot to) const {
        PointerInput pointer;
        pointer.shift = true;
        stroke(from, to, pointer);
    }
    void shift_click(int x, int y) const { shift_drag({x, y}, {x, y}); }
    void stroke(Spot from, Spot to, const PointerInput& pointer) const {
        EditorInput in;
        in.pointer = pointer;
        in.pointer.left = true;
        in.pointer.x = from.x;
        in.pointer.y = from.y;
        frame(in);
        in.pointer.x = to.x;
        in.pointer.y = to.y;
        frame(in);
        in.pointer.left = false;
        frame(in);
    }
    // The picture whose label starts like this, on the open tab.
    void choose(const std::string& label) const {
        const PicturePalette* shown = editor.palette();
        size_t item = 0;
        while (shown && item < shown->size() && shown->label(item).compare(0, label.size(), label) != 0) ++item;
        const bool offered = shown && item < shown->size();
        check(offered, "the open tab has " + label);
        if (!offered) return;
        int x = 0, y = 0;
        shown->middle_of(item, x, y);
        for (; y >= kEditorHeight - LevelEditor::kTabHeight; shown->middle_of(item, x, y)) wheel(-1);
        for (; y < 0; shown->middle_of(item, x, y)) wheel(1);
        click(kEditorWidth - Inspector::kWidth + x, LevelEditor::kTabHeight + y);
        check(shown->selected() == item, "a click chooses " + label);
    }
    void wheel(int notches) const {
        EditorInput in;
        in.wheel = notches;
        frame(in);
    }
};

// Moves the camera so that the object is in the picture, and says where.
inline Spot show(LevelEditor& editor, const WwdObject& o) {
    editor.set_camera(o.x - 200, o.y - 200);
    return {o.x - editor.cam_x(), o.y - editor.cam_y()};
}

}  // namespace gruntz::test
