#include "audio/audio_device.h"

#include <stdexcept>

#include "assets/rez_archive.h"
#include "core/log.h"

namespace gruntz {
namespace {

std::string wav_path(const std::string& rez_path) {
    std::string p = normalize_rez_path(rez_path);
    if (p.size() < 4 || p.compare(p.size() - 4, 4, ".WAV") != 0) p += ".WAV";
    return p;
}

}  // namespace

SoundHandle AudioDevice::play(const std::string& rez_path, float volume, bool loop, float pan) {
    return mixer_.play(clip(rez_path), volume, loop, pan);
}

std::shared_ptr<const SoundClip> AudioDevice::clip(const std::string& rez_path) {
    const std::string path = wav_path(rez_path);
    const ScopedLock guard(cache_lock_);
    auto it = cache_.find(path);
    if (it != cache_.end()) return it->second;
    std::shared_ptr<const SoundClip> c;
    try {
        const RezEntry* e = data_.find(path);
        if (!e) throw std::runtime_error("nicht im Archiv");
        c = SoundClip::from_wave(WaveSound::decode(data_.data(*e)));
    } catch (const std::exception& ex) {
        log_line("Ton: %s: %s", path.c_str(), ex.what());
    }
    cache_[path] = c;
    return c;
}

}  // namespace gruntz
