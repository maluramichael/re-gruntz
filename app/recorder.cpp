#include "recorder.h"

#include <algorithm>
#include <stdexcept>

#include "assets/rez_archive.h"
#include "audio/music_player.h"
#include "audio/wave.h"
#include "core/log.h"

namespace gruntz {
namespace {

constexpr float kWavMusicVolume = 0.7f;  // wie app/audio_sink.cpp
// Pegel des Videos, anvil regelt die Lautheit nicht nach. Gemessen bei Tempo 8 (HANDBUCH.md Abschnitt 42): 0,2 ergab
// -14,1 LUFS mit Spitze -0,4 dBFS, 0,16 liegt 2 dB darunter bei rund -16 LUFS ohne abgeschnittene Werte.
// Mit Musik darüber auf 0,14 und 0,7 gesenkt: 0,16 und 0,8 ergaben -14,3 LUFS mit Spitze +0,6 dBFS.
constexpr float kMasterVolume = 0.14f;
// Pegel der XMI-Musik aus dem Synthesizer, unabhängig von kMasterVolume. AMBIENT0 kommt mit -25 dBFS RMS und Spitze
// -1 dBFS heraus (Test audio_synth_level_music), mit 0,8 liegt sie unter den Geräuschen und bleibt hörbar.
constexpr float kSynthVolume = 0.7f;

}  // namespace

RecordSink::RecordSink(const GameData& data) : data_(data) {
    mixer_.set_master_volume(kMasterVolume);
    if (auto bank = DlsBank::system_gm()) synth_ = std::make_unique<Synth>(std::move(bank), mixer_.rate());
    synth_sink_ = [this](uint32_t message) {
        if (synth_) synth_->send(message);
    };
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
    sequencer_.stop(synth_sink_);
    theme_.clear();
}

void RecordSink::music(const std::string& intro, const std::string& theme) {
    if (theme == theme_) return;
    theme_ = theme;
    if (wav_music_) mixer_.stop(wav_music_);
    wav_music_ = 0;
    const bool midi = theme.size() >= 4 && normalize_rez_path(theme).compare(theme.size() - 4, 4, ".XMI") == 0;
    sequencer_.stop(synth_sink_);
    if (theme.empty()) return;
    if (!midi) {
        wav_music_ = mixer_.play(clip(theme), kWavMusicVolume * music_level_, true);
        return;
    }
    const auto song = load_song(data_, theme);
    const bool once = false, loop = true;
    const auto first = intro.empty() ? nullptr : load_song(data_, intro);
    if (first) {
        sequencer_.start(first, once, synth_sink_);
        if (song) sequencer_.queue(song, loop);
    } else if (song) {
        sequencer_.start(song, loop, synth_sink_);
    }
}

void RecordSink::render(int16_t* out, size_t frames) {
    mixer_.render(out, frames);
    if (!synth_) return;
    const size_t slice = mixer_.rate() / 500;  // 2 ms, wie der Faden in MusicPlayer
    std::vector<float> music(frames * 2, 0.0f);
    for (size_t done = 0; done < frames; done += slice) {
        const size_t n = (std::min)(slice, frames - done);
        sequencer_.advance(double(n) / double(mixer_.rate()), synth_sink_);
        synth_->render(music.data() + 2 * done, n);
    }
    const float gain = kSynthVolume * music_level_;
    for (size_t i = 0; i < music.size(); ++i)
        out[i] = int16_t((std::max)(-32768.0f, (std::min)(32767.0f, float(out[i]) + music[i] * gain)));
}

}  // namespace gruntz
