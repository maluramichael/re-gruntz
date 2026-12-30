// The sound device and the music player (threads, shutdown) in background mode: no device, no sound, the silent threads
// run at the pace of the clock. The music player of Windows does not know the background mode (the engine does not
// create it there), so its case is for the other systems.
#include <chrono>
#include <cstdlib>
#include <string>
#include <thread>

#include "assets/rez_archive.h"
#include "audio/audio_device.h"
#include "audio/music_player.h"
#include "check.h"
#include "core/background.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

constexpr bool kLoop = true;

void wait_ms(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

// Sets the background mode for its lifetime and restores the old state (other cases run in the same process).
class BackgroundScope {
public:
    BackgroundScope() {
        if (const char* old = std::getenv("GRUNTZ_BACKGROUND")) saved_ = old;
        set_background_mode();
    }
    ~BackgroundScope() {
#ifdef _WIN32
        _putenv_s("GRUNTZ_BACKGROUND", saved_.c_str());  // empty: removes it
#else
        if (saved_.empty())
            unsetenv("GRUNTZ_BACKGROUND");
        else
            setenv("GRUNTZ_BACKGROUND", saved_.c_str(), 1);
#endif
    }
    BackgroundScope(const BackgroundScope&) = delete;
    BackgroundScope& operator=(const BackgroundScope&) = delete;
    BackgroundScope(BackgroundScope&&) = delete;
    BackgroundScope& operator=(BackgroundScope&&) = delete;

private:
    std::string saved_;
};

}  // namespace

GRUNTZ_TEST_DATA(device_silent_audio) {
    const BackgroundScope background;
    const GameData data(game_dir);
    AudioDevice audio(data);
    check(!audio.has_output(), "background mode: no output");
    const re::SoundHandle h = audio.play("GAME/SOUNDZ/FLAGRISE", 1.0f, kLoop);
    check(h != 0, "a sound starts");
    wait_ms(300);
    check(audio.playing(h), "the loop runs");
    check(audio.position_ms(h) > 0, "the position moves with the clock");
    audio.stop(h);
    check(!audio.playing(h), "the sound is stopped");
}

#ifndef _WIN32
GRUNTZ_TEST_DATA(device_silent_music) {
    constexpr bool kOnce = false;
    const BackgroundScope background;
    const GameData data(game_dir);
    MusicPlayer music(data);
    check(!music.has_output(), "background mode: music without a synthesizer");
    check(music.play("AREA1/MIDIZ/AMBIENT1", kLoop), "XMI loaded");
    wait_ms(400);
    check(music.playing(), "the music runs on silently");
    check(music.position() > 0.2, "the position of the music moves");
    music.stop();
    check(!music.playing(), "the music is stopped");
    check(!music.play("AREA1/MIDIZ/GIBTES_NICHT", kOnce), "missing music returns false");
}
#endif
