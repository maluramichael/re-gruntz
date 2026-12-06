#include "assets/exe_minimap.h"

#include <algorithm>

#include "assets/x86_mini.h"

namespace gruntz {

namespace {

// Eigene Adressen des Interpreters für Stapel und Objekt, weit weg vom Abbild der Exe.
constexpr uint32_t kStack = 0x70000000u, kObject = 0x71000000u, kBlock = 0x10000u;
constexpr int kMaxSteps = 100000;

struct Section {
    uint32_t va, size, raw, raw_len;  // va mit Bildbasis
    bool code;
};

// Abschnitte eines PE32 (Aufbau nach der PE/COFF-Beschreibung von Microsoft). Leer, wenn es keins ist.
std::vector<Section> sections_of(const std::vector<uint8_t>& b) {
    auto u16 = [&](size_t at) -> uint32_t { return at + 2 <= b.size() ? uint32_t(b[at] | b[at + 1] << 8) : 0; };
    auto u32 = [&](size_t at) -> uint32_t { return at + 4 <= b.size() ? u16(at) | u16(at + 2) << 16 : 0; };
    std::vector<Section> out;
    if (u16(0) != 0x5A4D) return out;  // "MZ"
    const size_t pe = u32(0x3C);
    if (pe > b.size() || u32(pe) != 0x4550) return out;  // "PE\0\0"
    const size_t coff = pe + 4, opt = coff + 20;
    if (u16(opt) != 0x10b) return out;  // nur PE32
    const uint32_t count = u16(coff + 2), image_base = u32(opt + 28);
    const size_t table = opt + u16(coff + 16);
    for (uint32_t i = 0; i < count && i < 96; ++i) {
        const size_t s = table + i * 40;
        if (s + 40 > b.size()) return std::vector<Section>();
        Section sec;
        const uint32_t vsize = u32(s + 8), raw_size = u32(s + 16);
        sec.va = image_base + u32(s + 12);
        sec.size = (std::max)(vsize, raw_size);
        sec.raw = u32(s + 20);
        sec.raw_len = vsize ? (std::min)(vsize, raw_size) : raw_size;
        if (sec.raw > b.size()) sec.raw = sec.raw_len = 0;
        sec.raw_len = uint32_t((std::min)(size_t(sec.raw_len), b.size() - sec.raw));
        sec.code = (u32(s + 36) & 0x20000020u) != 0;
        out.push_back(sec);
    }
    return out;
}

struct Run {
    std::vector<uint16_t> cells;           // Farbtabelle nach dem Lauf
    std::vector<uint32_t> absolute_reads;  // gelesene globale Variablen
};

// Verteiler bei entry mit this = Objekt und dem Gebiet als Argument, mit den Werten globals.
bool run(const std::vector<uint8_t>& exe, const std::vector<Section>& sections, uint32_t entry, int area,
         const std::map<uint32_t, uint32_t>& globals, Run& out) {
    MiniX86 cpu;
    for (const Section& s : sections) cpu.map(s.va, exe.data() + s.raw, s.raw_len, s.size, s.code);
    cpu.map_rw(kStack, kBlock);
    cpu.map_rw(kObject, kBlock);
    cpu.overrides = globals;
    cpu.reg[MiniX86::ESP] = kStack + kBlock - 64;
    cpu.reg[MiniX86::ECX] = kObject;
    if (!cpu.call(entry, {uint32_t(area)}, kMaxSteps) || cpu.reg[MiniX86::EAX] != 1) return false;
    // Das erste rep stos leert die Farbtabelle im Objekt: 16 Bit je Kachelnummer.
    const uint32_t at = cpu.first_fill_at, bytes = cpu.first_fill_bytes;
    if (at < kObject || at - kObject >= kBlock || bytes < 128 || bytes > kBlock - (at - kObject)) return false;
    out.cells.resize(bytes / 2);
    for (size_t i = 0; i < out.cells.size(); ++i) {
        uint32_t v = 0;
        if (!cpu.read(at + uint32_t(2 * i), 2, v)) return false;
        out.cells[i] = uint16_t(v);
    }
    out.absolute_reads.assign(cpu.absolute_reads.begin(), cpu.absolute_reads.end());
    return true;
}

std::vector<uint32_t> colors_at(const std::vector<uint8_t>& exe, const std::vector<Section>& sections, uint32_t entry,
                                int area) {
    const std::vector<uint32_t> none;
    // Erster Lauf ohne Vorgaben: welche globalen Variablen liest die Funktion? Erwartet wird das Pixelformat
    // (Verschiebung rot, grün, dann 8 Byte weiter Verlust rot, grün, blau).
    Run probe;
    if (!run(exe, sections, entry, area, {}, probe) || probe.absolute_reads.size() != 5) return none;
    const uint32_t base = probe.absolute_reads[0];
    const uint32_t expected[5] = {base, base + 4, base + 12, base + 16, base + 20};
    for (int i = 0; i < 5; ++i)
        if (probe.absolute_reads[size_t(i)] != expected[i]) return none;
    std::vector<uint32_t> colors(probe.cells.size(), 0);
    for (int channel = 0; channel < 3; ++channel) {
        std::map<uint32_t, uint32_t> format = {{base, 0u}, {base + 4, 0u}, {base + 8, 0u}};
        for (int c = 0; c < 3; ++c) format[base + 12 + uint32_t(4 * c)] = c == channel ? 0u : 16u;  // Verlust
        Run one;
        if (!run(exe, sections, entry, area, format, one) || one.cells.size() != colors.size()) return none;
        for (size_t i = 0; i < colors.size(); ++i) {
            if (one.cells[i] > 255) return none;
            colors[i] |= uint32_t(one.cells[i]) << (16 - 8 * channel);
        }
    }
    if (std::all_of(colors.begin(), colors.end(), [](uint32_t c) { return c == 0; })) return none;
    return colors;
}

}  // namespace

std::vector<uint32_t> exe_minimap_colors(const std::vector<uint8_t>& exe, int area) {
    if (area < 1 || area > 8) return std::vector<uint32_t>();
    const std::vector<Section> sections = sections_of(exe);
    for (const Section& s : sections) {
        if (!s.code) continue;
        const uint8_t* text = exe.data() + s.raw;
        for (size_t at = 9; at + 7 <= s.raw_len; ++at) {
            // jmp [eax*4 + Tabelle], davor cmp eax,7 (acht Fälle) mit kurzem oder langem ja.
            if (text[at] != 0xFF || text[at + 1] != 0x24 || text[at + 2] != 0x85) continue;
            auto cmp7 = [&](size_t p) { return text[p] == 0x83 && text[p + 1] == 0xF8 && text[p + 2] == 7; };
            if (!cmp7(at - 9) && !cmp7(at - 5)) continue;
            // Funktionsanfang: eine 16er-Grenze davor, vor der Füllbytes des Compilers stehen (nächste zuerst).
            for (size_t start = (at - 1) & ~size_t(15); start > 0 && at - start <= 128; start -= 16) {
                if (text[start - 1] != 0xCC && text[start - 1] != 0x90) continue;
                const std::vector<uint32_t> colors = colors_at(exe, sections, s.va + uint32_t(start), area);
                if (!colors.empty()) return colors;
            }
        }
    }
    return std::vector<uint32_t>();
}

}  // namespace gruntz
