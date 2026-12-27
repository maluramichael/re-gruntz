#pragma once
// Smacker-Video (RAD Game Tools, "SMK2"/"SMK4") für die Filme von Gruntz (Karte 3265). Eigener Decoder nach der
// öffentlichen Formatbeschreibung (MultimediaWiki "Smacker"); ffmpeg libavcodec/smacker.c und smackaud.c nur gelesen,
// um Einzelheiten zu prüfen, nichts übernommen. SMACKW32.DLL wird nicht benutzt.
//
// Aufbau: Kopf 104 Byte (Breite, Höhe, Bilder, Bildrate, Flags, je Tonspur Größe und Rate, Größe der Bäume), dann je
// Bild u32 Größe (Bit 0 Schlüsselbild) und u8 Art (Bit 0 Palette, Bit 1+i Tonspur i), dann die vier Huffman-Bäume
// MMAP, MCLR, FULL, TYPE als Bitstrom (LSB zuerst), dann die Bilder. Ein Bild: Palettenänderung, Tonblöcke, Bilddaten
// in 4x4-Blöcken (MONO, FULL, SKIP, FILL), 8 Bit je Pixel mit Palette. Ton: DPCM mit Huffman-Bäumen.
//
// Die Filme stecken auf der CD in MOVIEZ/GRUNTZ.FEC (640x480) und GRUNTZLO.FEC (320x240): Kopf "FEC" 1.3, eine
// verschleierte Tabelle, danach die Smacker-Dateien unverschlüsselt hintereinander (find_smacker_movies).
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/bytes.h"

namespace gruntz {

class SmackerVideo {
public:
    // Liest den Kopf und die Bäume; wirft std::runtime_error bei kaputten Daten. data muss so lange leben wie das
    // Objekt.
    explicit SmackerVideo(ByteView data);
    ~SmackerVideo();
    SmackerVideo(const SmackerVideo&) = delete;
    SmackerVideo& operator=(const SmackerVideo&) = delete;

    int width() const { return width_; }
    int height() const { return height_; }
    int frames() const { return frames_; }
    double frame_ms() const { return frame_ms_; }
    // Gesamtgröße der Datei laut Kopf, höchstens die der Daten (zum Hintereinanderlesen in FEC).
    size_t total_size() const { return total_size_; }

    // Nächstes Bild dekodieren (false nach dem letzten). Bild: width*height Palettenindizes, Palette 256 x RGB.
    bool next_frame();
    int current_frame() const { return current_; }
    const std::vector<uint8_t>& pixels() const { return pixels_; }
    const uint32_t* palette() const { return palette_; }  // 0x00RRGGBB

    // Ganze Tonspur 0 als 16-Bit-PCM (verschränkt bei Stereo); rate/channels gesetzt, leer ohne Ton.
    std::vector<int16_t> decode_audio(int& rate, int& channels) const;

    struct Tree;  // Huffman-Baum (16 Bit) mit Wiederholungs-Cache

private:
    void decode_palette(const uint8_t* p, size_t size);
    void decode_video(const uint8_t* p, size_t size);

    ByteView data_;
    int width_ = 0, height_ = 0, frames_ = 0;
    double frame_ms_ = 100;
    bool v4_ = false;
    uint32_t audio_rate_ = 0;
    std::vector<uint32_t> frame_sizes_;
    std::vector<uint8_t> frame_types_;
    size_t first_frame_ = 0, total_size_ = 0;
    std::unique_ptr<Tree> mmap_, mclr_, full_, type_;
    int current_ = -1;
    size_t pos_ = 0;
    std::vector<uint8_t> pixels_;
    uint32_t palette_[256] = {};
};

// Smacker-Dateien in einem Behälter (FEC oder einzelne SMK): Startstellen der Köpfe "SMK2"/"SMK4" der Reihe nach.
std::vector<size_t> find_smacker_movies(ByteView data);

}  // namespace gruntz
