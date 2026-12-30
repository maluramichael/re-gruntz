#include "audio/audio_device.h"

namespace gruntz {

SoundHandle AudioDevice::play(const std::string& rez_path, float volume, bool loop, float pan) {
    return mixer_.play(clips_.get(rez_path), volume, loop, pan);
}

}  // namespace gruntz
