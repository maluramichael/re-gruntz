#pragma once
// Maus im Spiel: Fensterpixel -> Bildpixel (Surface) -> Weltpixel, und aus dem Tastenzustand je Bild die Befehle
// Klick, Rahmen (Ziehen mit links) und Rechtsklick. Keine Windows-Header, damit die Tests ohne Fenster laufen.
// Bedienung nach docs/module-game.md (Dizgruntled game/InputController.ts): Linksklick wählt einen eigenen Grunt
// oder ist ein Werkzeugbefehl, Ziehen mit links wählt im Rahmen, Rechtsklick lässt laufen.
#include <vector>

namespace gruntz {

// Fensterpixel auf Bildpixel: das Bild (surface_w x surface_h) wird auf die ganze Fensterfläche gestreckt
// (Window::present per StretchDIBits), also auch bei -scale 2 und bei vergrößertem Fenster richtig.
void window_to_surface(int window_x, int window_y, int window_w, int window_h, int surface_w, int surface_h, int& x, int& y);

// Bildgröße zur Fenstergröße: gleichmäßig skaliert, sodass mindestens min_w x min_h Bildpixel sichtbar sind. Eine
// Achse ist genau das Minimum, die andere zeigt so viel mehr, wie das Seitenverhältnis des Fensters hergibt (statt
// Verzerrung oder schwarzer Balken).
void view_size(int window_w, int window_h, int min_w, int min_h, int& w, int& h);

// Bildpixel auf Weltpixel der Hauptebene (ohne Parallaxe): Kamera ist die Weltposition der linken oberen Bildecke.
inline void surface_to_world(int x, int y, int cam_x, int cam_y, int& wx, int& wy) {
    wx = cam_x + x;
    wy = cam_y + y;
}

// Zustand der Maus in einem Bild, in Bildpixeln (-1: unbekannt, z. B. bevor die Maus das Fenster berührt hat).
struct PointerInput {
    int x = -1, y = -1;
    bool left = false, right = false;
    bool shift = false;
};

struct PointerAction {
    enum class Kind { Click, Box, RightClick };
    Kind kind = Kind::Click;
    int x0 = 0, y0 = 0;  // Klick: Stelle; Rahmen: Startpunkt
    int x1 = 0, y1 = 0;  // Rahmen: Endpunkt
    bool shift = false;  // zur Auswahl hinzufügen
};

// Erkennt Klicks und Rahmen aus dem Tastenzustand je Bild (Flanken). Ein Linksklick löst beim Loslassen aus, wenn
// sich die Maus seit dem Drücken um höchstens kDragThreshold Pixel bewegt hat, sonst ist es ein Rahmen. Der
// Rechtsklick löst beim Drücken aus. Tasten, die beim Start (oder nach reset) gedrückt sind, zählen erst nach dem
// Loslassen.
class PointerTracker {
public:
    static constexpr int kDragThreshold = 4;

    std::vector<PointerAction> update(const PointerInput& in);
    void reset();

    // Läuft gerade ein Rahmen? Dann liefert drag_rect die Ecken in Bildpixeln (zum Zeichnen).
    bool dragging() const { return pressed_ && dragging_; }
    void drag_rect(int& x0, int& y0, int& x1, int& y1) const;

private:
    bool armed_ = false;
    bool was_left_ = false, was_right_ = false;
    bool pressed_ = false;
    bool dragging_ = false;
    int start_x_ = 0, start_y_ = 0;
    int last_x_ = 0, last_y_ = 0;
};

}  // namespace gruntz
