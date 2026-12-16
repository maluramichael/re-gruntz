// Tongerät und Musikspieler (Fäden, Abschalten) auf dem Mac, im Hintergrundmodus: kein Gerät, kein Klang, die stillen
// Fäden laufen im Takt der Uhr. Unter Windows spielt der Hintergrundmodus keine Rolle für diese Klassen (die Engine
// legt sie dort nicht an), darum nur außerhalb von Windows.
#ifndef _WIN32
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

constexpr bool kLoop = true, kOnce = false;

void wait_ms(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

}  // namespace

// Setzt den Hintergrundmodus für die Lebenszeit und stellt danach den alten Stand her (andere Fälle laufen im selben
// Prozess).
class BackgroundScope {
public:
    BackgroundScope() {
        const char* old = std::getenv("GRUNTZ_BACKGROUND");
        had_ = old != nullptr;
        if (had_) saved_ = old;
        set_background_mode();
    }
    ~BackgroundScope() {
        if (had_)
            setenv("GRUNTZ_BACKGROUND", saved_.c_str(), 1);
        else
            unsetenv("GRUNTZ_BACKGROUND");
    }
    BackgroundScope(const BackgroundScope&) = delete;
    BackgroundScope& operator=(const BackgroundScope&) = delete;

private:
    bool had_ = false;
    std::string saved_;
};

GRUNTZ_TEST_DATA(device_silent_audio_and_music) {
    const BackgroundScope background;
    const GameData data(game_dir);
    {
        AudioDevice audio(nullptr, data);
        check(!audio.has_output(), "Hintergrundmodus: Tongerät ohne Ausgabe");
        const SoundHandle h = audio.play("GAME/SOUNDZ/FLAGRISE", 1.0f, kLoop);
        check(h != 0, "Ton startet");
        wait_ms(300);
        check(audio.playing(h), "Schleife läuft");
        check(audio.position_ms(h) > 0, "Position rückt im Takt der Uhr vor");
        audio.stop(h);
        check(!audio.playing(h), "Ton gestoppt");
    }
    {
        MusicPlayer music(data);
        check(!music.has_output(), "Hintergrundmodus: Musik ohne Synthesizer");
        check(music.play("AREA1/MIDIZ/AMBIENT1", kLoop), "XMI geladen");
        wait_ms(400);
        check(music.playing(), "Musik läuft still weiter");
        check(music.position() > 0.2, "Musikposition rückt vor");
        music.stop();
        check(!music.playing(), "Musik gestoppt");
        check(!music.play("AREA1/MIDIZ/GIBTES_NICHT", kOnce), "fehlende Musik meldet false");
    }
}
#endif
