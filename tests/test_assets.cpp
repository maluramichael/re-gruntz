// Leser gegen die echten Spieldaten (Gruntz 1.01: GRUNTZ.REZ 77.280.710 Byte, GRUNTZ.ZZZ, GRUNTZ.VRZ).
// Die Sollzahlen stammen aus einer Zählung der Verzeichnisse beim Aufbau (30.11.2026 auf dem Entwicklungsrechner).
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

#include "assets/animation.h"
#include "assets/image.h"
#include "assets/rez_archive.h"
#include "assets/world.h"
#include "check.h"
#include "core/file.h"
#include "re/inflate.h"
#include "scene/level_view.h"
#include "scene/sprite_cache.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

bool ends_with(const std::string& s, const char* suffix) {
    const std::string x(suffix);
    return s.size() >= x.size() && s.compare(s.size() - x.size(), x.size(), x) == 0;
}

std::string num(size_t v) {
    return std::to_string(v);
}

}  // namespace

GRUNTZ_TEST(core_text_file) {
    const char* temp = std::getenv("TEMP");
    const std::string path = path_join(temp ? temp : ".", "re-gruntz-test-text-file.txt");
    std::string text = "stale";
    check(write_text_file(path, "a\nb\n") && read_text_file(path, text) && text == "a\nb\n",
          "text file round trip: " + text);
    write_file(path, {'a', '\r', '\n', 'b'});
    read_text_file(path, text);
#ifdef _WIN32
    check(text == "a\nb", "Windows line ends are translated: " + text);
#else
    check(text == "a\r\nb", "line ends stay as they are: " + text);
#endif
    check(!write_text_file(path_join(path, "below"), "x"), "a file below a file cannot be written: " + path);
    std::remove(path.c_str());
    check(!read_text_file(path, text), "missing file is reported: " + path);
}

GRUNTZ_TEST(inflate_known_vector) {
    // zlib.compress(b"Gruntz! " * 40 + bytes(range(256)), 9) aus Python: dynamische Huffman-Codes und Rückverweise.
    static const uint8_t packed[] = {
        0x78, 0xda, 0x73, 0x2f, 0x2a, 0xcd, 0x2b, 0xa9, 0x52, 0x54, 0x70, 0x1f, 0xa5, 0xc9, 0xa2, 0x19, 0x18, 0x99,
        0x98, 0x59, 0x58, 0xd9, 0xd8, 0x39, 0x38, 0xb9, 0xb8, 0x79, 0x78, 0xf9, 0xf8, 0x05, 0x04, 0x85, 0x84, 0x45,
        0x44, 0xc5, 0xc4, 0x25, 0x24, 0xa5, 0xa4, 0x65, 0x64, 0xe5, 0xe4, 0x15, 0x14, 0x95, 0x94, 0x55, 0x54, 0xd5,
        0xd4, 0x35, 0x34, 0xb5, 0xb4, 0x75, 0x74, 0xf5, 0xf4, 0x0d, 0x0c, 0x8d, 0x8c, 0x4d, 0x4c, 0xcd, 0xcc, 0x2d,
        0x2c, 0xad, 0xac, 0x6d, 0x6c, 0xed, 0xec, 0x1d, 0x1c, 0x9d, 0x9c, 0x5d, 0x5c, 0xdd, 0xdc, 0x3d, 0x3c, 0xbd,
        0xbc, 0x7d, 0x7c, 0xfd, 0xfc, 0x03, 0x02, 0x83, 0x82, 0x43, 0x42, 0xc3, 0xc2, 0x23, 0x22, 0xa3, 0xa2, 0x63,
        0x62, 0xe3, 0xe2, 0x13, 0x12, 0x93, 0x92, 0x53, 0x52, 0xd3, 0xd2, 0x33, 0x32, 0xb3, 0xb2, 0x73, 0x72, 0xf3,
        0xf2, 0x0b, 0x0a, 0x8b, 0x8a, 0x4b, 0x4a, 0xcb, 0xca, 0x2b, 0x2a, 0xab, 0xaa, 0x6b, 0x6a, 0xeb, 0xea, 0x1b,
        0x1a, 0x9b, 0x9a, 0x5b, 0x5a, 0xdb, 0xda, 0x3b, 0x3a, 0xbb, 0xba, 0x7b, 0x7a, 0xfb, 0xfa, 0x27, 0x4c, 0x9c,
        0x34, 0x79, 0xca, 0xd4, 0x69, 0xd3, 0x67, 0xcc, 0x9c, 0x35, 0x7b, 0xce, 0xdc, 0x79, 0xf3, 0x17, 0x2c, 0x5c,
        0xb4, 0x78, 0xc9, 0xd2, 0x65, 0xcb, 0x57, 0xac, 0x5c, 0xb5, 0x7a, 0xcd, 0xda, 0x75, 0xeb, 0x37, 0x6c, 0xdc,
        0xb4, 0x79, 0xcb, 0xd6, 0x6d, 0xdb, 0x77, 0xec, 0xdc, 0xb5, 0x7b, 0xcf, 0xde, 0x7d, 0xfb, 0x0f, 0x1c, 0x3c,
        0x74, 0xf8, 0xc8, 0xd1, 0x63, 0xc7, 0x4f, 0x9c, 0x3c, 0x75, 0xfa, 0xcc, 0xd9, 0x73, 0xe7, 0x2f, 0x5c, 0xbc,
        0x74, 0xf9, 0xca, 0xd5, 0x6b, 0xd7, 0x6f, 0xdc, 0xbc, 0x75, 0xfb, 0xce, 0xdd, 0x7b, 0xf7, 0x1f, 0x3c, 0x7c,
        0xf4, 0xf8, 0xc9, 0xd3, 0x67, 0xcf, 0x5f, 0xbc, 0x7c, 0xf5, 0xfa, 0xcd, 0xdb, 0x77, 0xef, 0x3f, 0x7c, 0xfc,
        0xf4, 0xf9, 0xcb, 0xd7, 0x6f, 0xdf, 0x7f, 0xfc, 0xfc, 0xf5, 0xfb, 0xcf, 0xdf, 0x7f, 0xff, 0x01, 0xb0, 0x10,
        0xef, 0x39};
    const std::vector<uint8_t> out = re::zlib_decompress(ByteView(packed, sizeof(packed)));
    bool same = out.size() == 576;
    for (size_t i = 0; same && i < 320; ++i) same = out[i] == uint8_t("Gruntz! "[i % 8]);
    for (size_t i = 0; same && i < 256; ++i) same = out[320 + i] == uint8_t(i);
    check(same, "zlib-Testvektor entpackt (576 Byte, Adler-32 geprüft)");
}

