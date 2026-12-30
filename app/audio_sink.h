#pragma once
// SoundSink für gruntz.exe: Töne über AudioDevice (DirectSound), Musik als XMI über MusicPlayer (midiOut) oder als
// WAV-Schleife über AudioDevice (Menü, Titel, Booty). Ohne Soundkarte oder MIDI-Gerät läuft alles still weiter.
#include <string>

#include "audio/audio_device.h"
#include "audio/music_player.h"
#include "flow/sound_sink.h"
#include "platform/win_types.h"

namespace gruntz {

class DeviceSink : public SoundSink {
public:
    DeviceSink(HWND window, const GameData& data);

    Handle play(const std::string& path, float volume, float pan, bool loop) override;
    void stop(Handle h) override { audio_.stop(h); }
    int position_ms(Handle h) override { return audio_.position_ms(h); }
    void set_volume(Handle h, float volume) override { audio_.set_volume(h, volume * sound_level_); }
    void stop_all() override;
    void music(const std::string& intro, const std::string& theme) override;
    void set_levels(float sound, float music) override;
    void set_voice_level(float voice) override { voice_level_ = voice; }
    Handle play_clip(std::shared_ptr<const SoundClip> clip, float volume) override {
        return audio_.mixer().play(clip, volume * sound_level_);
    }

    AudioDevice& audio() { return audio_; }
    MusicPlayer& player() { return player_; }

private:
    AudioDevice audio_;
    MusicPlayer player_;
    std::string intro_, theme_;
    Handle wav_music_ = 0;
    float sound_level_ = 1.0f, music_level_ = 1.0f, voice_level_ = 1.0f;
};

}  // namespace gruntz
