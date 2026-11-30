#pragma once
#include <cstdint>
#include <vector>

#include "core/bytes.h"

namespace gruntz {

// Entpackt einen Deflate-Strom (RFC 1951). Eigene Umsetzung nach dem RFC, ohne zlib.
// expected_size ist nur eine Vorbelegung für den Ausgabepuffer.
std::vector<uint8_t> inflate_raw(ByteView in, size_t expected_size = 0);

// zlib-Rahmen (RFC 1950): 2 Byte Kopf, Deflate-Strom, Adler-32 am Ende (wird geprüft).
// WWD-Level speichern ihren Hauptblock so (Kopf 0x78 0x9c, gesehen in AREA1/WORLDZ/LEVEL1.WWD).
std::vector<uint8_t> zlib_decompress(ByteView in, size_t expected_size = 0);

}  // namespace gruntz
