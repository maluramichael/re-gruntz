#pragma once
// Ton der Videoaufnahme (HANDBUCH.md Abschnitt 42, -showcase-record): ein eigener Mischer ohne Tongerät. Die Datei
// selbst schreibt re::VideoRecorder aus anvil. Die Musik der Level ist XMI: sie spielt hier über den eigenen
// Synthesizer (audio/dls.h) mit den Klängen der gm.dls.
#include <map>
#include <memory>
#include <string>

#include "audio/dls.h"
#include "audio/midi.h"
#include "audio/mixer.h"
#include "flow/sound_sink.h"

namespace gruntz {

class GameData;

constexpr int kRecordFps = 30;

class RecordSink : public SoundSink {
public:
    explicit RecordSink(const GameData& data);

    Handle play(const std::string& path, float volume, float pan, bool loop) override;
    void stop(Handle h) override { mixer_.stop(h); }
    void set_volume(Handle h, float volume) override { mixer_.set_volume(h, volume * sound_level_); }
    int position_ms(Handle h) override { return mixer_.position_ms(h); }
    void stop_all() override;
    void music(const std::string& intro, const std::string& theme) override;
    void set_levels(float sound, float music) override;
    void set_voice_level(float voice) override { voice_level_ = voice; }
    Handle play_clip(std::shared_ptr<const SoundClip> clip, float volume) override {
        return mixer_.play(std::move(clip), volume * sound_level_);
    }

    // Geräusche und Musik zusammen, 16-Bit-Stereo in der Rate des Mischers.
    void render(int16_t* out, size_t frames);

    Mixer& mixer() { return mixer_; }

private:
    std::shared_ptr<const SoundClip> clip(const std::string& path);

    const GameData& data_;
    Mixer mixer_;
    std::map<std::string, std::shared_ptr<const SoundClip>> cache_;
    std::unique_ptr<Synth> synth_;  // fehlt ohne gm.dls
    MidiSequencer sequencer_;
    MidiSequencer::Sink synth_sink_;
    std::string theme_;
    Handle wav_music_ = 0;
    float sound_level_ = 1.0f, music_level_ = 1.0f, voice_level_ = 1.0f;
};

}  // namespace gruntz
