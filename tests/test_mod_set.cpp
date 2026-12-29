// Mods without game data (mods/mod_set.h, assets/overlay.h, assets/png.h): load order, conflicts, what is left out, and
// the files as an archive. What mods do in the game: test_mods_game.cpp.
#ifndef _WIN32
#include <sys/stat.h>
#endif
#include <string>
#include <vector>

#include "app.h"
#include "assets/overlay.h"
#include "assets/png.h"
#include "check.h"
#include "gfx/surface.h"
#include "mods/mod_set.h"
#include "mods/mod_text.h"
#include "mods_fixture.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

constexpr bool kHidden = true, kPlayed = false;

// 2 x 2 pixels, RGBA: red, half green / clear, blue. Written with zlib level 9.
constexpr unsigned char kSmallPng[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00,
    0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0x08, 0x06, 0x00, 0x00, 0x00, 0x72, 0xb6, 0x0d, 0x24, 0x00,
    0x00, 0x00, 0x19, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0xf8, 0xcf, 0xc0, 0xf0, 0x1f, 0x08, 0x1b,
    0x98, 0x18, 0x19, 0x18, 0x18, 0x19, 0x18, 0xff, 0xd7, 0x03, 0x00, 0x32, 0x86, 0x05, 0x01, 0xe1, 0xa7,
    0x78, 0x5b, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};

ByteView small_png() {
    return {kSmallPng, sizeof(kSmallPng)};
}

}  // namespace

GRUNTZ_TEST(mods_load_order_lines) {
    const std::vector<LoadLine> lines = parse_load_order("top\r\n# off\n\n  spaced \nTOP\n../out\nC:\\x\n#\n.hidden\n");
    check(lines.size() == 3, "three folders: " + std::to_string(lines.size()));
    if (lines.size() != 3) return;
    check(lines[0].folder == "top" && lines[0].enabled, "a line is a folder, the second TOP does not count");
    check(lines[1].folder == "off" && !lines[1].enabled, "# folder is switched off");
    check(lines[2].folder == "spaced", "blanks around the name");
}

GRUNTZ_TEST(mods_upper_line_wins_and_conflicts_are_named) {
    const std::string dir = test::fresh_mods("order");
    test::write_mod(dir, "a",
                    {{"mod.ini", "[mod]\nname = Mod A\nversion = 1.2\n"},
                     {"data/game/imagez/coin.pid", "A"},
                     {"data/GAME/SOUNDZ/ONLYA.WAV", "a"},
                     {"texts.txt", "33068 = From A\n7 = \xC3\xA4\\nb\n# 8 = x\n"}});
    test::write_mod(dir, "b",
                    {{"data/GAME/IMAGEZ/COIN.PNG", "B"},
                     {"data/.DS_Store", "x"},
                     {"readme.txt", "no game file"},
                     {"texts.txt",
                      "\xEF\xBB\xBF"
                      "33068 = From B\n"}});
    test::write_text(path_join(dir, kLoadOrderFile), "b\na\n");
    const ModSet set = ModSet::load(dir);
    const GameOverlay& overlay = set.overlay();
    check(set.mods().size() == 2 && set.label() == "b, Mod A 1.2", "both active: " + set.label());
    check(overlay.files.size() == 2, "two archive files, nothing else: " + std::to_string(overlay.files.size()));
    check(test::read_text(overlay.files.at("GAME/IMAGEZ/COIN.PID")) == "B",
          "the upper line wins, .PNG stands for .PID");
    check(overlay.texts.at(33068) == "From B" && overlay.texts.at(7) == "\xE4\nb",
          "texts: upper line, code, line break");
    check(overlay.texts.size() == 2, "a line with # is no text");
    check(set.conflicts().size() == 2 && set.conflicts()[0].winner == "b" && set.conflicts()[0].loser == "Mod A",
          "a conflict for the file and one for the text");

    const ModSet turned = ModSet::build(dir, {{"a"}, {"b"}});
    check(test::read_text(turned.overlay().files.at("GAME/IMAGEZ/COIN.PID")) == "A", "order turned around");
    const ModSet one = ModSet::build(dir, {{"b", false}, {"a"}});
    check(one.mods().size() == 1 && one.conflicts().empty(), "a mod that is off takes no part");
}

GRUNTZ_TEST(mods_that_do_not_fit_are_left_out) {
    const std::string dir = test::fresh_mods("unfit");
    test::write_mod(dir, "future", {{"mod.ini", "[mod]\nmin_engine = 99.0\n"}, {"data/X.WAV", "x"}});
    test::write_mod(dir, "newapi", {{"mod.ini", "[mod]\nscript = m.lua\napi = 99\n"}, {"m.lua", ""}});
    test::write_mod(dir, "noscript", {{"mod.ini", "[mod]\nscript = gone.lua\napi = 1\n"}, {"data/Y.WAV", "y"}});
    const ModSet set = ModSet::build(dir, {{"future"}, {"newapi"}, {"gone"}, {"noscript"}, {"../unfit"}});
    check(set.skipped().size() == 4,
          "newer engine, newer api, no folder, bad name: " + std::to_string(set.skipped().size()));
    check(set.mods().size() == 1 && !set.mods()[0].script_ok && set.overlay().files.count("Y.WAV") == 1,
          "a missing script leaves the files of the mod in place");
    check(ModSet::load(path_join(dir, "nothing-here")).empty(), "no mods folder, no mods");
}

