// Ebene "Back": Startlage, Eigenbewegung und Kamera (scene/back_scroll.h, Karte 3527). Ohne Aufnahmen des Originals.
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "assets/world.h"
#include "check.h"
#include "gfx/surface.h"
#include "scene/back_scroll.h"
#include "scene/level_view.h"
#include "scene/sprite_cache.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

// Erstes Bild eines Levels in 640x480 mit Seitenleiste (Spielfeld 480 breit).
BackScroll first_frame(int start_x, int start_y, int level, int plane) {
    BackScroll b(start_x, start_y, level, level, plane, plane);
    b.step(0, 0, 640, 480, 480, 0);
    return b;
}

std::string at(const BackScroll& b) {
    return std::to_string(b.x()) + "," + std::to_string(b.y());
}

std::vector<uint32_t> pixels(const Surface& s) {
    return std::vector<uint32_t>(s.pixels(), s.pixels() + size_t(s.width()) * size_t(s.height()));
}

// Ein Spielschritt und das Bild dazu, Spielfeld 480 breit ab play_x.
void frame(LevelView& view, Surface& s, int cam_x, int t, int play_x = 0) {
    view.set_play_area(play_x, 480);
    view.scroll_back(cam_x, 0, s.width(), s.height(), 480, t);
    view.draw(s, cam_x - play_x, 0, t);
}

// a und b im Rechteck w x h gleich, wenn b gegen a um (dx, 0) nach links gerückt ist.
bool moved_left(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b, int stride, int w, int h, int dx) {
    for (int y = 0; y < h; ++y)
        for (int x = 0; x + dx < w; ++x)
            if (b[size_t(y) * stride + x] != a[size_t(y) * stride + x + dx]) return false;
    return true;
}

}  // namespace

GRUNTZ_TEST(back_scroll_start) {
    // Startpunkt plus ein Zwanzigstel der Startmitte (abgeschnitten), dazu der erste Schritt nach links. Werte der
    // Level 13, 15 (Mitte am linken Rand: 160 statt 240) und 29 (am rechten Rand: 2350 statt 2320).
    const BackScroll l13 = first_frame(526, 140, 1536, 1536), l15 = first_frame(160, 160, 1536, 1536),
                     l29 = first_frame(2350, 2350, 2560, 2560);
    check(l13.x() == 553 && l13.y() == 151, "Level 13: 553,151 statt " + at(l13));
    check(l15.x() == 169 && l15.y() == 171, "Level 15: 169,171 statt " + at(l15));
    check(l29.x() == 2468 && l29.y() == 2466, "Level 29: 2468,2466 statt " + at(l29));
}

GRUNTZ_TEST(back_scroll_time_and_camera) {
    BackScroll b = first_frame(500, 500, 2560, 1024);
    const int x = b.x(), y = b.y();
    b.step(0, 0, 640, 480, 480, 59);
    check(b.x() == x, "vor 60 ms kein Schritt");
    b.step(0, 0, 640, 480, 480, 60);
    check(b.x() == x + 1 && b.y() == y, "nach 60 ms ein Pixel nach links, nicht nach oben");
    // Versäumte Schritte werden nicht nachgeholt.
    b.step(0, 0, 640, 480, 480, 1000);
    check(b.x() == x + 2, "ein Schritt je Bild, auch nach langer Pause");
    // Kamerabewegung in einem Bild ohne Schritt geht verloren.
    b.step(400, 400, 640, 480, 480, 1010);
    b.step(400, 400, 640, 480, 480, 1060);
    check(b.x() == x + 3 && b.y() == y, "Bewegung zwischen zwei Schritten zählt nicht");
    // Im fälligen Bild ein Zwanzigstel.
    b.step(500, 600, 640, 480, 480, 1120);
    check(b.x() == x + 3 + 5 + 1 && b.y() == y + 10, "100 und 200 Pixel Kamera sind 5 und 10: " + at(b));
    // Nach links und oben schneidet die Exe ab (-0,05 als float): 20 Pixel Kamera kosten 2.
    b.step(480, 580, 640, 480, 480, 1180);
    check(b.x() == x + 9 - 2 + 1 && b.y() == y + 10 - 2, "20 Pixel zurück: " + at(b));
    for (int t = 1240; t <= 1240 + 60 * 1100; t += 60) b.step(480, 580, 640, 480, 480, t);
    check(b.x() >= 0 && b.x() < 1024, "Stelle bleibt in der Ebene");
}

GRUNTZ_TEST_DATA(back_plane_in_level_view) {
    const GameData data(game_dir);
    SpriteCache sprites(data);
    const RezEntry* e = data.find("AREA4/WORLDZ/LEVEL13.WWD");
    check(e != nullptr, "Level 13 vorhanden");
    if (!e) return;
    WwdLevel level = WwdLevel::decode(data.data(*e));
    check(level.planes.size() == 2 && level.planes[0].name == "Back", "Level 13 hat die Ebene Back vor der Hauptebene");
    if (level.planes.size() != 2) return;
    // Nur der Hintergrund: Hauptebene leer.
    level.planes[1].tiles.assign(level.planes[1].tiles.size(), WwdPlane::kEmptyTile);
    level.planes[1].objects.clear();

    LevelView view(sprites, level);
    Surface s(640, 480);
    frame(view, s, 286, 0);
    const std::vector<uint32_t> start = pixels(s);
    for (int t = 16; t <= 600; t += 16) view.scroll_back(286, 0, 640, 480, 480, t);
    view.draw(s, 286, 0, 600);
    // Schritte bei 64, 128, ... 576 ms: 9 Pixel.
    check(moved_left(start, pixels(s), 640, 640, 480, 9), "stehende Kamera: in 600 ms 9 Pixel nach links");

    // Die Kamera zieht den Hintergrund nicht mit: 100 Pixel Sprung, höchstens 5 davon.
    frame(view, s, 286, 610);
    const std::vector<uint32_t> before = pixels(s);
    frame(view, s, 386, 700);
    check(moved_left(before, pixels(s), 640, 640, 480, 1 + 5), "Kamerasprung um 100: 5 Pixel und ein Schritt");

    // Leiste links: im Spielfeld dasselbe Bild.
    LevelView left(sprites, level);
    Surface l(640, 480);
    frame(left, l, 286, 0, 160);
    bool same = true;
    for (int y = 0; y < 480; ++y)
        for (int x = 0; x < 480; ++x)
            same = same && l.pixels()[size_t(y) * 640 + x + 160] == start[size_t(y) * 640 + x];
    check(same, "Seitenleiste links: Spielfeld wie mit Leiste rechts");

    // Unter anderem Namen bleibt es eine gewöhnliche Ebene: sie steht und folgt der Kamera.
    level.planes[0].name = "Other";
    LevelView plain(sprites, level);
    frame(plain, s, 286, 0);
    const std::vector<uint32_t> still = pixels(s);
    frame(plain, s, 286, 600);
    check(pixels(s) == still, "ohne Ebene Back keine Eigenbewegung");
    frame(plain, s, 293, 700);
    check(moved_left(still, pixels(s), 640, 640, 480, 7), "gewöhnliche Ebene folgt der Kamera ganz");
}
