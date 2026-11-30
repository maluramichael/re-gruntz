#pragma once
#include <cstdint>
#include <vector>

#include "core/bytes.h"
#include "gfx/surface.h"

namespace gruntz {

// PCX-Bild (ZSoft) aus GRUNTZ.REZ, fertig in 32 Bit (0x00RRGGBB).
// Aufbau nach der öffentlichen ZSoft-Beschreibung ("ZSoft PCX File Format Technical Reference Manual"):
//   Kopf 128 Byte: 0x00 Hersteller (10), 0x01 Version, 0x02 Kodierung (1 = Lauflänge), 0x03 Bit je Pixel und Ebene,
//   0x04 u16 xmin, ymin, xmax, ymax, 0x41 Anzahl Ebenen, 0x42 u16 Byte je Zeile und Ebene.
//   Danach der Bildstrom: Byte mit den oberen zwei Bits gesetzt (>= 0xc0) wiederholt das nächste Byte
//   (Byte & 0x3f) mal, sonst steht es für sich. Je Bildzeile folgen die Ebenen hintereinander (R, G, B).
//   Bei 8 Bit mit einer Ebene liegt am Dateiende 0x0c und eine Palette mit 256 * 3 Byte.
// Belegt an allen 35 PCX in GRUNTZ.REZ (Fassung 1.01): alle Version 5, Kodierung 1, 8 Bit, 640x480,
// 34 davon mit 3 Ebenen (24 Bit, ohne Palette), nur STATEZ/CREDITZ/SCREENZ/CREDITS.PCX mit einer Ebene und Palette.
// Der Bildstrom wird am Stück gelesen, Läufe dürfen also über Zeilen- und Ebenengrenzen gehen.
struct PcxImage {
    int width = 0;
    int height = 0;
    int planes = 0;  // 1 (Palette) oder 3 (RGB)
    std::vector<uint32_t> pixels;

    static PcxImage decode(ByteView data);
    // Als Sprite ohne durchsichtige Stellen, Versatz 0.
    Sprite to_sprite() const;
};

}  // namespace gruntz
