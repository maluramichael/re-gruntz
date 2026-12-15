#pragma once
// Kleiner Software-Synthesizer für die Videoaufnahme (HANDBUCH.md Abschnitt 42): spielt MIDI-Kurznachrichten mit den
// Klängen der gm.dls, die Windows für seinen eigenen Synthesizer mitbringt. Die Datei wird nur gelesen, nicht
// mitgeliefert. Aufbau nach "Downloadable Sounds Level 1" (MMA). Vereinfacht: nur die Lautstärke-Hüllkurve, keine
// LFOs, keine Filter. Das Spiel selbst spielt weiter über midiOut (music_player.h).
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/bytes.h"

namespace gruntz {

struct DlsWave {
    uint32_t rate = 22050;
    std::vector<int16_t> samples;  // mono
};

struct DlsRegion {
    int key_low = 0, key_high = 127, vel_low = 0, vel_high = 127, key_group = 0;
    size_t wave = 0;
    int unity = 60;
    int fine_cents = 0;
    float gain = 1.0f;
    float pan = 0.0f;  // -0.5 .. 0.5
    bool loop = false;
    uint32_t loop_start = 0, loop_length = 0;
    float attack = 0.0f, decay = 0.0f, release = 0.1f;  // Sekunden (Abfall und Ausklang: Zeit für 96 dB)
    float sustain = 1.0f;                               // 0 .. 1 des Hüllkurvenbereichs
};

struct DlsBank {
    struct Instrument {
        bool drum = false;
        int program = 0;
        std::vector<DlsRegion> regions;
    };
    std::vector<Instrument> instruments;
    std::vector<DlsWave> waves;

    // Wirft std::runtime_error bei kaputten Dateien.
    static std::shared_ptr<const DlsBank> parse(ByteView file);
    // Die gm.dls des Systems; nullptr, wenn sie fehlt oder kaputt ist.
    static std::shared_ptr<const DlsBank> system_gm();
    const Instrument* instrument(bool drum, int program) const;
};

class Synth {
public:
    Synth(std::shared_ptr<const DlsBank> bank, uint32_t rate);
    // Kurznachricht wie midiOutShortMsg: Status | Daten1 << 8 | Daten2 << 16.
    void send(uint32_t message);
    // Addiert `frames` Zeitpunkte Stereo (verschränkt L R, 16-Bit-Maßstab) auf out.
    void render(float* out, size_t frames);
    size_t voice_count() const { return voices_.size(); }

private:
    struct Channel {
        int program = 0, volume = 100, expression = 127, pan = 64, bend = 8192, bend_range = 2;
        int rpn_msb = 127, rpn_lsb = 127;
        bool sustain = false;
    };
    struct Voice {
        const DlsRegion* region = nullptr;
        const DlsWave* wave = nullptr;
        int channel = 0, key = 0, velocity = 0;
        double pos = 0;
        float env_db = 0, attack_level = 0, last_left = 0, last_right = 0;
        int stage = 0;      // 0 Anstieg, 1 Abfall und Halten, 2 Ausklang
        bool held = false;  // losgelassen, aber das Haltepedal ist getreten
    };
    void note_on(int channel, int key, int velocity);
    void note_off(int channel, int key);
    void control(int channel, int number, int value);
    bool mix(Voice& v, float* out, size_t frames);

    std::shared_ptr<const DlsBank> bank_;
    uint32_t rate_;
    Channel channels_[16];
    std::vector<Voice> voices_;
};

}  // namespace gruntz
