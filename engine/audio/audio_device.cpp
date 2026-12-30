#include "audio/audio_device.h"

#include <algorithm>

#include "audio/mixer_config.h"

namespace gruntz {

AudioDevice::AudioDevice(const GameData& data)
    : clips_(data),
      mixer_(mixer_config()),
      output_(
          kMixerRate, [this](int16_t* frames, size_t count) { mixer_.render(frames, count); },
          re::AudioOutputOptions{"GRUNTZ_BACKGROUND", re::Silence::InBackground, 100}) {}

re::SoundHandle AudioDevice::play(const std::string& rez_path, float volume, bool loop, float pan) {
    return mixer_.play(clips_.get(rez_path), {0, volume, pan, loop});
}

int AudioDevice::position_ms(re::SoundHandle h) const {
    const int mixed = mixer_.position_ms(h);
    return mixed < 0 ? mixed : (std::max)(0, mixed - int(output_.latency_seconds() * 1000.0));
}

}  // namespace gruntz
