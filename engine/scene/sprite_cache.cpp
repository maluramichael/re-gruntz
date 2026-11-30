#include "scene/sprite_cache.h"

#include <cstdio>
#include <exception>

#include "assets/image.h"
#include "assets/rez_archive.h"
#include "core/log.h"

namespace gruntz {

const Sprite* SpriteCache::image(const std::string& pid_path) {
    const std::string key = normalize_rez_path(pid_path);
    auto it = sprites_.find(key);
    if (it != sprites_.end()) return it->second.get();
    std::unique_ptr<Sprite> sprite;
    if (const RezEntry* e = data_.find(key)) {
        try {
            sprite = std::make_unique<Sprite>(Sprite::from_pid(PidImage::decode(data_.data(*e)), nullptr));
        } catch (const std::exception& ex) {
            ++failures_;
            log_line("Bild nicht lesbar: %s (%s)", key.c_str(), ex.what());
        }
    }
    const Sprite* result = sprite.get();
    sprites_.emplace(key, std::move(sprite));
    return result;
}

const Sprite* SpriteCache::frame(const std::string& set_path, int index) {
    const std::string dir = normalize_rez_path(set_path);
    if (!data_.has_directory(dir)) return image(dir + ".PID");
    char name[32];
    std::snprintf(name, sizeof(name), "/FRAME%03d.PID", index < 1 ? 1 : index);
    if (data_.find(dir + name)) return image(dir + name);
    for (const RezEntry* e : data_.list(dir))
        if (e->name.size() > 4 && e->name.compare(e->name.size() - 4, 4, ".PID") == 0) return image(e->path);
    return nullptr;
}

}  // namespace gruntz
