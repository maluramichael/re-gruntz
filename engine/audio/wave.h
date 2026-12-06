#pragma once
// WAV-Dateien aus GRUNTZ.REZ (*/SOUNDZ/...) und GRUNTZ.VRZ (VOICES/...).
// Befund am Archiv (alle 523 + 1517 Dateien, Zählung in tests/test_audio.cpp): nur RIFF/WAVE mit
// unkomprimiertem PCM (Formatkennung 1), 8 Bit vorzeichenlos oder 16 Bit mit Vorzeichen, mono oder stereo,
// 22050 Hz (bis auf zwei Dateien mit 11025 Hz). Kein ADPCM. Zwei Dateien tragen zusätzlich einen
// "fact"-Block, der übersprungen wird. Aufbau RIFF/WAVE nach der öffentlichen Microsoft-Beschreibung
// (Multimedia Programming Interface and Data Specifications 1.0, 1991).
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/bytes.h"

namespace gruntz {

struct PcmFormat {
    uint16_t channels = 0;  // 1 oder 2
    uint16_t bits = 0;      // 8 (vorzeichenlos) oder 16 (mit Vorzeichen)
    uint32_t rate = 0;      // Abtastrate in Hz

    uint32_t frame_bytes() const { return uint32_t(channels) * (bits / 8u); }
};

// Sicht auf eine WAV-Datei im Archiv (keine Kopie der Proben).
struct WaveSound {
    PcmFormat format;
    ByteView samples;                 // Inhalt des "data"-Blocks
    std::vector<std::string> chunks;  // Blocknamen in Dateireihenfolge, z. B. "fmt ", "data"

    uint32_t frames() const { return format.frame_bytes() ? uint32_t(samples.size / format.frame_bytes()) : 0; }
    double seconds() const { return format.rate ? double(frames()) / format.rate : 0.0; }

    // Wirft std::runtime_error, wenn die Datei kein PCM-WAV mit 8/16 Bit und 1/2 Kanälen ist.
    static WaveSound decode(ByteView riff);
};

// Proben als 16 Bit mit Vorzeichen, verschränkt (L R L R bei stereo). So mischt der Mischer.
struct SoundClip {
    uint32_t rate = 0;
    uint16_t channels = 0;
    std::vector<int16_t> samples;

    size_t frames() const { return channels ? samples.size() / channels : 0; }
    double seconds() const { return rate ? double(frames()) / rate : 0.0; }

    static std::shared_ptr<const SoundClip> from_wave(const WaveSound& wave);
};

// Baut eine WAV-Datei (PCM 16 Bit) aus verschränkten Proben, z. B. für Prüfdateien nach .local/.
std::vector<uint8_t> encode_wav(const int16_t* samples, size_t frames, uint16_t channels, uint32_t rate);

}  // namespace gruntz
