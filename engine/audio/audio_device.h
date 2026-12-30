#pragma once
// The sounds of the archives on the sound device: re::Mixer behind re::AudioOutput of anvil (DirectSound 8 on Windows,
// SDL2 elsewhere), without Miles (MSS32.DLL stays unused).
//
// Without a sound card and in background mode nothing breaks off: the output pulls the mixer at the pace of the clock
// and drops the samples, so sounds still end and playing() tells the same as with output.
#include <string>

#include "audio/clip_cache.h"
#include "re/audio_output.h"
#include "re/mixer.h"

namespace gruntz {

class GameData;

class AudioDevice {
public:
    // Never throws for missing hardware.
    explicit AudioDevice(const GameData& data);

    // false: no output (silent), everything else keeps working.
    bool has_output() const { return output_.has_output(); }

    // Plays a WAV of the archives. Path as in the archive, with or without ".WAV", any case and either slash:
    // "GAME/SOUNDZ/FLAGRISE", "VOICES/ACKNOWLEDGE/SELECTGRUNT1A", "AREA1/SOUNDZ/AMBIENT/BIRDS".
    // VOICES/ lies in GRUNTZ.VRZ, the rest in GRUNTZ.REZ (GameData looks in both).
    // 0 when the file is missing or broken, which is logged once per path.
    re::SoundHandle play(const std::string& rez_path, float volume = 1.0f, bool loop = false, float pan = 0.0f);
    void stop(re::SoundHandle h) { mixer_.stop(h); }
    void stop_all() { mixer_.stop_all(); }
    bool playing(re::SoundHandle h) const { return mixer_.playing(h); }
    // What is audible: how far the sound is mixed minus what the output is ahead. -1 when it does not run.
    int position_ms(re::SoundHandle h) const;
    void set_volume(re::SoundHandle h, float volume) { mixer_.set_volume(h, volume); }
    void set_pan(re::SoundHandle h, float pan) { mixer_.set_pan(h, pan); }
    void set_master_volume(float v) { mixer_.set_master_volume(v); }

    re::Mixer& mixer() { return mixer_; }

private:
    ClipCache clips_;
    re::Mixer mixer_;
    re::AudioOutput output_;  // the last member: its thread pulls mixer_ and has to end first
};

}  // namespace gruntz
