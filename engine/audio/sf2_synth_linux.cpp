#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "audio/sf2_synth.h"
#include "core/file.h"

#define TSF_IMPLEMENTATION
#include <tsf.h>

namespace gruntz {
namespace {

constexpr int kChannels = 16;
constexpr int kDrumChannel = 9;
constexpr int kMaxVoices = 128;
// Level pieces come out near -24 dBFS RMS with this, about 3 dB below the DLS synthesizer with the gm.dls of Windows.
constexpr float kGainDb = -3.0f;
constexpr size_t kBlock = 256;
constexpr float kKnee = 0.7f;  // of full scale: above it the output is bent

// The short pieces (MONOLITH, CURSE, CHORD, the intros) go over full scale: bend the top instead of cutting it off.
int16_t to_sample(float x) {
    const float level = std::fabs(x);
    if (level > kKnee) x = std::copysign(kKnee + (1.0f - kKnee) * std::tanh((level - kKnee) / (1.0f - kKnee)), x);
    return int16_t(x * 32767.0f);
}

}  // namespace

std::string Sf2Synth::default_sound_font() {
    return path_join(exe_directory(), "TimGM6mb.sf2");
}

Sf2Synth::Sf2Synth(const std::string& sound_font, uint32_t rate) : rate_(rate) {
    tsf_ = tsf_load_filename(sound_font.c_str());
    if (!tsf_) throw std::runtime_error("no SoundFont at " + sound_font);
    tsf_set_output(tsf_, TSF_STEREO_INTERLEAVED, int(rate), kGainDb);
    // Voices and channels up front: nothing is allocated later on the audio thread.
    bool ready = tsf_set_max_voices(tsf_, kMaxVoices) != 0;
    for (int c = 0; c < kChannels; ++c) ready = tsf_channel_set_presetnumber(tsf_, c, 0, c == kDrumChannel) && ready;
    if (!ready) {
        tsf_close(tsf_);
        throw std::runtime_error("SoundFont without General MIDI presets: " + sound_font);
    }
}

Sf2Synth::~Sf2Synth() {
    tsf_close(tsf_);
}

void Sf2Synth::send(uint32_t message) {
    const int status = message & 0xF0, channel = message & 0x0F;
    const int a = (message >> 8) & 127, b = (message >> 16) & 127;
    switch (status) {
        case 0x90:
            tsf_channel_note_on(tsf_, channel, a, float(b) / 127.0f);  // velocity 0 is note off
            break;
        case 0x80:
            tsf_channel_note_off(tsf_, channel, a);
            break;
        case 0xB0:
            tsf_channel_midi_control(tsf_, channel, a, b);
            break;
        case 0xC0:
            tsf_channel_set_presetnumber(tsf_, channel, a, channel == kDrumChannel);
            break;
        case 0xE0:
            tsf_channel_set_pitchwheel(tsf_, channel, a | b << 7);
            break;
        default:
            break;
    }
}

void Sf2Synth::render(int16_t* out, size_t frames) {
    float block[2 * kBlock];
    for (size_t done = 0; done < frames; done += kBlock) {
        const size_t n = (std::min)(kBlock, frames - done);
        tsf_render_float(tsf_, block, int(n), 0);
        std::transform(block, block + 2 * n, out + 2 * done, to_sample);
    }
}

void Sf2Synth::play(MidiSequencer& sequencer, int16_t* out, size_t frames) {
    const size_t step = rate_ / 500;
    const MidiSequencer::Sink sink = [this](uint32_t m) { send(m); };
    for (size_t done = 0; done < frames; done += step) {
        const size_t n = (std::min)(step, frames - done);
        sequencer.advance(double(n) / double(rate_), sink);
        render(out + 2 * done, n);
    }
}

}  // namespace gruntz
