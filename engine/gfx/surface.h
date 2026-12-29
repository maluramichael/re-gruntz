#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace gruntz {

struct Palette;
struct PidImage;
struct PngImage;

// Fertiges Bild in 32 Bit (0x00RRGGBB) mit Deckmaske, Versatz wie im PID (Mittelpunkt relativ zum Ankerpunkt).
struct Sprite {
    int width = 0;
    int height = 0;
    int offset_x = 0;
    int offset_y = 0;
    std::vector<uint32_t> pixels;
    std::vector<uint8_t> opaque;
    std::vector<uint8_t> alpha;  // leer: deckend nach opaque; sonst Deckkraft je Pixel (Lichtbilder, from_light)
    bool brighten = false;       // Scheinwerfer (from_brighten): alpha ist der Farbindex, blit hellt den Grund auf
    bool darken = false;         // Regenwolke (from_darken): ebenso, blit dunkelt den Grund ab

    // Nutzt die eingebettete Palette des Bilds, sonst fallback. remap (optional, 256 Einträge)
    // ersetzt Farbindizes vor dem Nachschlagen (für Teamfarben).
    static Sprite from_pid(const PidImage& img, const Palette* fallback, const uint8_t* remap = nullptr);
    // Lichtbild (GAME/IMAGEZ/LIGHTING): ohne Palette, der Farbindex ist die Deckkraft, die Farbe gibt der Code vor
    // (Dizgruntled rez/getImageRez.ts: Farbe + Index als Alpha).
    static Sprite from_light(const PidImage& img, uint32_t color);
    // Scheinwerfer wie in Gruntz.exe (Zeichenmodus 7 mit der Aufhelltabelle, FUN_0054f360, Karte 3538).
    static Sprite from_brighten(const PidImage& img);
    // Regenwolke wie in Gruntz.exe: Zeichenmodus 7 mit der Tabelle der Farbe 0x202020 (FUN_0054f5f0).
    static Sprite from_darken(const PidImage& img);
    // The picture of a mod (docs/modding.md), at the anchor of the one it replaces.
    static Sprite from_png(const PngImage& img, int offset_x, int offset_y);
    // Multiplies the opacity, in percent.
    void fade(int percent);
};

// Bildspeicher in 32 Bit, in den die Szene per Software gezeichnet wird. Gruntz zeichnet im Original
// 8-Bit-Bilder über DirectDraw (tomalla5120x/gruntz README); hier wird gleich in RGB gemischt, weil fast
// jedes PID eine eigene Palette trägt.
class Surface {
public:
    Surface(int width, int height);

    int width() const { return width_; }
    int height() const { return height_; }
    uint32_t* pixels() { return pixels_.data(); }
    const uint32_t* pixels() const { return pixels_.data(); }

    void clear(uint32_t color);
    void fill_rect(int x, int y, int w, int h, uint32_t color);
    // Zeichnet die linke obere Ecke des Sprites bei (x, y), geschnitten am Rand.
    void blit(const Sprite& s, int x, int y, bool mirror = false);
    // Zeichnet ein Sprite um seinen Ankerpunkt (ax, ay): Mitte des Bilds liegt bei Anker + Versatz (WAP-Regel,
    // Dizgruntled draw/SpriteBank.ts: left = offsetX - width / 2).
    void blit_anchored(const Sprite& s, int ax, int ay, bool mirror = false);

    // Füllt alles außerhalb des Rechtecks (x, y, w, h) mit einer unscharfen, abgedunkelten Kopie seines Inhalts,
    // über das ganze Bild gestreckt (Ränder breiter Fenster ums 640x480-Menü, wie re-sacredgold make_backdrop).
    void fill_backdrop(int x, int y, int w, int h);

    // 24-Bit-BMP, unten nach oben, wie es Windows erwartet.
    void save_bmp(const std::string& path) const;

private:
    int width_;
    int height_;
    std::vector<uint32_t> pixels_;
};

constexpr uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return (uint32_t(r) << 16) | (uint32_t(g) << 8) | b;
}

}  // namespace gruntz
