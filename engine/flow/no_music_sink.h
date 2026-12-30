#pragma once
// SoundSink without background music (-showcase-nomusic): effects and voices go through to the sink behind it.
#include <memory>
#include <string>
#include <utility>

#include "flow/sound_sink.h"

namespace gruntz {

class NoMusicSink : public SoundSink {
public:
    explicit NoMusicSink(SoundSink& out) : out_(out) {}

    Handle play(const std::string& path, float volume, float pan, bool loop) override {
        return out_.play(path, volume, pan, loop);
    }
    void stop(Handle h) override { out_.stop(h); }
    void set_volume(Handle h, float volume) override { out_.set_volume(h, volume); }
    void stop_all() override { out_.stop_all(); }
    void music(const std::string& /*intro*/, const std::string& /*theme*/) override {}
    // A film has music, voices and effects in one track. It plays at volume 0 instead of not at all, because the
    // picture follows the position of the sound (MoviePlay::update).
    Handle play_clip(std::shared_ptr<const re::SoundClip> clip, float /*volume*/) override {
        return out_.play_clip(std::move(clip), 0.0f);
    }
    int position_ms(Handle h) override { return out_.position_ms(h); }
    void set_levels(float sound, float music) override { out_.set_levels(sound, music); }
    void set_voice_level(float voice) override { out_.set_voice_level(voice); }

private:
    SoundSink& out_;
};

}  // namespace gruntz
