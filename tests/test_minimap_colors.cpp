// Farben der Übersichtskarte aus der Gruntz.exe (Karte 3487): Interpreter und Suche an selbst geschriebenem Code
// (läuft ohne Spieldaten), dazu die Exe aus dem Spielordner. Farbwerte des Originals stehen hier nicht: der genaue
// Vergleich läuft nur, wenn neben dem Spielordner die lokale Datei minimap-ref.txt liegt (Zeilen "Gebiet Kachel RGB").
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <sstream>

#include "assets/exe_minimap.h"
#include "assets/exe_strings.h"
#include "assets/rez_archive.h"
#include "assets/x86_mini.h"
#include "check.h"
#include "core/file.h"
#include "flow/level_play.h"
#include "gfx/surface.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

using Bytes = std::vector<uint8_t>;

void put(Bytes& b, std::initializer_list<int> bytes) {
    for (int v : bytes) b.push_back(uint8_t(v));
}
void put32(Bytes& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(uint8_t(v >> (8 * i)));
}
void set32(Bytes& b, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i) b[at + size_t(i)] = uint8_t(v >> (8 * i));
}

// Erfundenes PE32 mit einem eigenen Verteiler und acht Farbfunktionen. Farbe des Gebiets k: (10k+1, 100+k, 200+k),
// in Kachel k einzeln und in den Kacheln 20 bis 22 als Lauf; 128 Kacheln.
constexpr uint32_t kBase = 0x10000000u, kText = kBase + 0x1000, kFormat = kBase + 0x3000;
constexpr size_t kRaw = 0x200;

uint32_t made_color(int area) {
    return uint32_t((10 * area + 1) << 16 | (100 + area) << 8 | (200 + area));
}

Bytes made_exe(int broken_area = 0) {
    Bytes code(16, 0xCC);
    // Verteiler: this in ecx, Gebiet als Argument.
    put(code, {0x57, 0x8B, 0xD1, 0x8D, 0x7A, 0x20, 0x33, 0xC0, 0xB9});  // push edi; mov edx,ecx; lea edi,[edx+32]; ...
    put32(code, 64);
    put(code, {0xF3, 0xAB, 0x8B, 0x44, 0x24, 0x08, 0x48, 0x83, 0xF8, 0x07, 0x0F, 0x87});
    const size_t ja = code.size();
    put32(code, 0);
    put(code, {0xFF, 0x24, 0x85});
    const size_t table_ref = code.size();
    put32(code, 0);
    size_t case_at[8], call_at[8], jmp_at[8];
    for (int i = 0; i < 8; ++i) {
        case_at[i] = code.size();
        put(code, {0x8B, 0xCA, 0xE8});  // mov ecx,edx; call
        call_at[i] = code.size();
        put32(code, 0);
        put(code, {0xE9});
        jmp_at[i] = code.size();
        put32(code, 0);
    }
    const size_t out = code.size();
    put(code, {0xB8, 1, 0, 0, 0, 0x5F, 0xC2, 0x04, 0x00});  // mov eax,1; pop edi; ret 4
    set32(code, ja, uint32_t(out - (ja + 4)));
    for (int i = 0; i < 8; ++i) set32(code, jmp_at[i], uint32_t(out - (jmp_at[i] + 4)));
    while (code.size() % 4) code.push_back(0x90);
    set32(code, table_ref, kText + uint32_t(code.size()));
    for (int i = 0; i < 8; ++i) put32(code, kText + uint32_t(case_at[i]));
    for (int i = 0; i < 8; ++i) {
        const int area = i + 1;
        while (code.size() % 16) code.push_back(0xCC);
        set32(code, call_at[i], uint32_t(code.size() - (call_at[i] + 4)));
        put(code, {0x53, 0x8B, 0xD9});                     // push ebx; mov ebx,ecx
        if (area == broken_area) put(code, {0x0F, 0x0B});  // ud2
        // Anteil nach Verlust und Verschiebung: rot in eax, grün und blau über edx dazu.
        put(code, {0xB8});
        put32(code, uint32_t(10 * area + 1));
        put(code, {0x8B, 0x0D});
        put32(code, kFormat + 12);
        put(code, {0xD3, 0xF8, 0x8B, 0x0D});  // sar eax,cl
        put32(code, kFormat);
        put(code, {0xD3, 0xE0, 0xBA});  // shl eax,cl; mov edx,
        put32(code, uint32_t(100 + area));
        put(code, {0x8B, 0x0D});
        put32(code, kFormat + 16);
        put(code, {0xD3, 0xFA, 0x8B, 0x0D});
        put32(code, kFormat + 4);
        put(code, {0xD3, 0xE2, 0x0B, 0xC2, 0xBA});  // shl edx,cl; or eax,edx; mov edx,
        put32(code, uint32_t(200 + area));
        put(code, {0x8B, 0x0D});
        put32(code, kFormat + 20);
        put(code, {0xD3, 0xFA, 0x0B, 0xC2, 0x66, 0x89, 0x83});  // mov [ebx+Kachel k],ax
        put32(code, uint32_t(32 + 2 * area));
        put(code, {0x8D, 0xBB});  // lea edi,[ebx+Kachel 20]
        put32(code, 32 + 2 * 20);
        put(code, {0xB9, 3, 0, 0, 0, 0xF3, 0x66, 0xAB, 0x5B, 0xC3});  // rep stosw; pop ebx; ret
    }

    Bytes exe(kRaw, 0);
    exe[0] = 'M';
    exe[1] = 'Z';
    set32(exe, 0x3C, 0x40);
    set32(exe, 0x40, 0x4550);
    exe[0x46] = 2;     // Abschnitte
    exe[0x54] = 0xE0;  // Länge des optionalen Kopfs
    exe[0x58] = 0x0B;
    exe[0x59] = 0x01;
    set32(exe, 0x58 + 28, kBase);
    const size_t text = 0x58 + 0xE0, data = text + 40;
    set32(exe, text + 8, uint32_t(code.size()));
    set32(exe, text + 12, 0x1000);
    set32(exe, text + 16, uint32_t(code.size()));
    set32(exe, text + 20, uint32_t(kRaw));
    set32(exe, text + 36, 0x60000020u);
    set32(exe, data + 8, 0x100);
    set32(exe, data + 12, 0x3000);
    set32(exe, data + 36, 0xC0000040u);
    exe.insert(exe.end(), code.begin(), code.end());
    return exe;
}

