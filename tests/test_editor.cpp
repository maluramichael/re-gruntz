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
#include "editor_hand.h"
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
constexpr int kWidth = kEditorWidth, kHeight = kEditorHeight;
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

GRUNTZ_TEST(editor_document_joins_steps) {
    LevelDocument d = small_document();
    d.set_tile(0, 0, 9);
    const size_t first = d.steps_done();
    WwdObject coin;
    coin.logic = "InGameIcon";
    coin.x = 48;
    const auto key = d.add_object(coin);
    check(key && key->id == kFirstNewObject && d.object(*key)->x == 48, "a new object has an id of its own");
    d.set_field(*key, "x", "80");
    d.set_tile(1, 1, 5);
    d.set_tile(1, 1, 6);
    d.mark_saved();
    d.join_steps(first);
    check(!d.modified() && d.tile(1, 1) == 6 && d.object(*key)->x == 80, "joined, nothing else changes");
    check(d.undo() && !d.object(*key) && d.tile(1, 1) == 1 && d.diff().tiles.size() == 1, "one undo for all of it");
    check(d.modified() && d.redo() && d.object(*key)->x == 80 && d.tile(1, 1) == 6 && !d.modified(), "and one redo");
    check(d.undo() && d.undo() && d.diff().empty() && !d.undo(), "the step before is still there");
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
        hand.click(at.x, at.y);
        for (int i = 0; i < 8 && editor.document().object(*editor.selection().object)->logic != "GruntStartingPoint";
             ++i)
            hand.click(at.x, at.y);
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
