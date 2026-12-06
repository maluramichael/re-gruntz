#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "core/bytes.h"

namespace gruntz {

struct Rgb {
    uint8_t r = 0, g = 0, b = 0;
    bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }
};

// Schlüsselfarbe für durchsichtige Pixel: Magenta ff0084 (in 12.788 eingebetteten Paletten an Index 0) oder fc0284.
bool is_color_key(const Rgb& c);

// 256 Farben zu je 3 Byte, ohne Kopf (PAL-Dateien und das Ende eingebetteter PID-Paletten, 768 Byte).
// Herkunft: OpenClaw libwap/PalFile.cpp; belegt an GRUNTZ/PALETTEZ/*.PAL (alle 768 Byte).
struct Palette {
    std::array<Rgb, 256> colors{};
    static Palette decode(ByteView data);
};

// PID-Bild: 8 Bit Farbindex je Pixel plus Deckmaske.
// Kopf (32 Byte, Herkunft libwap/PidFile.cpp, Dizgruntled client/src/rez/getImageRez.ts):
//   0x00 u32 immer 10 (belegt an allen 19.953 PIDs in GRUNTZ.REZ), 0x04 u32 Flags, 0x08 Breite, 0x0c Höhe,
//   0x10 i32 Versatz x, 0x14 i32 Versatz y (Mittelpunkt des Bilds relativ zur Objektposition),
//   0x18, 0x1c unbekannt (meist 0).
// Pixel ab 0x20, zeilenweise. Mit Flag kRle: Byte > 128 überspringt (Byte - 128) Pixel (durchsichtig),
// sonst folgen Byte Farbindizes. Ohne kRle: Byte > 192 wiederholt das nächste Byte (Byte - 192) mal,
// sonst ist es ein einzelner Farbindex.
// Mit kEmbeddedPalette liegen die letzten 768 Byte als Palette in der Datei.
struct PidImage {
    enum Flags : uint32_t {
        kTransparent = 1,  // Bild hat durchsichtige Stellen (vermutet; durchsichtig sind übersprungene Pixel und die
                           // Schlüsselfarbe)
        kRle = 32,         // Lauflängen mit übersprungenen Pixeln (libwap: "compression")
        kEmbeddedPalette = 128,  // eigene Palette am Dateiende
    };

    int width = 0;
    int height = 0;
    int offset_x = 0;
    int offset_y = 0;
    uint32_t flags = 0;
    std::vector<uint8_t> pixels;  // Farbindex je Pixel
    std::vector<uint8_t> opaque;  // 1 = sichtbar
    bool has_palette = false;
    Palette palette;

    static PidImage decode(ByteView data);
};

}  // namespace gruntz
