#pragma once
// Ziel für Ton und Musik aus dem Spielablauf. gruntz.exe gibt es an AudioDevice und MusicPlayer weiter
// (app/audio_sink), die Tests zeichnen die Aufrufe nur auf. So bleibt der Ablauf (engine/flow) ohne Tongerät prüfbar.
#include <cstdint>
#include <memory>
#include <string>

namespace re {
struct SoundClip;
}  // namespace re

namespace gruntz {

class SoundSink {
public:
    using Handle = uint32_t;  // 0 = kein Ton (wie re::SoundHandle)

    virtual ~SoundSink() = default;
    // WAV aus den Archiven (mit oder ohne .WAV), volume 0..1, pan -1..1, loop bis stop.
    virtual Handle play(const std::string& path, float volume, float pan, bool loop) = 0;
    virtual void stop(Handle h) = 0;
    virtual void set_volume(Handle h, float volume) = 0;
    virtual void stop_all() = 0;
    // Hintergrundmusik: intro einmal, danach theme in Schleife. XMI läuft über MIDI, WAV als Tonschleife;
    // intro leer = gleich das Thema, beide leer = Stille. Gleiche Musik wie bisher läuft ungestört weiter.
    virtual void music(const std::string& intro, const std::string& theme) = 0;
    // Lautstärke der Optionen (0..1): sound für alle neuen Geräusche, music für die Musik (auch die laufende), für neue
    // Stimmen set_voice_level. Vorgabe: nichts (Testsinks).
    // Fertige Proben abspielen (Filmton, Karte 3265), einmal; 0 ohne Gerät. Vorgabe: nichts (Testsinks).
    // NOLINTNEXTLINE(performance-unnecessary-value-param): eine Umsetzung darf den Clip behalten
    virtual Handle play_clip(std::shared_ptr<const re::SoundClip> clip, float volume) {
        (void)clip;
        (void)volume;
        return 0;
    }
    // Hörbare Stelle eines laufenden Tons in ms; -1, wenn er nicht läuft oder der Ausgang sie nicht kennt. Wer Bild an
    // Ton koppelt (Filme), richtet sich danach statt nach der Uhr (HANDBUCH.md Abschnitt 28).
    virtual int position_ms(Handle h) {
        (void)h;
        return -1;
    }
    virtual void set_levels(float sound, float music) {
        (void)sound;
        (void)music;
    }
    virtual void set_voice_level(float voice) { (void)voice; }
};

// Stimmen liegen in GRUNTZ.VRZ unter VOICES/ und haben eine eigene Lautstärke.
inline bool is_voice_path(const std::string& path) {
    return path.size() > 7 && (path[0] == 'V' || path[0] == 'v') && path.compare(1, 6, "OICES/") == 0;
};

}  // namespace gruntz