GRUNTZ_TEST_DATA(rez_directories) {
    const GameData data(game_dir);
    check(data.rez().entries().size() == 21303,
          "GRUNTZ.REZ: 21303 Dateien (gelesen " + num(data.rez().entries().size()) + ")");
    check(data.patch() && data.patch()->entries().size() == 7, "GRUNTZ.ZZZ: 7 Level des Patches 1.01");
    check(data.voices() && data.voices()->entries().size() == 1517, "GRUNTZ.VRZ: 1517 Sprachdateien");
    std::map<std::string, size_t> ext;
    for (const RezEntry& e : data.rez().entries()) ++ext[e.name.substr(e.name.rfind('.') + 1)];
    check(ext["PID"] == 19953 && ext["ANI"] == 660 && ext["WWD"] == 54 && ext["PAL"] == 36,
          "Endungen: 19953 PID, 660 ANI, 54 WWD, 36 PAL");
    const RezEntry* l29 = data.find("area8\\worldz\\level29.wwd");
    check(l29 && data.patch()->find("AREA8/WORLDZ/LEVEL29.WWD") == l29,
          "LEVEL29 kommt aus dem Patch (Groß/klein und \\ egal)");
    check(data.find("VOICES/SECRETSPOT/SECRETSPOTE.WAV") != nullptr, "Sprachausgabe aus GRUNTZ.VRZ auffindbar");
    check(data.list("AREA1/WORLDZ").size() == 9, "AREA1/WORLDZ: 9 Level");
}

GRUNTZ_TEST_DATA(all_images_decode) {
    const GameData data(game_dir);
    size_t ok = 0, failed = 0, with_palette = 0;
    std::string first_error;
    for (const RezEntry& e : data.rez().entries()) {
        if (!ends_with(e.name, ".PID")) continue;
        try {
            const PidImage img = PidImage::decode(data.rez().data(e));
            if (img.has_palette) ++with_palette;
            ++ok;
        } catch (const std::exception& ex) {
            if (first_error.empty()) first_error = e.path + ": " + ex.what();
            ++failed;
        }
    }
    check(failed == 0 && ok == 19953, "alle 19953 PIDs lesbar (" + num(failed) + " Fehler) " + first_error);
    check(with_palette == 19793, "19793 PIDs mit eigener Palette (gezählt " + num(with_palette) + ")");

    const PidImage tile = PidImage::decode(data.load("AREA1/TILEZ/ACTION/157.PID"));
    check(tile.width == 32 && tile.height == 32 && tile.has_palette, "Kachel 157 in AREA1: 32x32 mit Palette");
    const Palette tool = Palette::decode(data.load("GRUNTZ/PALETTEZ/GREENTOOL.PAL"));
    check(data.load("GRUNTZ/PALETTEZ/GREENTOOL.PAL").size == 768, "GREENTOOL.PAL ist 768 Byte");
    (void)tool;
}