// Eigenes Programm im Interpreter ausführen; liefert eax.
bool run_code(const Bytes& code, uint32_t& eax) {
    MiniX86 cpu;
    cpu.map(0x1000, code.data(), code.size(), code.size(), true);
    cpu.map_rw(0x8000, 0x1000);
    cpu.reg[MiniX86::ESP] = 0x8F00;
    cpu.reg[MiniX86::ECX] = 0x8000;
    if (!cpu.call(0x1000, {}, 1000)) return false;
    eax = cpu.reg[MiniX86::EAX];
    return true;
}

}  // namespace

// Assets | Interpreter an selbst geschriebenem Code: Teilregister, Vorzeichen beim Schieben, Übertrag, Aufruf,
// Speicher; unbekannte Befehle, fremde Adressen und Endlosschleifen brechen ab.
GRUNTZ_TEST(x86_mini_own_code) {
    uint32_t eax = 0;
    check(run_code({0xB8, 0x44, 0x33, 0x22, 0x11, 0xBA, 0xCD, 0xAB, 0xFF, 0xFF, 0x66, 0x8B, 0xC2, 0xC3}, eax) &&
              eax == 0x1122ABCDu,
          "16-Bit-mov lässt die obere Hälfte stehen");
    check(run_code({0xBA, 0, 0, 0, 0x80, 0xB9, 4, 0, 0, 0, 0xD3, 0xFA, 0x8B, 0xC2, 0xC3}, eax) && eax == 0xF8000000u,
          "sar hält das Vorzeichen");
    check(run_code({0xB9, 3, 0, 0, 0, 0xD1, 0xE9, 0x13, 0xC9, 0x8B, 0xC1, 0xC3}, eax) && eax == 3,
          "shr setzt den Übertrag, adc nimmt ihn");
    // push 7; call (hinter das erste ret); pop ecx; ret; aufgerufen: mov eax,[esp+4]; ret
    check(run_code({0x6A, 7, 0xE8, 2, 0, 0, 0, 0x59, 0xC3, 0x8B, 0x44, 0x24, 0x04, 0xC3}, eax) && eax == 7,
          "call, Argument vom Stapel, ret");
    check(run_code({0xC7, 0x01, 5, 0, 0, 0, 0x8B, 0x01, 0xC3}, eax) && eax == 5, "Schreiben und Lesen");
    check(!run_code({0x0F, 0x0B, 0xC3}, eax), "unbekannter Befehl");
    check(!run_code({0xA1, 0, 0, 0, 0x55, 0xC3}, eax), "Lesen außerhalb");
    check(!run_code({0xC7, 0x05, 0x00, 0x10, 0, 0, 1, 0, 0, 0, 0xC3}, eax), "in den Code wird nicht geschrieben");
    check(!run_code({0xEB, 0xFE}, eax), "Endlosschleife");
    check(!run_code({0xB8, 1}, eax), "abgeschnittener Befehl");
}

