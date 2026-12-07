#pragma once
#include <algorithm>
#include <cstdint>

namespace gruntz {

// Die Ebene "Back" (Gebiete 4, 5 und 8, drei Battlez-Karten) hängt nicht wie eine Parallaxenebene an der Kamera: sie
// zieht von selbst nach links und folgt der Kamera nur zu rund einem Zwanzigstel. Nachgebaut nach FUN_004ebea0 der
// Gruntz.exe 1.01 (statisch gelesen); Startlage und Tempo an den Aufnahmen des Originals geprüft
// (docs/original-vergleich.md, Karte 3527). Die Exe rechnet je gezeichnetem Bild, hier je Spielschritt.
class BackScroll {
public:
    static constexpr int kScrollTimeMs = 60;                  // ATTRIBUTEZ [BackPlane] ScrollTime
    static constexpr int kScrollDistX = 1, kScrollDistY = 0;  // ATTRIBUTEZ [BackPlane] ScrollDistX, ScrollDistY
    static constexpr float kCameraShare = -0.05f;             // Konstante der Exe bei 0x5eab3c

    BackScroll() = default;
    // start: Startpunkt des Levels (WWD), level: Maße der Hauptebene, plane: Maße der Ebene "Back" (alles Pixel).
    BackScroll(int start_x, int start_y, int level_w, int level_h, int plane_w, int plane_h)
        : x_(start_x), y_(start_y), level_w_(level_w), level_h_(level_h), plane_w_(plane_w), plane_h_(plane_h) {}

    // Ein Bild. cam: Weltstelle der linken oberen Ecke des Spielfelds; screen: ganzes Bild; play_w: Spielfeldbreite.
    void step(int cam_x, int cam_y, int screen_w, int screen_h, int play_w, int64_t now_ms) {
        int dx = cam_x - cam_x_, dy = cam_y - cam_y_;
        if (last_ms_ < 0) {
            // Die Exe merkt sich die Kameramitte des vorigen Bilds, anfangs 0: im ersten Bild zählt die ganze Mitte am
            // Start als Bewegung. Sie darf näher an den linken und rechten Rand als die Kamera hier (160 statt 240
            // Pixel bei 640x480). Nach einem Levelwechsel nimmt die Exe den Rest des vorigen Levels (nicht nachgebaut,
            // verschiebt nur das Muster).
            const int margin_x = screen_w / 2 - (screen_w - play_w), margin_y = screen_h / 2;
            dx = (std::min)((std::max)(x_, margin_x - 1), level_w_ - margin_x);
            dy = (std::min)((std::max)(y_, margin_y - 1), level_h_ - margin_y);
        }
        cam_x_ = cam_x;
        cam_y_ = cam_y;
        // Nur im fälligen Bild wird verschoben: die Kamerabewegung der Bilder dazwischen geht verloren, versäumte
        // Schritte werden nicht nachgeholt (beides wie in der Exe).
        if (last_ms_ >= 0 && now_ms - last_ms_ < kScrollTimeMs) return;
        last_ms_ = now_ms;
        x_ = moved(x_, dx, kScrollDistX, plane_w_);
        y_ = moved(y_, dy, kScrollDistY, plane_h_);
    }

    // Stelle der Ebene, die in der Mitte des Spielfelds liegt.
    int x() const { return x_; }
    int y() const { return y_; }

private:
    static int moved(int pos, int camera_delta, int dist, int size) {
        // Abschneiden wie __ftol: nach links und oben kostet schon ein Pixel Kamera einen ganzen Pixel.
        const int next = int(double(pos) - double(camera_delta) * double(kCameraShare)) + dist;
        return size > 0 ? ((next % size) + size) % size : next;
    }

    int x_ = 0, y_ = 0;
    int level_w_ = 0, level_h_ = 0, plane_w_ = 0, plane_h_ = 0;
    int cam_x_ = 0, cam_y_ = 0;
    int64_t last_ms_ = -1;
};

}  // namespace gruntz
