#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"

namespace gruntz {

// ANI-Datei: Abfolge von Bildern eines Bildersatzes mit Dauer je Bild.
// Aufbau (Herkunft: OpenClaw libwap/AniFile.cpp, Dizgruntled client/src/rez/getAnimationRez.ts):
//   Kopf 32 Byte: 0x0c u32 Anzahl Bilder, 0x10 u32 Länge des Bildersatz-Pfads, Rest unbekannt.
//   Danach der Pfad (ohne Nullbyte), dann je Bild 20 Byte:
//     0x00 u16 Flags (Bit 1: es folgt ein Ereignis, z. B. ein Ton, als Zeichenkette bis Nullbyte),
//     0x08 u16 Bildnummer (FRAMEnnn im Bildersatz), 0x0a u16 Dauer in ms, Rest unbekannt.
struct AnimationFrame {
    uint16_t flags = 0;
    uint16_t image = 0;
    uint16_t duration_ms = 0;
    std::string event;
};

struct Animation {
    std::string image_set;  // im Kopf genannter Bildersatz (oft leer oder ein Pfad des Originalrechners)
    std::vector<AnimationFrame> frames;

    static Animation decode(ByteView data);
    int total_duration_ms() const;
};

}  // namespace gruntz
