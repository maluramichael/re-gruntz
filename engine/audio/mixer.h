#pragma once
// Software-Mischer: mehrere gleichzeitige Töne (Geräusche, Stimmen, Ambient-Schleifen), jeder mit eigener
// Lautstärke, Balance und Abtastrate, gemischt zu 16-Bit-Stereo in der Ausgaberate. Kennt kein DirectSound:
// Tests mischen ohne Gerät in einen Puffer, AudioDevice (audio_device.h) pumpt denselben Mischer in den
// DirectSound-Puffer. Alle öffentlichen Aufrufe sind fadensicher.
// Eigener Entwurf (Aufbau wie der Mischer in re-nfsu). Wie das Original mischt (Miles MSS32.DLL), ist
// nicht untersucht und wird nicht nachgebaut.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "audio/lock.h"
#include "audio/wave.h"

namespace gruntz {

// Kennung eines laufenden Tons. 0 heißt "kein Ton" (z. B. Datei fehlt). Kennungen werden nicht wiederverwendet.
using SoundHandle = uint32_t;

class Mixer {
public:
    // 22050 Hz: Abtastrate fast aller WAVs im Archiv (2038 von 2040), dann muss kaum umgerechnet werden.
    static constexpr uint32_t kDefaultRate = 22050;
    // Höchstzahl gleichzeitiger Töne; wird sie erreicht, weicht der älteste Ton ohne Schleife.
    static constexpr size_t kMaxVoices = 32;

    explicit Mixer(uint32_t rate = kDefaultRate);
    Mixer(const Mixer&) = delete;
    Mixer& operator=(const Mixer&) = delete;

    uint32_t rate() const { return rate_; }

    // volume 0..1 (darüber verstärkt, das Ergebnis wird begrenzt), pan -1 links .. 0 Mitte .. 1 rechts.
    // loop = true spielt den Ton im Kreis, bis stop() kommt (Ambient, Teleporter, Rollkugel).
    SoundHandle play(std::shared_ptr<const SoundClip> clip, float volume = 1.0f, bool loop = false, float pan = 0.0f);
    void stop(SoundHandle h);
    void stop_all();
    void set_volume(SoundHandle h, float volume);
    void set_pan(SoundHandle h, float pan);
    // true, solange der Ton läuft (endet von selbst, wenn er ohne Schleife ausgespielt ist).
    bool playing(SoundHandle h);
    // Bis wohin der Ton gemischt ist, in ms seit seinem Anfang; -1, wenn er nicht läuft.
    int position_ms(SoundHandle h);
    size_t voice_count();
    void set_master_volume(float v);

    // Mischt `frames` Zeitpunkte 16-Bit-Stereo (verschränkt L R) nach out und rückt alle Töne vor.
    void render(int16_t* out, size_t frames);
    // Zahl der Ausgabewerte, die bisher auf den 16-Bit-Bereich begrenzt werden mussten.
    uint64_t clipped() const { return clipped_; }

private:
    struct Voice {
        SoundHandle handle = 0;
        std::shared_ptr<const SoundClip> clip;
        uint64_t pos = 0;   // Leseposition in Eingabe-Zeitpunkten, Festkomma 32.32
        uint64_t step = 0;  // Vorschub je Ausgabe-Zeitpunkt, Festkomma 32.32
        float volume = 1, pan = 0;
        bool loop = false;
    };
    Voice* find(SoundHandle h);
    // Addiert die Stimme in mix_; false, wenn sie zu Ende ist.
    bool mix_voice(Voice& v, size_t frames);

    uint32_t rate_;
    float master_ = 1.0f;
    SoundHandle next_handle_ = 1;
    CriticalSection lock_;
    std::vector<Voice> voices_;
    std::vector<float> mix_;
    uint64_t clipped_ = 0;
};

}  // namespace gruntz
