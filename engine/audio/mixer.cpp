#include "audio/mixer.h"

#include <algorithm>
#include <cmath>

namespace gruntz {

Mixer::Mixer(uint32_t rate) : rate_(rate ? rate : kDefaultRate) {}

Mixer::Voice* Mixer::find(SoundHandle h) {
    for (Voice& v : voices_)
        if (v.handle == h) return &v;
    return nullptr;
}

SoundHandle Mixer::play(std::shared_ptr<const SoundClip> clip, float volume, bool loop, float pan) {
    if (!clip || clip->frames() == 0 || clip->rate == 0) return 0;
    const re::LockGuard guard(lock_);
    if (voices_.size() >= kMaxVoices) {
        // Den ältesten Ton ohne Schleife verdrängen; laufen nur Schleifen, bleibt der neue stumm.
        auto it = std::find_if(voices_.begin(), voices_.end(), [](const Voice& v) { return !v.loop; });
        if (it == voices_.end()) return 0;
        voices_.erase(it);
    }
    Voice v;
    v.handle = next_handle_++;
    if (next_handle_ == 0) next_handle_ = 1;
    v.step = (uint64_t(clip->rate) << 32) / rate_;
    v.clip = std::move(clip);
    v.volume = volume;
    v.pan = (std::max)(-1.0f, (std::min)(1.0f, pan));
    v.loop = loop;
    voices_.push_back(std::move(v));
    return voices_.back().handle;
}

void Mixer::stop(SoundHandle h) {
    const re::LockGuard guard(lock_);
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [h](const Voice& v) { return v.handle == h; }),
                  voices_.end());
}

void Mixer::stop_all() {
    const re::LockGuard guard(lock_);
    voices_.clear();
}

void Mixer::set_volume(SoundHandle h, float volume) {
    const re::LockGuard guard(lock_);
    if (Voice* v = find(h)) v->volume = volume;
}

void Mixer::set_pan(SoundHandle h, float pan) {
    const re::LockGuard guard(lock_);
    if (Voice* v = find(h)) v->pan = (std::max)(-1.0f, (std::min)(1.0f, pan));
}

bool Mixer::playing(SoundHandle h) {
    const re::LockGuard guard(lock_);
    return h != 0 && find(h) != nullptr;
}

int Mixer::position_ms(SoundHandle h) {
    const re::LockGuard guard(lock_);
    const Voice* v = h ? find(h) : nullptr;
    return v ? int((v->pos >> 32) * 1000 / v->clip->rate) : -1;
}

size_t Mixer::voice_count() {
    const re::LockGuard guard(lock_);
    return voices_.size();
}

void Mixer::set_master_volume(float v) {
    const re::LockGuard guard(lock_);
    master_ = (std::max)(0.0f, v);
}

bool Mixer::mix_voice(Voice& v, size_t frames) {
    const SoundClip& c = *v.clip;
    const size_t n = c.frames();
    const uint64_t end = uint64_t(n) << 32;
    const int ch = c.channels;
    // Lineare Balance: Mitte spielt beide Seiten voll, ganz links nur links.
    const float gl = v.volume * (std::min)(1.0f, 1.0f - v.pan);
    const float gr = v.volume * (std::min)(1.0f, 1.0f + v.pan);
    const float scale = 1.0f / 4294967296.0f;
    for (size_t i = 0; i < frames; ++i) {
        if (v.pos >= end) {
            if (!v.loop) return false;
            v.pos %= end;
        }
        const size_t a = size_t(v.pos >> 32);
        // Nachbarpunkt für die lineare Zwischenrechnung; am Ende einer Schleife der Anfang.
        const size_t b = a + 1 < n ? a + 1 : (v.loop ? 0 : a);
        const float t = float(uint32_t(v.pos)) * scale;
        const int16_t* pa = &c.samples[a * ch];
        const int16_t* pb = &c.samples[b * ch];
        const float l = pa[0] + (pb[0] - pa[0]) * t;
        const float r = ch == 2 ? pa[1] + (pb[1] - pa[1]) * t : l;
        mix_[i * 2] += l * gl;
        mix_[i * 2 + 1] += r * gr;
        v.pos += v.step;
    }
    return v.pos < end || v.loop;
}

void Mixer::render(int16_t* out, size_t frames) {
    const re::LockGuard guard(lock_);
    mix_.assign(frames * 2, 0.0f);
    for (size_t i = 0; i < voices_.size();) {
        if (mix_voice(voices_[i], frames))
            ++i;
        else
            voices_.erase(voices_.begin() + std::ptrdiff_t(i));
    }
    for (size_t i = 0; i < frames * 2; ++i) {
        const float s = std::floor(mix_[i] * master_ + 0.5f);
        if (s > 32767.0f) {
            out[i] = 32767;
            ++clipped_;
        } else if (s < -32768.0f) {
            out[i] = -32768;
            ++clipped_;
        } else {
            out[i] = int16_t(s);
        }
    }
}

}  // namespace gruntz
