// The level editor without a window: document with undo (editor/level_document.h) and the editor itself, driven with
// mouse and keys (editor/level_editor.h).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "editor/level_editor.h"
#include "flow/keys.h"
#include "gfx/surface.h"
#include "made_up_files.h"
#include "made_up_level.h"
#include "mods/level_files.h"
#include "mods/mod_set.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

constexpr char kLevel[] = "AREA1/WORLDZ/LEVEL1.WWD";
constexpr int kWidth = 800, kHeight = 480;
constexpr ObjectKey kGrunt{1, 1};

LevelDocument small_document() {
    const std::vector<uint8_t> bytes = made_up_level();
    LevelDiff diff;
    diff.level = kLevel;
    return LevelDocument(WwdLevel::decode(ByteView{bytes.data(), bytes.size()}), diff);
}

std::string mods_dir() {
    const char* temp = std::getenv("TEMP");
    std::string dir = path_join(temp ? temp : ".", "mods-editor");
    std::remove(path_join(dir, "load_order.txt").c_str());
    std::remove(path_join(path_join(path_join(dir, "mine"), "levels"), "AREA1_WORLDZ_LEVEL1.diff").c_str());
    return dir;
}

// Mouse and keys of a user.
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
    void ctrl(int code) const {
        EditorInput in;
        in.keys = {code};
        in.ctrl = true;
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
        click(kWidth - 20, Inspector::kListTop + int(at - rows.begin()) * Inspector::kRowHeight + 4);
    }
};

// Moves the camera so that the object is in the picture, and says where.
std::pair<int, int> show(LevelEditor& editor, const WwdObject& o) {
    editor.set_camera(o.x - 200, o.y - 200);
    return {o.x - editor.cam_x(), o.y - editor.cam_y()};
}

}  // namespace

GRUNTZ_TEST(editor_document_undo_and_redo) {
    LevelDocument d = small_document();
    check(!d.modified() && !d.undo() && !d.redo(), "nothing to undo at the start");
    check(d.set_field(kGrunt, "x", "96") && d.set_field(kGrunt, "x", "112") && d.set_tile(2, 1, 45), "three changes");
    check(d.object(kGrunt)->x == 112 && d.tile(2, 1) == 45 && d.modified(), "the level shows them");
    check(d.undo() && d.tile(2, 1) == 1 && d.diff().tiles.empty(), "tile back, no trace in the diff");
    check(d.undo() && d.object(kGrunt)->x == 96, "one step back");
    check(d.undo() && d.object(kGrunt)->x == 80 && d.diff().empty() && !d.modified(), "back at the original");
    check(d.redo() && d.redo() && d.object(kGrunt)->x == 112, "and forward");
    check(d.set_field(kGrunt, "x", "80") && d.diff().empty(), "the original value is no difference");
    check(!d.redo(), "a new change ends the way forward");
    check(d.remove_object(kGrunt) && !d.object(kGrunt) && d.undo() && d.object(kGrunt), "removed and back");
}

GRUNTZ_TEST(editor_document_refuses_and_remembers_saving) {
    LevelDocument d = small_document();
    check(!d.set_field(kGrunt, "x", "abc") && !d.set_field(kGrunt, "x", "80") && !d.set_field(kGrunt, "colour", "1"),
          "no number, no change, no such value");
    check(!d.set_field({9, 1}, "x", "1") && !d.set_tile(8, 0, 1) && !d.set_tile(0, 0, 100000), "outside");
    check(!d.can_undo(), "nothing of it is a step");
    d.set_tile(0, 0, 5);
    d.mark_saved();
    check(!d.modified() && d.undo() && d.modified() && d.redo() && !d.modified(), "saved state found again");
    d.undo();
    d.set_tile(0, 0, 6);
    check(d.modified() && d.undo() && d.modified(), "the saved state is gone");
}

GRUNTZ_TEST_DATA(editor_changes_and_saves_an_object) {
    const GameData data(game_dir);
    const std::string dir = mods_dir();
    ObjectKey key;
    int x = 0;
    {
        LevelEditor editor(data, kLevel, {dir, "mine"}, {kWidth, kHeight});
        const Hand hand{editor};
        const auto& objects = editor.document().objects();
        const auto grunt = std::find_if(objects.begin(), objects.end(),
                                        [](const WwdObject& o) { return o.logic == "GruntStartingPoint"; });
        check(grunt != objects.end(), "level 1 has a grunt");
        x = grunt->x;
        const auto at = show(editor, *grunt);
        hand.click(at.first, at.second);
        for (int i = 0; i < 8 && editor.document().object(*editor.selection().object)->logic != "GruntStartingPoint";
             ++i)
            hand.click(at.first, at.second);
        key = *editor.selection().object;
        check(editor.document().object(key)->logic == "GruntStartingPoint", "a click selects the grunt");

        hand.click_row("x");
        const std::string wanted = std::to_string(x + 32);
        hand.keys(std::vector<int>(wanted.begin(), wanted.end()));
        hand.keys({key::Enter});
        check(editor.document().object(key)->x == x + 32, "typed value taken: " + editor.status());
        hand.ctrl('Z');
        check(editor.document().object(key)->x == x, "Ctrl+Z");
        hand.ctrl('Y');
        check(editor.document().object(key)->x == x + 32, "Ctrl+Y");
        hand.escape();
        check(!editor.quit(), "Esc asks before it throws changes away");
        hand.ctrl('S');
        check(!editor.document().modified(), "Ctrl+S: " + editor.status());
        hand.escape();
        check(editor.quit(), "Esc leaves");
    }
    const std::string text = format_diff(*read_level_diff(dir, "mine", kLevel));
    check(std::count(text.begin(), text.end(), '\n') == 4, "the mod holds one value and nothing else:\n" + text);
    const LevelEditor again(data, kLevel, {dir, "mine"}, {kWidth, kHeight});
    check(again.document().object(key)->x == x + 32 && !again.document().modified(), "opened again");
    check(ModSet::load(dir).level_diff(kLevel) == again.document().diff(), "the game reads the same");
}

GRUNTZ_TEST_DATA(editor_changes_a_tile_and_draws) {
    const GameData data(game_dir);
    LevelEditor editor(data, kLevel, {"", "mine"}, {kWidth, kHeight});
    const Hand hand{editor};
    editor.set_camera(0, 0);
    Surface before(kWidth, kHeight), after(kWidth, kHeight);
    hand.right_click(100, 100);
    check(editor.selection().tile == std::make_pair(3, 3), "a right click selects the tile");
    editor.draw(before);
    const int32_t old = *editor.document().tile(3, 3);
    hand.click_row("number");
    hand.keys({'9', '9', key::Back, key::Back, '1', '0', '1'});
    hand.keys({key::Tab});
    check(editor.document().tile(3, 3) == 101 && old != 101, "number typed: " + editor.status());
    editor.draw(after);
    const auto differs = [&](int x, int y) {
        return before.pixels()[y * kWidth + x] != after.pixels()[y * kWidth + x];
    };
    int changed = 0;
    for (int y = 98; y < 126; ++y)
        for (int x = 98; x < 126; ++x) changed += differs(x, y);
    check(changed > 100, "the picture shows the new tile: " + std::to_string(changed) + " pixels");
    hand.ctrl('S');
    check(editor.document().modified(), "without a folder nothing is saved: " + editor.status());
}
