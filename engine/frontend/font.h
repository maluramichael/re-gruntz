#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"

namespace gruntz {

class Surface;

// Schrift aus LARGE.FNT, MEDIUM.FNT, SMALL.FNT, TINY.FNT (liegen im Spielverzeichnis, nicht im Archiv).
// Aufbau, selbst an den vier Dateien untersucht (30.11.2026, Fassung 1.01):
//   0x00 u32 Anzahl Zeichen (in allen vier Dateien 256, Index = Zeichencode),
//   danach je Zeichen u32 Breite, u32 Höhe und Breite * Höhe Byte, zeilenweise von oben.
//   Die Summe geht in allen vier Dateien genau bis zum Dateiende auf (LARGE 184.772, MEDIUM 81.180,
//   SMALL 47.748, TINY 32.692 Byte).
//   Fehlende Zeichen haben Breite und Höhe 0: LARGE, MEDIUM und SMALL haben 106 Zeichen (Codes 21 bis 126,
//   21 bis 31 sind leere Kästchen), TINY hat alle 256 mit 10 bis 16 Pixel Breite.
//   Alle vorhandenen Zeichen einer Schrift sind gleich hoch: LARGE 64, MEDIUM 42, SMALL 32, TINY 16.
//   Die Breite enthält schon den Abstand zum nächsten Zeichen (leere Spalten links und rechts).
// Pixelwerte: 0 ist leer, 255 voll. LARGE und MEDIUM nutzen dazu 64, 72, 128, 136, 192, 200, SMALL 128, 160, 192,
// TINY nur 0 und 255. Die Zwischenwerte sitzen an den Rändern der Striche (geglättete Kanten).
// Vermutet: der Wert ist die Deckkraft, das Spiel färbt die Schrift selbst ein. Belegt ist nur die Lage der Werte.
// Hinweis: tomalla5120x/gruntz gruntz/font.cpp beschreibt denselben Aufbau; gelesen, nichts übernommen, der Befund
// oben stammt aus den Dateien selbst.
class BitmapFont;
// Bricht Text an Leerzeichen um, sodass jede Zeile höchstens max_width breit ist (Abspann, Levelnamen, Hilfetexte).
std::vector<std::string> wrap_text(const BitmapFont& f, const std::string& text, int max_width);

// Große Meldung wie im Original ("Click a mouse button ...", Karte 3465): umbrochen auf w - 40, als Block mittig im
// Rechteck, reines Gelb mit schwarzem Schatten um (2, 3). Gemessen an Aufnahmen mit MEDIUM.FNT.
void draw_prompt(Surface& s, const BitmapFont& f, const std::string& text, int x, int y, int w, int h);
// Eine Zeile derselben Art mit linker oberer Ecke bei (x, y).
void draw_prompt_line(Surface& s, const BitmapFont& f, const std::string& line, int x, int y);

class BitmapFont {
public:
    struct Glyph {
        int width = 0;
        int height = 0;
        std::vector<uint8_t> coverage;  // 0..255 je Pixel
    };

    static BitmapFont decode(ByteView data);
    // Liest die Datei; wirft mit Pfad, wenn sie fehlt oder nicht lesbar ist.
    static BitmapFont load(const std::string& path);

    int glyph_count() const { return int(glyphs_.size()); }
    // Zeichen mit Breite und Höhe größer 0.
    int present_glyphs() const;
    // Höhe der höchsten Zeichen (Zeilenhöhe).
    int height() const { return height_; }
    const Glyph* glyph(unsigned char c) const;

    // UTF-8, such as a file name, as text for draw and text_width: '?' for every character the font does not have.
    std::string drawable(const std::string& utf8) const;
    int text_width(const std::string& text) const;
    // Zeichnet Text mit linker oberer Ecke bei (x, y) in der Farbe color, die Deckkraft kommt aus der Schrift.
    // Fehlende Zeichen werden als Lücke in der Breite eines Leerzeichens übersprungen.
    void draw(Surface& s, int x, int y, const std::string& text, uint32_t color) const;
    // Wie draw, zuerst ein dunkler Schatten um (shadow, shadow) versetzt.
    void draw_shadowed(Surface& s, int x, int y, const std::string& text, uint32_t color, int shadow = 2) const;
    // Waagerecht zentriert um cx.
    void draw_centered(Surface& s, int cx, int y, const std::string& text, uint32_t color, int shadow = 2) const;

private:
    std::vector<Glyph> glyphs_;
    int height_ = 0;
};

}  // namespace gruntz
