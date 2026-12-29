#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"

namespace gruntz {

class GameData;

struct WwdRect {
    int32_t left = 0, top = 0, right = 0, bottom = 0;
};

// Objekt eines Levels (Logik wie "EyeCandy", "Brickz", "GruntStartingPoint" plus Bild und Werte).
// Fester Teil 284 Byte, danach Name, Logik, Bild und Ton mit den Längen aus dem Kopf (ohne Nullbyte).
// Feldnamen aus OpenClaw libwap/libwap.h (WwdObject), die Gruntz-Bedeutung einzelner Felder
// (powerup = Werkzeug/Spielzeug, points = Team u. a.) steht in Dizgruntled client/src/logic und ist noch nicht
// übernommen.
struct WwdObject {
    int32_t id = 0;
    std::string name, logic, image_set, sound;
    int32_t x = 0, y = 0, z = 0, i = 0;
    uint32_t add_flags = 0, dynamic_flags = 0, draw_flags = 0, user_flags = 0;
    int32_t score = 0, points = 0, powerup = 0, damage = 0, smarts = 0, health = 0;
    WwdRect move_rect, hit_rect, attack_rect, clip_rect, user_rect1, user_rect2;
    int32_t user_values[8] = {};
    int32_t min_x = 0, min_y = 0, max_x = 0, max_y = 0;
    int32_t speed_x = 0, speed_y = 0, tweak_x = 0, tweak_y = 0;
    int32_t counter = 0, speed = 0, width = 0, height = 0;
    int32_t direction = 0, face_dir = 0, time_delay = 0, frame_delay = 0;
    uint32_t object_type = 0, hit_type_flags = 0;
    int32_t move_res_x = 0, move_res_y = 0;

    enum DrawFlags : uint32_t { kNoDraw = 1, kMirror = 2, kInvert = 4, kFlash = 8 };
};

// Ebene: Kachelraster plus Objekte. Gruntz hat eine Ebene "Action" oder zusätzlich eine
// Hintergrundebene davor in der Datei (18 der 54 Level, belegt).
struct WwdPlane {
    enum Flags : uint32_t { kMainPlane = 1, kNoDraw = 2, kWrapX = 4, kWrapY = 8, kAutoTileSize = 16 };
    static constexpr int32_t kEmptyTile = -1;  // belegt: 8.585 Kacheln mit -1, sonst Nummern unter 2000

    std::string name;
    uint32_t flags = 0;
    int32_t pixel_width = 0, pixel_height = 0;
    int32_t tile_width = 0, tile_height = 0;
    int32_t tiles_x = 0, tiles_y = 0;
    int32_t move_percent_x = 100, move_percent_y = 100;
    uint32_t fill_color = 0;
    int32_t z = 0;
    std::vector<int32_t> tiles;
    std::vector<std::string> image_sets;  // Kachelsatz, z. B. "ACTION" oder "BACK"
    std::vector<WwdObject> objects;

    int32_t tile(int tx, int ty) const { return tiles[size_t(ty) * size_t(tiles_x) + size_t(tx)]; }
};

// Kachelbeschreibung (WapWorld-Attribute). Gruntz entscheidet das Verhalten über die Kachelnummer
// (Dizgruntled data/TileTypes.ts); die Einträge hier sind in den Original-Leveln alle "einfach, 32x32, 0" (gesehen in
// LEVEL1).
struct WwdTileDescription {
    uint32_t type = 0;  // 1 einfach, 2 doppelt
    uint32_t width = 0, height = 0;
    uint32_t inside = 0, outside = 0;
    WwdRect rect;
};

// WWD-Level der WAP32-Engine. Aufbau (Herkunft: OpenClaw libwap/WwdFile.cpp und libwap.h, nur gelesen;
// Prüfung an allen 54 Leveln in GRUNTZ.REZ und den 7 im Patch GRUNTZ.ZZZ):
//   Kopf 1524 Byte, beginnt mit u32 1524. 0x08 Flags (Bit 1: Hauptblock mit zlib gepackt),
//   0x10 Name[64], 0x50 Autor[64], 0x90 Datum[64], 0xd0 REZ-Datei[256], 0x1d0 Kachelverzeichnis[128],
//   0x250 Palette[128], 0x2d0 i32 Start x, 0x2d4 Start y, 0x2dc u32 Ebenen, 0x2e0 Ebenen-Offset (= 1524),
//   0x2e4 Offset der Kachelbeschreibungen, 0x2e8 Länge des entpackten Hauptblocks, 0x2ec Prüfsumme,
//   0x2f4 Start-Programm[128], 0x374 vier Bildersätze[128], 0x574 vier Präfixe[32].
//   Alle Offsets im Hauptblock zählen ab Dateianfang, als stünde der Block entpackt hinter dem Kopf.
//   Ebenenkopf 160 Byte (Name ab 0x10, Kachelmaße ab 0x50, Offsets für Kacheln, Bildersätze, Objekte ab 0x84).
struct WwdLevel {
    static constexpr uint32_t kHeaderSize = 1524;
    // A number of an object. The largest in the original levels is 1,200,000 (a time). Larger ones come from broken
    // files and are cut off, so that the game can calculate with them.
    static constexpr int32_t kMaxNumber = 1 << 24;
    static constexpr int32_t kMaxTileNumber = 99999;  // 464 is the largest in the original levels
    enum Flags : uint32_t { kUseZ = 1, kCompressed = 2 };

    uint32_t flags = 0;
    std::string name, author, date, rez_file, tile_directory, palette;
    int32_t start_x = 0, start_y = 0;
    std::string image_sets[4];  // z. B. "AREA1\IMAGEZ", "GAME\IMAGEZ"
    std::string prefixes[4];    // dazu "LEVEL", "GAME"
    std::vector<WwdPlane> planes;
    std::vector<WwdTileDescription> tile_descriptions;

    static WwdLevel decode(ByteView data);

    // Die Hauptebene (Flag kMainPlane, sonst die letzte).
    const WwdPlane& main_plane() const { return planes[main_plane_index()]; }
    WwdPlane& main_plane() { return planes[main_plane_index()]; }
    size_t main_plane_index() const;

    // Bildverweis eines Objekts ("LEVEL_TREE1", "GAME_CHECKPOINTFLAG") auf den Archivpfad des Bildersatzes
    // abbilden: Präfix durch den passenden Bildersatz ersetzen, '_' als Verzeichnistrenner
    // ("AREA1/IMAGEZ/TREE1"). Leer, wenn kein Präfix passt.
    std::string resolve_image_set(const std::string& ref) const;
};

// The level at an archive path, or a file on the disk that is not in the archive (custom levels).
WwdLevel load_level(const GameData& data, const std::string& path);

}  // namespace gruntz
