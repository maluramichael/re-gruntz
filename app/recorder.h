#pragma once
// Videoaufnahme des Autopiloten (HANDBUCH.md Abschnitt 42, -showcase-record): Bilder gehen als rohes BGR0 an ffmpeg,
// der Ton kommt aus einem eigenen Mischer ohne Tongerät, je Bild genau Rate/kRecordFps Zeitpunkte, und wird am Ende in
// einem zweiten Lauf dazugelegt. Die Musik der Level ist XMI und läuft nur über ein MIDI-Gerät: sie fehlt.
#include <windows.h>

#include <fstream>
#include <map>
#include <memory>
#include <string>

#include "audio/mixer.h"
#include "flow/sound_sink.h"
#include "gfx/surface.h"

namespace gruntz {

class GameData;

constexpr int kRecordFps = 30;

class RecordSink : public SoundSink {
public:
    explicit RecordSink(const GameData& data);

    Handle play(const std::string& path, float volume, float pan, bool loop) override;
    void stop(Handle h) override { mixer_.stop(h); }
    void set_volume(Handle h, float volume) override { mixer_.set_volume(h, volume * sound_level_); }
    int position_ms(Handle h) override { return mixer_.position_ms(h); }
    void stop_all() override;
    void music(const std::string& intro, const std::string& theme) override;
    void set_levels(float sound, float music) override;
    void set_voice_level(float voice) override { voice_level_ = voice; }
    Handle play_clip(std::shared_ptr<const SoundClip> clip, float volume) override {
        return mixer_.play(std::move(clip), volume * sound_level_);
    }

    Mixer& mixer() { return mixer_; }

private:
    std::shared_ptr<const SoundClip> clip(const std::string& path);

    const GameData& data_;
    Mixer mixer_;
    std::map<std::string, std::shared_ptr<const SoundClip>> cache_;
    std::string theme_;
    Handle wav_music_ = 0;
    float sound_level_ = 1.0f, music_level_ = 1.0f, voice_level_ = 1.0f;
};

class VideoWriter {
public:
    // path: Zieldatei .mp4; width/height: Größe der Bilder, die frame() bekommt (ffmpeg macht daraus 1920x1080).
    VideoWriter(std::string path, int width, int height);
    ~VideoWriter();
    VideoWriter(const VideoWriter&) = delete;
    VideoWriter& operator=(const VideoWriter&) = delete;
    VideoWriter(VideoWriter&&) = delete;
    VideoWriter& operator=(VideoWriter&&) = delete;

    // Ein Bild und der Ton dazu.
    void frame(const Surface& picture, Mixer& mixer);
    // ffmpeg abschließen und Ton dazulegen. false: es gibt keine fertige Datei.
    bool finish();
    int frames() const { return frames_; }

private:
    std::string path_, picture_path_, sound_path_;
    HANDLE pipe_ = nullptr, process_ = nullptr;
    std::ofstream sound_;
    int width_, height_, frames_ = 0;
};

}  // namespace gruntz
