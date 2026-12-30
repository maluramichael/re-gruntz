// Mods: the differences to an original level (mods/level_diff.h), the folder with the mods (mods/mod_set.h), and that
// the game uses them only where it should.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

#include "app.h"
#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "flow/session.h"
#include "made_up_files.h"
#include "made_up_level.h"
#include "mods/level_files.h"
#include "mods/mod_set.h"
#include "mods/object_fields.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

constexpr bool kHiddenRun = true, kVisibleRun = false;
constexpr char kLevel[] = "AREA1/WORLDZ/LEVEL1.WWD";

WwdLevel small_level() {
    const std::vector<uint8_t> bytes = made_up_level();
    return WwdLevel::decode(ByteView{bytes.data(), bytes.size()});
}

LevelDiff diff_of(const std::string& lines) {
    return parse_diff("re-gruntz level diff 1\nlevel " + std::string(kLevel) + "\n" + lines);
}

bool refused(const std::string& text) {
    try {
        parse_diff(text);
        return false;
    } catch (const std::runtime_error&) {
        return true;
    }
}

void write_text(const std::string& path, const std::string& text) {
    write_file(path, std::vector<uint8_t>(text.begin(), text.end()));
}

std::string text_of(const std::string& path) {
    const std::vector<uint8_t> bytes = read_file(path);
    return std::string(bytes.begin(), bytes.end());
}

// An empty mods folder below the temporary one: earlier files of the named mods are gone.
std::string mods_folder_for(const char* name, const std::vector<std::string>& mods) {
    const char* temp = std::getenv("TEMP");
    std::string dir = path_join(temp ? temp : ".", name);
    check(make_directory(dir), "folder for mods");
    std::remove(path_join(dir, "load_order.txt").c_str());
    for (const std::string& mod : mods) {
        const std::string levels = path_join(path_join(dir, mod), "levels");
        for (const std::string& file : list_files(levels, "*.diff")) std::remove(path_join(levels, file).c_str());
        std::remove(path_join(path_join(dir, mod), "mod.ini").c_str());
    }
    return dir;
}

std::vector<std::string> level_paths(const GameData& data) {
    std::vector<std::string> paths;
    for (const RezArchive* archive : {&data.rez(), data.patch()}) {
        if (!archive) continue;
        for (const RezEntry& e : archive->entries())
            if (e.path.size() > 4 && e.path.compare(e.path.size() - 4, 4, ".WWD") == 0) paths.push_back(e.path);
    }
    std::sort(paths.begin(), paths.end());
    paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
    return paths;
}

}  // namespace

GRUNTZ_TEST(mods_diff_changes_a_level) {
    WwdLevel original = small_level();
    original.main_plane().objects.push_back(original.main_plane().objects[0]);  // the same id twice
    const LevelDiff diff = diff_of(
        "tile 2 3 = 45\n"
        "object 1#2 x = 96\n"
        "object 1#2 logic = Brickz\n"
        "add 1000000\n"
        "object 1000000 user_flags = 0x10\n"
        "tile 99 0 = 1\n"
        "object 55 x = 1\n");
    const PatchedLevel patched = apply_diff(original, diff);
    const WwdPlane& plane = patched.level.main_plane();
    check(plane.tiles[size_t(3 * plane.tiles_x + 2)] == 45, "tile changed");
    check(plane.objects.size() == 3 && plane.objects[0].x == 80 && plane.objects[1].x == 96, "second object changed");
    check(plane.objects[1].logic == "Brickz" && plane.objects[2].user_flags == 0x10, "text and flags changed");
    check(patched.keys.size() == 3 && key_text(patched.keys[1]) == "1#2", "the objects keep their names");
    check(patched.skipped == 2, "a tile and an object that are not there are skipped");
    check(apply_diff(original, diff_of("remove 1\n")).level.main_plane().objects.size() == 1, "object removed");
    check(parse_diff(format_diff(diff)) == diff, "written and read again");
}