// Assets | Suche und Farben an einer erfundenen Exe, dazu der Rückfall bei fremden und beschädigten Dateien.
GRUNTZ_TEST(exe_minimap_made_exe) {
    const Bytes exe = made_exe();
    bool all = true;
    for (int area = 1; area <= 8; ++area) {
        const std::vector<uint32_t> c = exe_minimap_colors(exe, area);
        std::vector<uint32_t> want(128, 0);
        want[size_t(area)] = want[20] = want[21] = want[22] = made_color(area);
        all = all && c == want;
    }
    check(all, "acht Gebiete mit vollen 8 Bit je Anteil");
    check(exe_minimap_colors(exe, 0).empty() && exe_minimap_colors(exe, 9).empty(), "fremdes Gebiet: leer");
    const Bytes broken = made_exe(3);
    check(exe_minimap_colors(broken, 3).empty() && !exe_minimap_colors(broken, 2).empty(),
          "unbekannter Befehl: nur dieses Gebiet leer");
    bool cut = true;
    for (size_t len = 0; len < exe.size(); ++len)
        cut = cut && exe_minimap_colors(Bytes(exe.begin(), exe.begin() + std::ptrdiff_t(len)), 8).empty();
    check(cut, "an jeder Stelle abgeschnitten: leer, kein Absturz");
    check(exe_minimap_colors(Bytes(4096, 0x5A), 1).empty(), "keine Exe: leer");
}

// Interface | Übersichtskarte: Farben aus der Gruntz.exe im Spielordner, alle acht Gebiete.
GRUNTZ_TEST_DATA(ui_minimap_exe_colors) {
    const Bytes exe = read_game_exe(game_dir);
    uint16_t version[4] = {};
    const bool v101 = exe_file_version(exe, version) && version[0] == 1 && version[1] == 0 && version[2] == 1;
    if (!v101 && exe_minimap_colors(exe, 1).empty()) {
        std::printf("     andere Fassung als 1.01: Farben nicht lesbar, Karte nimmt die mittlere Kachelfarbe\n");
        return;
    }
    std::vector<uint32_t> colors[8];
    int filled = 0;
    const auto begin = std::chrono::steady_clock::now();
    for (int area = 1; area <= 8; ++area) {
        colors[area - 1] = exe_minimap_colors(exe, area);
        if (std::any_of(colors[area - 1].begin(), colors[area - 1].end(), [](uint32_t c) { return c != 0; })) ++filled;
    }
    const auto used = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin);
    std::printf("     acht Gebiete in %lld ms berechnet\n", static_cast<long long>(used.count()));
    check(filled == 8, "alle acht Gebiete haben Farben");

    const GameData data(game_dir);
    LevelPlay lp(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr, true);
    const int32_t ground = lp.view().tile(0, 0), water = lp.view().tile(31, 0);
    const std::vector<uint32_t>& one = colors[0];
    const bool in_range = ground >= 0 && water >= 0 && size_t(ground) < one.size() && size_t(water) < one.size();
    check(in_range && one[size_t(ground)] != one[size_t(water)], "Gebiet 1: Boden und Wasser verschieden");
    lp.side_bar()->set_tab(SideBar::Tab::Gruntz);
    Surface s(640, 480);
    lp.draw(s);
    LevelPlay::MinimapRect m;
    check(in_range && lp.minimap_rect(m) &&
              s.pixels()[size_t(m.y + 1) * 640 + size_t(m.x + 1)] == one[size_t(ground)] &&
              s.pixels()[size_t(m.y + 1) * 640 + size_t(m.x + 31 * 3 + 1)] == one[size_t(water)],
          "die Karte zeigt diese Farben");

    const std::string ref_path = path_join(game_dir, "../minimap-ref.txt");
    if (!v101 || !file_exists(ref_path)) {
        std::printf("     keine lokale Referenz, kein Vergleich Wert für Wert\n");
        return;
    }
    const Bytes ref = read_file(ref_path);
    std::istringstream lines(std::string(ref.begin(), ref.end()));
    std::string line;
    int compared = 0, wrong = 0;
    while (std::getline(lines, line)) {
        int area = 0, tile = 0;
        unsigned rgb = 0;
        if (std::sscanf(line.c_str(), "%d %d %x", &area, &tile, &rgb) != 3 || area < 1 || area > 8 || tile < 0)
            continue;
        ++compared;
        const std::vector<uint32_t>& c = colors[area - 1];
        if ((size_t(tile) < c.size() ? c[size_t(tile)] : 0u) != rgb) ++wrong;
    }
    std::printf("     Referenz: %d Werte verglichen, %d abweichend\n", compared, wrong);
    check(compared >= 8 * 500 && wrong == 0, "alle Werte wie in der lokalen Referenz");
}
