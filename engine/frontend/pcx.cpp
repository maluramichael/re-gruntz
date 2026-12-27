#include "frontend/pcx.h"

#include <algorithm>
#include <stdexcept>

namespace gruntz {
namespace {
constexpr size_t kHeaderSize = 128;
constexpr size_t kPaletteTail = 769;  // 0x0c plus 256 * 3 Byte
constexpr int kMaxSide = 4096;
constexpr size_t kMaxRatio = 32;  // a run is at most 63 pixels from two bytes
}  // namespace

PcxImage PcxImage::decode(ByteView data) {
    if (data.size < kHeaderSize) throw std::runtime_error("PCX: Datei kürzer als der Kopf");
    if (data[0] != 10) throw std::runtime_error("PCX: Herstellerbyte ist nicht 10");
    if (data[2] != 1) throw std::runtime_error("PCX: nur Lauflängen-Kodierung 1 wird gelesen");
    if (data[3] != 8) throw std::runtime_error("PCX: nur 8 Bit je Ebene werden gelesen");
    const int xmin = data.read<uint16_t>(4), ymin = data.read<uint16_t>(6);
    const int xmax = data.read<uint16_t>(8), ymax = data.read<uint16_t>(10);
    const int planes = data[0x41];
    const int bytes_per_line = data.read<uint16_t>(0x42);
    PcxImage img;
    img.width = xmax - xmin + 1;
    img.height = ymax - ymin + 1;
    img.planes = planes;
    if (img.width <= 0 || img.height <= 0 || img.width > kMaxSide || img.height > kMaxSide)
        throw std::runtime_error("PCX: unplausible Bildgröße");
    if (planes != 1 && planes != 3) throw std::runtime_error("PCX: nur 1 oder 3 Ebenen werden gelesen");
    if (bytes_per_line < img.width) throw std::runtime_error("PCX: Zeilenlänge kleiner als die Breite");

    // Palette am Ende nur bei einer Ebene (Kennbyte 0x0c davor).
    size_t stream_end = data.size;
    const uint8_t* palette = nullptr;
    if (planes == 1) {
        if (data.size < kHeaderSize + kPaletteTail || data[data.size - kPaletteTail] != 0x0c)
            throw std::runtime_error("PCX: 8-Bit-Bild ohne Palette am Dateiende");
        stream_end = data.size - kPaletteTail;
        palette = data.data + data.size - 768;
    }

    // Bildstrom entpacken: Zeile für Zeile, je Zeile alle Ebenen.
    const size_t line = size_t(bytes_per_line) * size_t(planes);
    const size_t total = line * size_t(img.height);
    if (total / kMaxRatio > stream_end - kHeaderSize)
        throw std::runtime_error("PCX: Bildstrom zu kurz für die Bildgröße");
    std::vector<uint8_t> raw;
    raw.reserve(total);
    size_t p = kHeaderSize;
    while (raw.size() < total) {
        if (p >= stream_end) throw std::runtime_error("PCX: Bildstrom endet zu früh");
        const uint8_t c = data.data[p++];
        if (c >= 0xc0) {
            if (p >= stream_end) throw std::runtime_error("PCX: Lauf ohne Wert am Ende");
            const uint8_t v = data.data[p++];
            const size_t n = (std::min)(size_t(c & 0x3f), total - raw.size());
            raw.insert(raw.end(), n, v);
        } else {
            raw.push_back(c);
        }
    }

    img.pixels.resize(size_t(img.width) * size_t(img.height));
    for (int y = 0; y < img.height; ++y) {
        const uint8_t* row = &raw[size_t(y) * line];
        uint32_t* dst = &img.pixels[size_t(y) * size_t(img.width)];
        for (int x = 0; x < img.width; ++x) {
            if (planes == 3) {
                dst[x] = rgb(row[x], row[bytes_per_line + x], row[2 * bytes_per_line + x]);
            } else {
                const uint8_t* c = palette + size_t(row[x]) * 3;
                dst[x] = rgb(c[0], c[1], c[2]);
            }
        }
    }
    return img;
}

Sprite PcxImage::to_sprite() const {
    Sprite s;
    s.width = width;
    s.height = height;
    s.pixels = pixels;
    s.opaque.assign(pixels.size(), 1);
    return s;
}

}  // namespace gruntz
