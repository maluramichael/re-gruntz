#include "assets/world.h"

#include <algorithm>
#include <stdexcept>

#include "assets/rez_archive.h"
#include "core/file.h"
#include "re/inflate.h"

namespace gruntz {
namespace {

constexpr uint32_t kPlaneHeaderSize = 160;
constexpr uint32_t kObjectFixedSize = 284;
constexpr int32_t kMaxTilesPerAxis = 4096;
constexpr int32_t kMaxTileSize = 256;  // 32 in all original levels
constexpr int32_t kMaxMovePercent = 1000;

int32_t read_number(ByteReader& r) {
    constexpr int32_t kLimit = WwdLevel::kMaxNumber;
    return (std::max)(-kLimit, (std::min)(kLimit, r.i32()));
}

WwdRect read_rect(ByteReader& r) {
    WwdRect rc;
    rc.left = read_number(r);
    rc.top = read_number(r);
    rc.right = read_number(r);
    rc.bottom = read_number(r);
    return rc;
}

WwdObject read_object(ByteReader& r) {
    const size_t start = r.pos();
    WwdObject o;
    o.id = read_number(r);
    const uint32_t name_len = r.u32(), logic_len = r.u32(), image_len = r.u32(), sound_len = r.u32();
    o.x = read_number(r);
    o.y = read_number(r);
    o.z = read_number(r);
    o.i = read_number(r);
    o.add_flags = r.u32();
    o.dynamic_flags = r.u32();
    o.draw_flags = r.u32();
    o.user_flags = r.u32();
    o.score = read_number(r);
    o.points = read_number(r);
    o.powerup = read_number(r);
    o.damage = read_number(r);
    o.smarts = read_number(r);
    o.health = read_number(r);
    o.move_rect = read_rect(r);
    o.hit_rect = read_rect(r);
    o.attack_rect = read_rect(r);
    o.clip_rect = read_rect(r);
    o.user_rect1 = read_rect(r);
    o.user_rect2 = read_rect(r);
    for (int32_t& v : o.user_values) v = read_number(r);
    o.min_x = read_number(r);
    o.min_y = read_number(r);
    o.max_x = read_number(r);
    o.max_y = read_number(r);
    o.speed_x = read_number(r);
    o.speed_y = read_number(r);
    o.tweak_x = read_number(r);
    o.tweak_y = read_number(r);
    o.counter = read_number(r);
    o.speed = read_number(r);
    o.width = read_number(r);
    o.height = read_number(r);
    o.direction = read_number(r);
    o.face_dir = read_number(r);
    o.time_delay = read_number(r);
    o.frame_delay = read_number(r);
    o.object_type = r.u32();
    o.hit_type_flags = r.u32();
    o.move_res_x = read_number(r);
    o.move_res_y = read_number(r);
    if (r.pos() - start != kObjectFixedSize) throw std::logic_error("WWD: Objektkopf nicht 284 Byte");
    o.name = r.chars(name_len);
    o.logic = r.chars(logic_len);
    o.image_set = r.chars(image_len);
    o.sound = r.chars(sound_len);
    return o;
}

}  // namespace

WwdLevel WwdLevel::decode(ByteView data) {
    if (data.read<uint32_t>(0) != kHeaderSize) throw std::runtime_error("WWD: Kopfgröße nicht 1524");
    WwdLevel w;
    w.flags = data.read<uint32_t>(0x08);
    w.name = data.read_string(0x10, 64);
    w.author = data.read_string(0x50, 64);
    w.date = data.read_string(0x90, 64);
    w.rez_file = data.read_string(0xd0, 256);
    w.tile_directory = data.read_string(0x1d0, 128);
    w.palette = data.read_string(0x250, 128);
    w.start_x = data.read<int32_t>(0x2d0);
    w.start_y = data.read<int32_t>(0x2d4);
    const uint32_t plane_count = data.read<uint32_t>(0x2dc);
    const uint32_t planes_offset = data.read<uint32_t>(0x2e0);
    const uint32_t tile_desc_offset = data.read<uint32_t>(0x2e4);
    const uint32_t main_block_length = data.read<uint32_t>(0x2e8);
    for (int i = 0; i < 4; ++i) {
        w.image_sets[i] = data.read_string(0x374 + 128 * size_t(i), 128);
        w.prefixes[i] = data.read_string(0x574 + 32 * size_t(i), 32);
    }
    if (planes_offset != kHeaderSize) throw std::runtime_error("WWD: Ebenen nicht direkt hinter dem Kopf");
    if (plane_count == 0 || plane_count > 16) throw std::runtime_error("WWD: unplausible Ebenenzahl");

    // Hauptblock entpacken und hinter den Kopf legen, damit die Offsets ab Dateianfang stimmen.
    std::vector<uint8_t> full(data.data, data.data + kHeaderSize);
    if (w.flags & kCompressed) {
        const std::vector<uint8_t> block = re::zlib_decompress(data.from(kHeaderSize), 0, main_block_length);
        if (block.size() != main_block_length) throw std::runtime_error("WWD: entpackter Hauptblock hat falsche Länge");
        full.insert(full.end(), block.begin(), block.end());
    } else {
        full.insert(full.end(), data.data + kHeaderSize, data.data + data.size);
    }
    const ByteView v(full.data(), full.size());

    struct Offsets {
        uint32_t tiles, image_sets, objects, image_set_count, object_count;
    };
    std::vector<Offsets> offsets;
    ByteReader r(v, planes_offset);
    for (uint32_t p = 0; p < plane_count; ++p) {
        const size_t start = r.pos();
        if (r.u32() != kPlaneHeaderSize) throw std::runtime_error("WWD: Ebenenkopf nicht 160 Byte");
        WwdPlane pl;
        r.u32();
        pl.flags = r.u32();
        r.u32();
        pl.name = v.read_string(r.pos(), 64);
        r.skip(64);
        pl.pixel_width = r.i32();
        pl.pixel_height = r.i32();
        pl.tile_width = r.i32();
        pl.tile_height = r.i32();
        pl.tiles_x = r.i32();
        pl.tiles_y = r.i32();
        r.u32();
        r.u32();
        pl.move_percent_x = (std::max)(-kMaxMovePercent, (std::min)(kMaxMovePercent, r.i32()));
        pl.move_percent_y = (std::max)(-kMaxMovePercent, (std::min)(kMaxMovePercent, r.i32()));
        pl.fill_color = r.u32();
        Offsets o{};
        o.image_set_count = r.u32();
        o.object_count = r.u32();
        o.tiles = r.u32();
        o.image_sets = r.u32();
        o.objects = r.u32();
        pl.z = r.i32();
        r.seek(start + kPlaneHeaderSize);
        if (pl.tiles_x < 0 || pl.tiles_y < 0 || pl.tiles_x > kMaxTilesPerAxis || pl.tiles_y > kMaxTilesPerAxis)
            throw std::runtime_error("WWD: unplausible Kachelanzahl");
        if (pl.tile_width < 1 || pl.tile_height < 1 || pl.tile_width > kMaxTileSize || pl.tile_height > kMaxTileSize)
            throw std::runtime_error("WWD: unplausible Kachelgröße");
        w.planes.push_back(std::move(pl));
        offsets.push_back(o);
    }

    for (size_t p = 0; p < w.planes.size(); ++p) {
        WwdPlane& pl = w.planes[p];
        const Offsets& o = offsets[p];
        ByteReader t(v, o.tiles);
        const size_t tile_count = size_t(pl.tiles_x) * size_t(pl.tiles_y);
        if (tile_count > v.size / sizeof(int32_t)) throw std::runtime_error("WWD: mehr Kacheln als Daten");
        pl.tiles.resize(tile_count);
        for (int32_t& tile : pl.tiles) {
            tile = t.i32();
            if (tile > WwdLevel::kMaxTileNumber) throw std::runtime_error("WWD: unplausible Kachelnummer");
        }
        ByteReader s(v, o.image_sets);
        for (uint32_t i = 0; i < o.image_set_count; ++i) pl.image_sets.push_back(s.cstring());
        ByteReader ob(v, o.objects);
        if (o.object_count > v.size / kObjectFixedSize) throw std::runtime_error("WWD: mehr Objekte als Daten");
        pl.objects.reserve(o.object_count);
        for (uint32_t i = 0; i < o.object_count; ++i) pl.objects.push_back(read_object(ob));
    }

    // Kachelbeschreibungen: 32 Byte Kopf (u32 32, u32 0, u32 Anzahl, 5 x 0), dann Einträge.
    ByteReader d(v, tile_desc_offset);
    d.u32();
    d.u32();
    const uint32_t desc_count = d.u32();
    d.skip(20);
    if (desc_count > 100000) throw std::runtime_error("WWD: unplausible Zahl Kachelbeschreibungen");
    for (uint32_t i = 0; i < desc_count; ++i) {
        WwdTileDescription td;
        td.type = d.u32();
        d.u32();
        td.width = d.u32();
        td.height = d.u32();
        if (td.type == 1) {
            td.inside = d.u32();
        } else {
            td.outside = d.u32();
            td.inside = d.u32();
            td.rect = read_rect(d);
        }
        w.tile_descriptions.push_back(td);
    }
    return w;
}

size_t WwdLevel::main_plane_index() const {
    for (size_t i = 0; i < planes.size(); ++i)
        if (planes[i].flags & WwdPlane::kMainPlane) return i;
    return planes.size() - 1;
}

std::string WwdLevel::resolve_image_set(const std::string& ref) const {
    for (int i = 0; i < 4; ++i) {
        const std::string& prefix = prefixes[i];
        if (prefix.empty() || ref.size() <= prefix.size() || ref.compare(0, prefix.size(), prefix) != 0) continue;
        if (ref[prefix.size()] != '_') continue;
        std::string rest = ref.substr(prefix.size() + 1);
        for (char& c : rest)
            if (c == '_') c = '/';
        return normalize_rez_path(image_sets[i] + "/" + rest);
    }
    return {};
}

WwdLevel load_level(const GameData& data, const std::string& path) {
    if (data.find(path) || !file_exists(path)) return WwdLevel::decode(data.load(path));
    const std::vector<uint8_t> bytes = read_file(path);
    return WwdLevel::decode(ByteView{bytes.data(), bytes.size()});
}

}  // namespace gruntz
