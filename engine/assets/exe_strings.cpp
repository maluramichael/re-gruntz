#include "assets/exe_strings.h"

#include <algorithm>
#include <exception>

#include "assets/rez_archive.h"
#include "core/file.h"
#include "core/log.h"

namespace gruntz {

namespace {

struct Reader {
    const std::vector<uint8_t>& b;
    bool ok(size_t at, size_t n) const { return at <= b.size() && n <= b.size() - at; }
    uint32_t u16(size_t at) const { return ok(at, 2) ? uint32_t(b[at] | b[at + 1] << 8) : 0; }
    uint32_t u32(size_t at) const { return ok(at, 4) ? u16(at) | u16(at + 2) << 16 : 0; }
};

// Daten der Ressource (type, name_id; name_id < 0: erste), erste Sprache. false, wenn es sie nicht gibt.
bool resource(const std::vector<uint8_t>& exe, uint32_t type, long long name_id, size_t& data, size_t& size) {
    const Reader r{exe};
    if (r.u16(0) != 0x5A4D) return false;  // "MZ"
    const size_t pe = r.u32(0x3C);
    if (r.u32(pe) != 0x4550) return false;  // "PE\0\0"
    const size_t coff = pe + 4, opt = coff + 20;
    const uint32_t sections = r.u16(coff + 2), opt_size = r.u16(coff + 16);
    const uint32_t magic = r.u16(opt);
    const size_t dirs = opt + (magic == 0x20b ? 112 : 96);  // PE32+ hat längere Felder davor
    const uint32_t rsrc_rva = r.u32(dirs + 2 * 8);
    if (!rsrc_rva) return false;
    // RVA -> Dateiposition über die Abschnittstabelle.
    auto file_of = [&](uint32_t rva) -> size_t {
        for (uint32_t i = 0; i < sections; ++i) {
            const size_t s = opt + opt_size + i * 40;
            const uint32_t va = r.u32(s + 12), len = (std::max)(r.u32(s + 8), r.u32(s + 16)), raw = r.u32(s + 20);
            if (rva >= va && rva < va + len) return raw + (rva - va);
        }
        return 0;
    };
    const size_t base = file_of(rsrc_rva);
    if (!base) return false;
    // Eintrag mit Nummer want in einem Verzeichnis (want < 0: erster); liefert Ziel relativ zu base.
    auto entry = [&](size_t dir, long long want, bool& subdir) -> uint32_t {
        const uint32_t named = r.u16(dir + 12), ids = r.u16(dir + 14);
        for (uint32_t i = 0; i < named + ids; ++i) {
            const size_t e = dir + 16 + i * 8;
            const uint32_t name = r.u32(e), target = r.u32(e + 4);
            if (want >= 0 && ((name & 0x80000000u) || name != uint32_t(want))) continue;
            subdir = (target & 0x80000000u) != 0;
            return target & 0x7FFFFFFFu;
        }
        subdir = false;
        return 0xFFFFFFFFu;
    };
    bool sub = false;
    uint32_t t = entry(base, type, sub);
    if (t == 0xFFFFFFFFu || !sub) return false;
    t = entry(base + t, name_id, sub);
    if (t == 0xFFFFFFFFu || !sub) return false;
    t = entry(base + t, -1, sub);  // erste Sprache
    if (t == 0xFFFFFFFFu || sub) return false;
    data = file_of(r.u32(base + t));
    size = r.u32(base + t + 4);
    return data && r.ok(data, size);
}

}  // namespace

std::string exe_string(const std::vector<uint8_t>& exe, uint32_t id) {
    const Reader r{exe};
    size_t data = 0, size = 0;
    if (!resource(exe, 6, (id >> 4) + 1, data, size)) return "";  // RT_STRING
    size_t at = data;
    for (uint32_t i = 0; i < (id & 15); ++i) at += 2 + 2 * size_t(r.u16(at));
    const uint32_t len = r.u16(at);
    if (!r.ok(at + 2, 2 * size_t(len)) || at + 2 + 2 * size_t(len) > data + size) return "";
    std::string out;
    for (uint32_t i = 0; i < len; ++i) {
        const uint32_t c = r.u16(at + 2 + 2 * i);
        out += c < 256 ? char(c) : '?';
    }
    return out;
}

bool exe_file_version(const std::vector<uint8_t>& exe, uint16_t (&v)[4]) {
    const Reader r{exe};
    size_t data = 0, size = 0;
    if (!resource(exe, 16, -1, data, size)) return false;  // RT_VERSION
    // VS_FIXEDFILEINFO beginnt auf einer 4-Byte-Grenze mit 0xFEEF04BD, dann Strukturversion und die Dateiversion.
    for (size_t at = data; at + 16 <= data + size; at += 4) {
        if (r.u32(at) != 0xFEEF04BDu) continue;
        const uint32_t ms = r.u32(at + 8), ls = r.u32(at + 12);
        v[0] = uint16_t(ms >> 16);
        v[1] = uint16_t(ms);
        v[2] = uint16_t(ls >> 16);
        v[3] = uint16_t(ls);
        return true;
    }
    return false;
}

std::vector<uint8_t> read_game_exe(const std::string& game_dir) {
    try {
        return read_file(path_join(game_dir, "Gruntz.exe"));
    } catch (const std::exception& ex) {
        log_line("Texte aus Gruntz.exe nicht lesbar: %s", ex.what());
        return std::vector<uint8_t>();
    }
}

std::string game_text(const GameData& data, const std::vector<uint8_t>& exe, uint32_t id) {
    const std::string* const text = data.mod_text(id);
    return text ? *text : exe_string(exe, id);
}

}  // namespace gruntz