GRUNTZ_TEST(mods_diff_refuses_broken_files) {
    const std::string head = "re-gruntz level diff 1\nlevel A.WWD\n";
    check(!refused(head) && refused("") && refused("level A.WWD\n") && refused("re-gruntz level diff 1\n"), "head");
    for (const char* line :
         {"tile 1 = 5", "tile -1 0 = 5", "tile 1 1 = 100000", "tile 1 1 = x", "tile 5000 1 = 1", "object 1 colour = 3",
          "object 1 x = 99999999", "object 1 x =", "object x x = 1", "object 1#0 x = 1", "add 5", "add 1000000#2",
          "nonsense", "original 123456789", "object 1 user_flags = -1", "object 1 logic = \x01"})
        check(refused(head + line), std::string("refused: ") + line);
    check(refused(head + "object 1 name = " + std::string(500, 'a')), "text too long");
    std::string many = head;
    for (int i = 0; i <= 10000; ++i) many += "add " + std::to_string(kFirstNewObject + i) + "\n";
    check(refused(many), "too many new objects");
}

GRUNTZ_TEST(mods_merge_top_wins) {
    const LevelDiff bottom =
        diff_of("tile 0 0 = 5\ntile 1 0 = 5\nobject 1 x = 5\nobject 1 y = 5\nadd 1000000\nobject 1000000 x = 5\n");
    const LevelDiff top = diff_of("tile 1 0 = 7\nobject 1 y = 7\nadd 1000000\nobject 1000000 x = 7\n");
    const LevelDiff both = merge_diffs(bottom, top);
    const LevelDiff expected = diff_of(
        "tile 0 0 = 5\ntile 1 0 = 7\nobject 1 x = 5\nobject 1 y = 7\n"
        "add 1000000\nobject 1000000 x = 7\nadd 1000001\nobject 1000001 x = 5\n");
    check(both == expected, "changes of both, the top one wins, both new objects:\n" + format_diff(both));
    check(diff_fingerprint(both) != diff_fingerprint(top) && diff_fingerprint(LevelDiff()) == 0, "fingerprints");
}

GRUNTZ_TEST(mods_diffs_that_collide) {
    const LevelDiff diff = diff_of("tile 1 0 = 7\nobject 1 y = 7\nremove 2\nadd 1000000\n");
    for (const char* line : {"tile 1 0 = 8", "object 1 y = 8", "object 2 x = 8", "remove 1"})
        check(diffs_collide(diff, diff_of(line)) && diffs_collide(diff_of(line), diff), std::string("yes: ") + line);
    for (const char* line : {"tile 1 0 = 7", "tile 0 1 = 8", "object 1 x = 8", "remove 2", "add 1000000"})
        check(!diffs_collide(diff, diff_of(line)), std::string("no: ") + line);
    LevelDiff other = diff_of("tile 1 0 = 8");
    other.level = "AREA1/WORLDZ/LEVEL2.WWD";
    check(!diffs_collide(diff, other), "another level");
}

GRUNTZ_TEST(mods_folder_and_load_order) {
    const std::string dir = mods_folder_for("mods-order", {"one", "two", "off", "broken"});
    check(ModSet::load(dir).mods().empty(), "no load order, no mods");
    write_level_diff(dir, "one", diff_of("tile 0 0 = 1\ntile 1 0 = 1\n"));
    write_level_diff(dir, "two", diff_of("tile 1 0 = 2\n"));
    write_level_diff(dir, "off", diff_of("tile 2 0 = 3\n"));
    write_level_diff(dir, "broken", diff_of("tile 3 0 = 4\n"));
    check(text_of(path_join(dir, "load_order.txt")) == "broken\noff\ntwo\none\n", "a new mod gets the top line");
    write_text(path_join(path_join(path_join(dir, "broken"), "levels"), "AREA1_WORLDZ_LEVEL1.diff"), "no diff");
    write_text(path_join(dir, "load_order.txt"), "# off\n\nbroken\ntwo\r\n../one\nmissing\none\nbroken\n");

    const ModSet set = ModSet::load(dir);
    check(set.mods().size() == 3, "off, outside, missing and twice are left out: " + std::to_string(set.mods().size()));
    check(set.mods()[1].name == "two", "mod.ini is read");
    const LevelDiff diff = set.level_diff("area1/worldz/level1.wwd");
    check(diff.tiles == diff_of("tile 0 0 = 1\ntile 1 0 = 2\n").tiles, "top wins, a broken diff is skipped");
    check(set.level_diff("AREA1/WORLDZ/LEVEL2.WWD").empty(), "other levels stay original");
    check(set.conflicts().size() == 1 && set.conflicts()[0].file == kLevel && set.conflicts()[0].winner == "two",
          "the launcher names the level both change");

    write_level_diff(dir, "off", diff_of("tile 2 0 = 4\n"));
    check(text_of(path_join(dir, "load_order.txt")).compare(0, 5, "# off") == 0, "saving does not switch a mod on");
    LevelDiff nothing;
    nothing.level = kLevel;
    write_level_diff(dir, "two", nothing);
    check(!read_level_diff(dir, "two", kLevel), "no change left: the file is gone");
    check(valid_mod_folder("my-mod_2") && !valid_mod_folder("../x") && !valid_mod_folder("a b") &&
              !valid_mod_folder("") && !valid_mod_folder("con"),
          "names for mod folders");
}

