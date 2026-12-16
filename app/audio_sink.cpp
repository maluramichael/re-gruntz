#include "audio_sink.h"

#include "core/log.h"

#ifdef _WIN32
constexpr const char* kAudioApi = "DirectSound";
#else
constexpr const char* kAudioApi = "SDL";
#endif

namespace gruntz {

namespace {
// Musik als WAV (Menü 1,4 MB, Titel, Booty) etwas leiser als die Geräusche (eigene Festlegung).
constexpr float kWavMusicVolume = 0.7f;

bool is_xmi(const std::string& path) {
    if (path.size() < 4) return false;
    std::string ext = path.substr(path.size() - 4);
    for (char& c : ext) c = char(c >= 'a' && c <= 'z' ? c - 32 : c);
    return ext == ".XMI";
}
}  // namespace

DeviceSink::DeviceSink(HWND window, const GameData& data) : audio_(window, data), player_(data) {
    log_line("Ton: %s, Musik: %s", audio_.has_output() ? kAudioApi : "ohne Ausgabe (still)",
             player_.has_output() ? "MIDI" : "ohne MIDI-Gerät (still)");
}

SoundSink::Handle DeviceSink::play(const std::string& path, float volume, float pan, bool loop) {
    return audio_.play(path, volume * (is_voice_path(path) ? voice_level_ : sound_level_), loop, pan);
}

void DeviceSink::set_levels(float sound, float music) {
    sound_level_ = sound;
    music_level_ = music;
    player_.set_volume(music);  // XMI: Controller 7 je Kanal mal diesem Wert (audio/midi.cpp)
    if (wav_music_) audio_.set_volume(wav_music_, kWavMusicVolume * music);
}

void DeviceSink::stop_all() {
    audio_.stop_all();
    // Eine WAV-Schleife als Musik ist damit auch aus; beim nächsten music() neu starten.
    if (wav_music_) {
        wav_music_ = 0;
        intro_.clear();
        theme_.clear();
    }
}

void DeviceSink::music(const std::string& intro, const std::string& theme) {
    if (intro == intro_ && theme == theme_) return;
    intro_ = intro;
    theme_ = theme;
    player_.stop();
    if (wav_music_) audio_.stop(wav_music_);
    wav_music_ = 0;
    if (theme.empty()) return;
    if (is_xmi(theme)) {
        const bool ok = intro.empty() ? player_.play(theme, true) : player_.play_intro_then(intro, theme);
        if (!ok) log_line("Musik %s nicht spielbar", theme.c_str());
    } else {
        wav_music_ = audio_.play(theme, kWavMusicVolume * music_level_, true, 0.0f);
    }
}

}  // namespace gruntz
