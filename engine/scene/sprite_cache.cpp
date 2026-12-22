#include "scene/sprite_cache.h"

#include <cstdio>
#include <cstdlib>
#include <exception>

#include "anim/team_color.h"
#include "assets/animation.h"
#include "assets/image.h"
#include "assets/rez_archive.h"
#include "core/log.h"

namespace gruntz {
namespace {
constexpr int kFolderFrameMs = 100;  // Bildersatz ohne ANI: je Bild 100 ms (Dizgruntled rez/getAnimationRez.ts)

bool is_pid(const std::string& name) {
    return name.size() > 4 && name.compare(name.size() - 4, 4, ".PID") == 0;
}
}  // namespace

const Sprite* SpriteClip::at(int32_t time_ms, PlayMode mode) const {
    const int i = frame_at_time(timing, time_ms, mode);
    return i < 0 ? nullptr : sprites[size_t(i)];
}

const Sprite* SpriteClip::first() const {
    for (const Sprite* s : sprites)
        if (s) return s;
    return nullptr;
}

SpriteCache::SpriteCache(const GameData& data) : data_(data) {}
SpriteCache::~SpriteCache() = default;

const TeamColorMap* SpriteCache::color_map(const std::string& color) {
    auto it = colors_.find(color);
    if (it != colors_.end()) return it->second.get();
    std::unique_ptr<TeamColorMap> map;
    try {
        map = std::make_unique<TeamColorMap>(data_, color);
    } catch (const std::exception& ex) {
        log_line("Teamfarbe %s nicht verfügbar: %s", color.c_str(), ex.what());
    }
    const TeamColorMap* result = map.get();
    colors_.emplace(color, std::move(map));
    return result;
}

const Sprite* SpriteCache::image(const std::string& pid_path, const std::string& color) {
    const std::string path = normalize_rez_path(pid_path);
    const std::string key = color.empty() ? path : path + "#" + color;
    auto it = sprites_.find(key);
    if (it != sprites_.end()) return it->second.get();
    std::unique_ptr<Sprite> sprite;
    if (const RezEntry* e = data_.find(path)) {
        try {
            PidImage img = PidImage::decode(data_.data(*e));
            // "@NN" am Ende: Deckkraft in Prozent (UFO 50, Gruntz.exe FUN_004b4a80).
            std::string tint = color;
            int opacity = 100;
            const size_t at = tint.find('@');
            if (at != std::string::npos) {
                opacity = std::atoi(tint.c_str() + at + 1);
                tint.resize(at);
            }
            if (tint == "brighten") {
                sprite = std::make_unique<Sprite>(Sprite::from_brighten(img));
            } else if (tint == "darken") {
                sprite = std::make_unique<Sprite>(Sprite::from_darken(img));
            } else if (tint.size() == 7 && tint[0] == '#') {
                const uint32_t c = uint32_t(std::strtoul(tint.c_str() + 1, nullptr, 16));
                sprite = std::make_unique<Sprite>(Sprite::from_light(img, c));
            } else if (!tint.empty() && img.has_palette)
                if (const TeamColorMap* map = color_map(tint)) map->apply(img.palette);
            if (!sprite) sprite = std::make_unique<Sprite>(Sprite::from_pid(img, nullptr));
            if (opacity < 100) {
                if (sprite->alpha.empty()) {
                    sprite->alpha.resize(sprite->opaque.size());
                    for (size_t i = 0; i < sprite->alpha.size(); ++i) sprite->alpha[i] = sprite->opaque[i] ? 255 : 0;
                }
                for (uint8_t& a : sprite->alpha) a = uint8_t(a * opacity / 100);
            }
        } catch (const std::exception& ex) {
            ++failures_;
            log_line("Bild nicht lesbar: %s (%s)", path.c_str(), ex.what());
        }
    }
    const Sprite* result = sprite.get();
    sprites_.emplace(key, std::move(sprite));
    return result;
}

const Sprite* SpriteCache::frame(const std::string& set_path, int index, const std::string& color) {
    const std::string dir = normalize_rez_path(set_path);
    if (!data_.has_directory(dir)) return image(dir + ".PID", color);
    char name[32];
    std::snprintf(name, sizeof(name), "/FRAME%03d.PID", index < 1 ? 1 : index);
    if (data_.find(dir + name)) return image(dir + name, color);
    for (const RezEntry* e : data_.list(dir))
        if (is_pid(e->name)) return image(e->path, color);
    return nullptr;
}

const SpriteClip* SpriteCache::clip(const std::string& images_dir, const std::string& ani_path,
                                    const std::string& color) {
    const std::string dir = normalize_rez_path(images_dir);
    const std::string ani = ani_path.empty() ? std::string() : normalize_rez_path(ani_path);
    const std::string key = ani + "|" + dir + "#" + color;
    auto it = clips_.find(key);
    if (it != clips_.end()) return it->second.get();

    std::unique_ptr<SpriteClip> c = std::make_unique<SpriteClip>();
    if (!ani.empty()) {
        const RezEntry* e = data_.find(ani);
        if (!e) {
            c.reset();
        } else {
            try {
                const Animation a = Animation::decode(data_.data(*e));
                c->timing = frame_timings(a);
                for (const AnimationFrame& f : a.frames) {
                    const Sprite* s = nullptr;
                    if (f.image != 0) {
                        char name[32];
                        std::snprintf(name, sizeof(name), "/FRAME%03d.PID", int(f.image));
                        s = image(dir + name, color);
                        if (!s) ++c->missing;
                    }
                    c->sprites.push_back(s);
                }
            } catch (const std::exception& ex) {
                ++failures_;
                log_line("Animation nicht lesbar: %s (%s)", ani.c_str(), ex.what());
                c.reset();
            }
        }
    } else {
        for (const RezEntry* e : data_.list(dir)) {
            if (!is_pid(e->name)) continue;
            const Sprite* s = image(e->path, color);
            if (!s) ++c->missing;
            c->sprites.push_back(s);
            c->timing.push_back({kFolderFrameMs, true});
        }
        if (c->sprites.empty()) c.reset();
    }
    const SpriteClip* result = c.get();
    clips_.emplace(key, std::move(c));
    return result;
}

}  // namespace gruntz