#ifndef _WIN32
GRUNTZ_TEST(mods_files_that_cannot_be_read) {
    const std::string dir = test::fresh_mods("locked");
    test::write_mod(dir, "m", {{"mod.ini", "[mod]\nname = M\n"}, {"texts.txt", "7 = x\n"}, {"data/X.WAV", "x"}});
    for (const char* const file : {"m/mod.ini", "m/texts.txt"}) chmod(path_join(dir, file).c_str(), 0);
    const ModSet set = ModSet::build(dir, {{"m"}});
    check(set.label() == "m" && set.overlay().texts.empty() && set.overlay().files.size() == 1,
          "they count as empty, the rest of the mod works: " + set.label());
    for (const char* const file : {"m/mod.ini", "m/texts.txt"}) chmod(path_join(dir, file).c_str(), 0600);
}
#endif

GRUNTZ_TEST(mods_overlay_reads_like_an_archive) {
    const std::string dir = test::fresh_mods("overlay");
    test::write_text(path_join(dir, "one"), "1");
    test::write_text(path_join(dir, "empty"), "");
    const OverlayFiles files({{"GAME/A/ONE.PID", path_join(dir, "one")},
                              {"GAME/A/EMPTY.PID", path_join(dir, "empty")},
                              {"GAME/AB/TWO.PID", path_join(dir, "one")},
                              {"GAME/A/GONE.PID", path_join(dir, "gone")}});
    const RezEntry* const one = files.find("game\\a\\one.pid");
    check(one && files.owns(*one) && files.data(*one).size == 1 && files.data(*one)[0] == '1', "found and read");
    check(!files.find("GAME/A/GONE.PID"), "a file that cannot be opened leaves the original in place");
    check(files.list("GAME/A").size() == 2 && files.list("GAME").empty(), "only the files of the folder itself");
    check(files.has_directory("GAME/A") && files.has_directory("GAME") && !files.has_directory("GAME/A/ONE.PID"),
          "folders");
    const RezEntry foreign;
    check(!files.owns(foreign), "an entry of an archive is not ours");
}

GRUNTZ_TEST(mods_png_pictures) {
    check(is_png(small_png()) && !is_png({}), "signature");
    const PngImage image = decode_png(small_png());
    const std::vector<uint8_t> wanted = {255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 0, 0, 0, 0, 255, 255};
    check(image.width == 2 && image.height == 2 && image.rgba == wanted, "pixels, second row with a filter");
    Sprite sprite = Sprite::from_png(image, -3, 4);
    check(sprite.offset_x == -3 && sprite.offset_y == 4 && sprite.pixels[0] == rgb(255, 0, 0), "anchor and colour");
    check(sprite.opaque[2] == 0 && sprite.alpha[1] == 128, "clear and half clear pixels");
    sprite.fade(50);
    check(sprite.alpha[0] == 127 && sprite.alpha[1] == 64, "fading");

    // Every cut and every changed byte either reads or throws, never more.
    std::vector<uint8_t> bytes(small_png().begin(), small_png().end());
    size_t refused = 0;
    for (size_t i = 0; i < bytes.size(); ++i) {
        std::vector<uint8_t> broken = bytes;
        broken[i] ^= 0xff;
        for (const ByteView view : {ByteView{bytes.data(), i}, ByteView{broken.data(), broken.size()}}) {
            try {
                decode_png(view);
            } catch (const std::exception&) {
                ++refused;
            }
        }
    }
    check(refused > bytes.size(), "broken pictures are refused: " + std::to_string(refused));
}

GRUNTZ_TEST(mods_font_text) {
    check(utf8_to_font_text("a\xC3\xA4\xC3\x9F") == "a\xE4\xDF", "Latin letters keep their code");
    check(utf8_to_font_text("\xE2\x82\xAC!\xC3") == "?!?", "other characters and a cut one become ?");
}

GRUNTZ_TEST(mods_only_in_runs_that_are_played) {
    Options o;
    check(mods_folder(o, kHidden).empty(), "a hidden run has no mods");
    o.mods_dir = "other";
    check(mods_folder(o, kHidden) == "other", "unless it asks for them");
    o.showcase = true;
    check(mods_folder(o, kPlayed).empty(), "never in the showcase");
    for (std::string Options::* const run : {&Options::record, &Options::replay}) {
        Options compared;
        compared.*run = "file";
        check(mods_folder(compared, kPlayed).empty(), "not while recording or playing back");
    }
    o = Options();
    o.mods_dir = "none";
    check(mods_folder(o, kPlayed).empty(), "-mods none");
}
