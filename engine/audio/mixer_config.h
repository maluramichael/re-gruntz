#pragma once
// The settings of the mixer (re/mixer.h) that the sound device, the video recorder and the tests share.
// How the original mixes (Miles, MSS32.DLL) is not examined and not rebuilt.
#include <cstddef>
#include <cstdint>

#include "re/mixer.h"

namespace gruntz {

// The rate of nearly all WAV files in the archives (2038 of 2040), so hardly anything is converted.
constexpr uint32_t kMixerRate = 22050;
// With all of them in use the oldest sound without loop gives way to a new one.
constexpr size_t kMixerVoices = 32;

inline re::MixerConfig mixer_config() {
    re::MixerConfig config;
    config.rate = kMixerRate;
    config.max_voices = kMixerVoices;
    return config;
}

}  // namespace gruntz
