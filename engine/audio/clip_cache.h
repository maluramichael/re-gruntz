#pragma once
// The sounds of the archives, decoded once per path. It needs no sound device, so the audio device and the video
// recorder share it, and a test can ask what a game without GRUNTZ.VRZ would play.
#include <map>
#include <memory>
#include <string>

#include "re/lock.h"
#include "re/wave.h"

namespace gruntz {

class GameData;

class ClipCache {
public:
    explicit ClipCache(const GameData& data) : data_(data) {}

    // Path as in the archive, with or without ".WAV", any case and either slash. nullptr when the file is missing or
    // broken, which is logged once per path.
    std::shared_ptr<const re::SoundClip> get(const std::string& rez_path);

private:
    const GameData& data_;
    re::Lock lock_;
    std::map<std::string, std::shared_ptr<const re::SoundClip>> clips_;  // nullptr: missing, already logged
};

}  // namespace gruntz
