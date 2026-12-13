#include "recorder.h"

#include <stdexcept>

#include "assets/rez_archive.h"
#include "audio/wave.h"
#include "core/log.h"

namespace gruntz {
namespace {

constexpr float kWavMusicVolume = 0.7f;  // wie app/audio_sink.cpp
// Pegel des Videos, anvil regelt die Lautheit nicht nach. Gemessen bei Tempo 8 (HANDBUCH.md Abschnitt 42): 0,2 ergab
// -14,1 LUFS mit Spitze -0,4 dBFS, 0,16 liegt 2 dB darunter bei rund -16 LUFS ohne abgeschnittene Werte.
constexpr float kMasterVolume = 0.16f;

}  // namespace

RecordSink::RecordSink(const GameData& data) : data_(data) {
    mixer_.set_master_volume(kMasterVolume);
}

std::shared_ptr<const SoundClip> RecordSink::clip(const std::string& path) {
    std::string name = normalize_rez_path(path);
    if (name.size() < 4 || name.compare(name.size() - 4, 4, ".WAV") != 0) name += ".WAV";
    const auto it = cache_.find(name);
    if (it != cache_.end()) return it->second;
    std::shared_ptr<const SoundClip> c;
    try {
        const RezEntry* e = data_.find(name);
        if (!e) throw std::runtime_error("nicht im Archiv");
        c = SoundClip::from_wave(WaveSound::decode(data_.data(*e)));
    } catch (const std::exception& ex) {
        log_line("Aufnahme: Ton %s: %s", name.c_str(), ex.what());
    }
    cache_[name] = c;
    return c;
}

SoundSink::Handle RecordSink::play(const std::string& path, float volume, float pan, bool loop) {
    return mixer_.play(clip(path), volume * (is_voice_path(path) ? voice_level_ : sound_level_), loop, pan);
}

void RecordSink::set_levels(float sound, float music) {
    sound_level_ = sound;
    music_level_ = music;
    if (wav_music_) mixer_.set_volume(wav_music_, kWavMusicVolume * music);
}

void RecordSink::stop_all() {
    mixer_.stop_all();
    wav_music_ = 0;
    theme_.clear();
}

void RecordSink::music(const std::string& /*intro*/, const std::string& theme) {
    if (theme == theme_) return;
    theme_ = theme;
    if (wav_music_) mixer_.stop(wav_music_);
    wav_music_ = 0;
    const bool midi = theme.size() >= 4 && normalize_rez_path(theme).compare(theme.size() - 4, 4, ".XMI") == 0;
    if (!theme.empty() && !midi) wav_music_ = mixer_.play(clip(theme), kWavMusicVolume * music_level_, true);
}

}  // namespace gruntz