GRUNTZ_TEST(mods_only_where_wanted) {
    Options o;
    check(!mods_folder(o, kVisibleRun).empty(), "a normal game reads the mods beside the program");
    check(mods_folder(o, kHiddenRun).empty(), "a hidden run does not");
    o.solve = true;
    check(mods_folder(o, kVisibleRun).empty(), "the autopilot does not");
    o.mods_dir = "somewhere";
    check(mods_folder(o, kHiddenRun) == "somewhere", "-mods counts everywhere");
}

GRUNTZ_TEST_DATA(mods_diff_of_every_original_level) {
    const GameData data(game_dir);
    const std::vector<std::string> paths = level_paths(data);
    check(paths.size() >= 50, "levels: " + std::to_string(paths.size()));
    size_t failed = 0;
    for (const std::string& path : paths) {
        const WwdLevel original = load_level(data, path);
        LevelDiff diff;
        diff.level = path;
        diff.original = level_checksum(original);
        diff.tiles[{0, 0}] = 1;
        const PatchedLevel same = apply_diff(original, LevelDiff());
        const ObjectKey last = same.keys.back();
        diff.objects[last].fields["points"] = "7";
        const LevelDiff again = parse_diff(format_diff(diff));
        const PatchedLevel patched = apply_diff(original, again);
        WwdLevel expected = original;
        expected.main_plane().tiles[0] = 1;
        expected.main_plane().objects.back().points = 7;
        if (level_checksum(same.level) != diff.original || again != diff || patched.skipped ||
            level_checksum(patched.level) != level_checksum(expected))
            ++failed;
    }
    check(failed == 0, "levels that differ after saving and loading: " + std::to_string(failed));
}

GRUNTZ_TEST_DATA(mods_in_the_game) {
    const GameData data(game_dir);
    const std::string dir = mods_folder_for("mods-game", {"moved"});
    const std::string save = path_join(dir, "save.txt");
    const WwdLevel original = load_level(data, kLevel);
    LevelDiff diff = diff_of("tile 0 0 = 3\n");
    diff.original = level_checksum(original);
    write_level_diff(dir, "moved", diff);

    Session plain(data, 640, 480, nullptr);
    plain.start_level(kLevel);
    check(plain.level() && level_checksum(plain.level()->level()) == diff.original, "without mods the original level");
    plain.set_save_file(save);
    check(plain.save_game() && plain.load_game(), "original saves load");

    Session modded(data, 640, 480, nullptr);
    modded.set_mods(ModSet::load(dir));
    modded.start_level(kLevel);
    check(modded.level() && modded.level()->level().main_plane().tiles[0] == 3, "the game plays the changed level");
    modded.set_save_file(save);
    check(!modded.load_game() && modded.level(), "a save without the mod is refused, the level goes on");
    check(modded.save_game() && modded.load_game(), "a save with the mod loads");
    check(!plain.load_game(), "and not without it");
}
