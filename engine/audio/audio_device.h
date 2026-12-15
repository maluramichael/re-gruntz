#pragma once
// Tonausgabe über DirectSound 8 (dsound.dll, auf XP SP3 immer vorhanden; audio_device_dsound.cpp), unter macOS über
// re::sdl::AudioOutput aus anvil (audio_device_sdl.cpp), ohne Miles (MSS32.DLL bleibt unbenutzt). Ein Ringpuffer von
// 500 ms, den ein eigener Faden alle 10 ms rund 100 ms vor dem Abspielzeiger aus dem Mischer füllt. Aufbau wie
// AudioDevice in re-nfsu (engine/audio/device.cpp).
//
// Ohne Soundkarte (oder wenn DirectSound fehlschlägt) bricht nichts ab: das Gerät läuft still weiter, der
// Faden mischt dann in einen Wegwerfpuffer im Takt der Uhr, damit Töne trotzdem enden und playing()
// dasselbe meldet wie mit Ausgabe.
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <string>

#include "audio/lock.h"
#include "audio/mixer.h"
#include "platform/os.h"

#ifdef _WIN32
#include "audio/com_ptr.h"

struct IDirectSound8;
struct IDirectSoundBuffer;
#else
namespace re::sdl {
class AudioOutput;
}  // namespace re::sdl
#endif

namespace gruntz {

class GameData;

class AudioDevice {
public:
    // `window`: Fenster für SetCooperativeLevel (nullptr: Desktop). Der Puffer spielt mit
    // DSBCAPS_GLOBALFOCUS auch ohne Fokus. Wirft nie wegen fehlender Hardware.
    AudioDevice(HWND window, const GameData& data, uint32_t rate = Mixer::kDefaultRate);
    ~AudioDevice();
    AudioDevice(const AudioDevice&) = delete;
    AudioDevice& operator=(const AudioDevice&) = delete;

    // false: keine Ausgabe (still), alles andere funktioniert weiter.
#ifdef _WIN32
    bool has_output() const { return output_; }
#else
    bool has_output() const;
#endif

    // Spielt eine WAV aus den Archiven. Pfad wie im Archiv, mit oder ohne ".WAV", Groß/klein und '\\' egal:
    // "GAME/SOUNDZ/FLAGRISE", "VOICES/ACKNOWLEDGE/SELECTGRUNT1A", "AREA1/SOUNDZ/AMBIENT/BIRDS".
    // VOICES/ liegt in GRUNTZ.VRZ, der Rest in GRUNTZ.REZ (GameData sucht in beiden).
    // Fehlt die Datei oder ist sie unlesbar: Meldung ins Log (einmal je Pfad) und Rückgabe 0.
    SoundHandle play(const std::string& rez_path, float volume = 1.0f, bool loop = false, float pan = 0.0f);
    void stop(SoundHandle h) { mixer_.stop(h); }
    void stop_all() { mixer_.stop_all(); }
    bool playing(SoundHandle h) { return mixer_.playing(h); }
    // Hörbare Stelle: gemischt minus Vorlauf des Ringpuffers. -1, wenn der Ton nicht läuft.
    int position_ms(SoundHandle h);
    void set_volume(SoundHandle h, float volume) { mixer_.set_volume(h, volume); }
    void set_pan(SoundHandle h, float pan) { mixer_.set_pan(h, pan); }
    void set_master_volume(float v) { mixer_.set_master_volume(v); }

    // Dekodierte WAV aus dem Zwischenspeicher (einmal je Pfad), nullptr wenn sie fehlt.
    std::shared_ptr<const SoundClip> clip(const std::string& rez_path);
    Mixer& mixer() { return mixer_; }

    // Für Diagnose.
    uint64_t frames_written() const;
    uint32_t underruns() const { return underruns_; }

private:
    const GameData& data_;
    Mixer mixer_;
    CriticalSection cache_lock_;
    std::map<std::string, std::shared_ptr<const SoundClip>> cache_;  // nullptr = fehlt (schon gemeldet)
    std::atomic<uint32_t> underruns_{0};

#ifdef _WIN32
    void open_direct_sound(HWND window);
    void start_thread();
    static unsigned __stdcall thread_main(void* self);
    void run();
    void service();
    void service_silent();
    void fill(uint32_t offset, uint32_t bytes);

    ComPtr<IDirectSound8> ds_;
    ComPtr<IDirectSoundBuffer> primary_;
    ComPtr<IDirectSoundBuffer> buffer_;
    uint32_t buffer_bytes_ = 0;
    uint32_t ahead_bytes_ = 0;
    uint32_t write_pos_ = 0;

    HANDLE stop_event_ = nullptr;
    HANDLE thread_ = nullptr;
    LARGE_INTEGER silent_start_ = {}, qpc_freq_ = {};
    uint64_t silent_frames_ = 0;
    std::atomic<bool> output_{false};
    std::atomic<uint64_t> frames_written_{0};
#else
    std::unique_ptr<re::sdl::AudioOutput> out_;
#endif
};

}  // namespace gruntz