GRUNTZ_TEST_DATA(all_animations_decode) {
    const GameData data(game_dir);
    size_t ok = 0, failed = 0, events = 0;
    std::string first_error;
    for (const RezEntry& e : data.rez().entries()) {
        if (!ends_with(e.name, ".ANI")) continue;
        try {
            const Animation a = Animation::decode(data.rez().data(e));
            for (const AnimationFrame& f : a.frames)
                if (!f.event.empty()) ++events;
            if (!a.frames.empty())
                ++ok;
            else if (first_error.empty())
                first_error = e.path + ": keine Bilder";
        } catch (const std::exception& ex) {
            if (first_error.empty()) first_error = e.path + ": " + ex.what();
            ++failed;
        }
    }
    check(failed == 0 && ok == 660, "alle 660 ANIs lesbar mit Bildern (" + num(ok) + " ok) " + first_error);
    check(events > 0, "Bilder mit Ereignis (Ton) gefunden: " + num(events));
}

GRUNTZ_TEST_DATA(all_levels_decode) {
    const GameData data(game_dir);
    size_t ok = 0, two_planes = 0;
    std::string first_error;
    for (const RezArchive* archive : {&data.rez(), data.patch()}) {
        for (const RezEntry& e : archive->entries()) {
            if (!ends_with(e.name, ".WWD")) continue;
            try {
                const WwdLevel w = WwdLevel::decode(archive->data(e));
                if (w.planes.size() == 2) ++two_planes;
                ++ok;
            } catch (const std::exception& ex) {
                if (first_error.empty()) first_error = e.path + ": " + ex.what();
            }
        }
    }
    check(ok == 61, "alle 61 Level (54 + 7 Patch) lesbar (" + num(ok) + ") " + first_error);
    check(two_planes > 0, "Level mit Hintergrundebene: " + num(two_planes));

    const WwdLevel l1 = WwdLevel::decode(data.load("AREA1/WORLDZ/LEVEL1.WWD"));
    const WwdPlane& p = l1.main_plane();
    check(l1.name == "Gruntz - Level Set 1" && l1.start_x == 460 && l1.start_y == 460,
          "LEVEL1: Name und Start 460/460");
    check(p.name == "Action" && p.tiles_x == 32 && p.tiles_y == 32 && p.tile_width == 32,
          "LEVEL1: Ebene Action, 32x32 Kacheln zu 32 Pixeln");
    check(p.objects.size() == 166 && p.objects[0].logic == "GruntStartingPoint",
          "LEVEL1: 166 Objekte, erstes ist GruntStartingPoint");
    check(l1.resolve_image_set("LEVEL_TREE1") == "AREA1/IMAGEZ/TREE1", "Bildverweis LEVEL_TREE1 -> AREA1/IMAGEZ/TREE1");
}

GRUNTZ_TEST_DATA(level_view_resolves_images) {
    const GameData data(game_dir);
    SpriteCache sprites(data);
    size_t missing_tiles = 0, unresolved = 0, visible = 0;
    std::map<std::string, size_t> unresolved_refs;
    for (const RezEntry& e : data.rez().entries()) {
        if (!ends_with(e.name, ".WWD")) continue;
        const WwdLevel w = WwdLevel::decode(data.data(*data.find(e.path)));
        const LevelView view(sprites, w);
        missing_tiles += view.missing_tiles();
        unresolved += view.unresolved_objects();
        visible += view.object_count();
        if (view.unresolved_objects())
            for (const WwdObject& o : w.main_plane().objects) {
                const std::string set = w.resolve_image_set(o.image_set);
                if (!o.image_set.empty() && !is_editor_only_image(set) && !sprites.frame(set, o.i))
                    ++unresolved_refs[o.image_set];
            }
    }
    check(missing_tiles == 0, "alle Kacheln aller Level vorhanden (" + num(missing_tiles) + " fehlen)");
    std::string list;
    for (const auto& kv : unresolved_refs) list += " " + kv.first + "(" + num(kv.second) + ")";
    std::printf("     sichtbare Objekte %zu, ohne Bild %zu:%s\n", visible, unresolved, list.c_str());
    check(sprites.failures() == 0, "kein Bild im Cache unlesbar");
}
