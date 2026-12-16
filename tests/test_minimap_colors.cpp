// Farben der Übersichtskarte aus der Gruntz.exe (Karte 3493): Rückfall bei fremden und veränderten Dateien (läuft
// ohne Spieldaten) und die Exe aus dem Spielordner. Farbwerte des Originals stehen hier nicht: der Vergleich Wert für
// Wert läuft nur, wenn neben dem Spielordner die lokale Datei minimap-ref.txt liegt (Zeilen "Gebiet Kachel RGB").
#include <algorithm>
#include <cstdio>
#include <sstream>

#include "assets/exe_minimap.h"
#include "assets/exe_strings.h"
#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "flow/level_play.h"
#include "gfx/surface.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

using Bytes = std::vector<uint8_t>;

bool no_area_has_colors(const Bytes& exe) {
    for (int area = 1; area <= 8; ++area)
        if (!exe_minimap_colors(exe, area).empty()) return false;
    return true;
}

}  // namespace

// Assets | Übersichtskarte: fremde, leere und abgeschnittene Dateien liefern keine Farben (Rückfall).
GRUNTZ_TEST(exe_minimap_foreign_buffer) {
    check(no_area_has_colors(Bytes()), "leerer Puffer");
    check(no_area_has_colors(Bytes(4096, 0x5A)), "zu kurz");
    // Groß genug für alle Stellen der Tabelle, aber mit anderem Inhalt: der Prüfwert passt nicht.
    check(no_area_has_colors(Bytes(0x100000, 0x5A)), "passende Größe, anderer Inhalt");
}

// Interface | Übersichtskarte: Farben aus der Gruntz.exe 1.01 im Spielordner, alle acht Gebiete.
GRUNTZ_TEST_DATA(ui_minimap_exe_colors) {
    const Bytes exe = read_game_exe(game_dir);
    uint16_t version[4] = {};
    if (!exe_file_version(exe, version) || version[0] != 1 || version[1] != 0 || version[2] != 1) {
        check(no_area_has_colors(exe), "andere Fassung als 1.01: Karte nimmt die mittlere Kachelfarbe");
        return;
    }
    std::vector<uint32_t> colors[8];
    int filled = 0;
    for (int area = 1; area <= 8; ++area) {
        colors[area - 1] = exe_minimap_colors(exe, area);
        if (std::any_of(colors[area - 1].begin(), colors[area - 1].end(), [](uint32_t c) { return c != 0; })) ++filled;
    }
    check(filled == 8, "alle acht Gebiete haben Farben");
    check(exe_minimap_colors(exe, 0).empty() && exe_minimap_colors(exe, 9).empty(), "fremdes Gebiet: leer");

    // 0xA31B0 ist der Anfang der Farbfunktion von Gebiet 1 in der Datei; ein einziges Bit dort verwirft alles.
    Bytes changed = exe;
    changed.at(0xA31B0) ^= 1;
    check(no_area_has_colors(changed), "ein Byte verändert: alle Gebiete im Rückfall");
    check(no_area_has_colors(Bytes(exe.begin(), exe.begin() + 0xA31B0)), "vor den Farbfunktionen abgeschnitten");

    const GameData data(game_dir);
    LevelPlay lp(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr, kWithBar);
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
    if (!file_exists(ref_path)) {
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
        if (size_t(tile) >= c.size() || c[size_t(tile)] != rgb) ++wrong;
    }
    std::printf("     Referenz: %d Werte verglichen, %d abweichend\n", compared, wrong);
    check(compared == 4000 && wrong == 0, "alle 4000 Werte wie in der lokalen Referenz");
}
