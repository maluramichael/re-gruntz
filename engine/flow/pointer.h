#pragma once
// Maus im Spiel: Fensterpixel -> Bildpixel (Surface) -> Weltpixel, und aus dem Tastenzustand je Bild die Befehle
// Klick, Rahmen (Ziehen mit links) und Rechtsklick. Keine Windows-Header, damit die Tests ohne Fenster laufen.
// Bedienung nach der Spielhilfe "Using the Mouse" (flow/level_pointer.cpp): Linksklick wählt einen eigenen Grunt oder
// benutzt Werkzeug bzw. Spielzeug, wenn der Zeiger das Symbol zeigt, sonst läuft die Auswahl hin; Ziehen mit links
// wählt im Rahmen, Rechtsklick lässt laufen oder greift an.
#include <vector>

namespace gruntz {

// Bild im Fenster: Bildgröße (Surface) und die Stelle, an die Window::present es streckt.
struct ViewFit {
    int view_w = 0, view_h = 0;                          // Bildpixel
    int dest_x = 0, dest_y = 0, dest_w = 0, dest_h = 0;  // Fensterpixel, darf über den Rand ragen
    int scale = 0;                                       // ganzzahliger Faktor, 0 = gebrochen
};

// Bildgröße zur Fenstergröße, gleichmäßig skaliert (nie verzerrt): mindestens min_w x min_h Bildpixel sichtbar,
// was das Fenster mehr hat, zeigt mehr Welt statt Ränder.
// integer_scale: ganzzahliger Faktor (scharfe Pixel). Gerundet auf den nächsten ganzen Faktor, solange die
// Mindestfläche dabei höchstens rund 10 % über das Fenster ragt, sonst abgerundet (Regel aus re-sacredgold
// make_ui_scale). Das Bild ist dann aufgerundet Fenster/Faktor groß und mittig, angeschnittene Pixel liegen
// gleichmäßig an den Rändern. Gebrochen statt ganzzahlig, wenn das Fenster kleiner als die Mindestfläche ist oder
// der ganze Faktor das Bild um mehr als ein Viertel verkleinern würde (z. B. 1,78 -> 1).
ViewFit fit_view(int window_w, int window_h, int min_w, int min_h, bool integer_scale);

// Fensterpixel auf Bildpixel nach fit_view (Window::present streckt das Bild auf dest).
void window_to_surface(int window_x, int window_y, const ViewFit& fit, int& x, int& y);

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
    bool ctrl = false;  // Strg+Linksklick wählt einen Grunt ab oder an (Hilfe "Hot Keyz")
};

struct PointerAction {
    enum class Kind { Click, Box, RightClick };
    Kind kind = Kind::Click;
    int x0 = 0, y0 = 0;  // Klick: Stelle; Rahmen: Startpunkt
    int x1 = 0, y1 = 0;  // Rahmen: Endpunkt
    bool shift = false;  // zur Auswahl hinzufügen
    bool ctrl = false;   // an- oder abwählen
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
