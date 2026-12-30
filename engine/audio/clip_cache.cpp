#include "audio/clip_cache.h"

#include <stdexcept>

#include "assets/rez_archive.h"
#include "core/log.h"

namespace gruntz {

std::shared_ptr<const SoundClip> ClipCache::get(const std::string& rez_path) {
    std::string path = normalize_rez_path(rez_path);
    if (path.size() < 4 || path.compare(path.size() - 4, 4, ".WAV") != 0) path += ".WAV";
    const re::LockGuard guard(lock_);
    const auto it = clips_.find(path);
    if (it != clips_.end()) return it->second;
    std::shared_ptr<const SoundClip> clip;
    try {
        const RezEntry* e = data_.find(path);
        if (!e) throw std::runtime_error("nicht im Archiv");
        clip = SoundClip::from_wave(WaveSound::decode(data_.data(*e)));
    } catch (const std::exception& ex) {
        log_line("Ton: %s: %s", path.c_str(), ex.what());
    }
    clips_[path] = clip;
    return clip;
}

}  // namespace gruntz
