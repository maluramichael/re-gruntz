#include "recorder.h"

#include <stdexcept>
#include <vector>

#include "assets/rez_archive.h"
#include "audio/wave.h"
#include "core/log.h"

namespace gruntz {
namespace {

constexpr float kWavMusicVolume = 0.7f;  // wie app/audio_sink.cpp
// Viele Geräusche zugleich übersteuern (HANDBUCH.md Abschnitt 42): leise mischen, ffmpeg hebt am Ende auf -16 LUFS.
// Bei 0,5 und Tempo 7,2 waren 1,4 % der Werte abgeschnitten.
constexpr float kMasterVolume = 0.2f;

// ffmpeg aus dem PATH ohne Konsolenfenster starten; input != nullptr wird seine Standardeingabe.
HANDLE start_ffmpeg(const std::string& arguments, HANDLE input) {
    STARTUPINFOA si = {};
    si.cb = sizeof(si);
    if (input) {
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = input;
    }
    std::string command = "ffmpeg -y -loglevel error " + arguments;
    std::vector<char> buffer(command.begin(), command.end());
    buffer.push_back(0);
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessA(nullptr, buffer.data(), nullptr, nullptr, input ? TRUE : FALSE, CREATE_NO_WINDOW, nullptr,
                        nullptr, &si, &pi))
        return nullptr;
    CloseHandle(pi.hThread);
    return pi.hProcess;
}

bool wait_success(HANDLE process) {
    if (!process) return false;
    WaitForSingleObject(process, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(process, &code);
    CloseHandle(process);
    return code == 0;
}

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

VideoWriter::VideoWriter(std::string path, int width, int height)
    : path_(std::move(path)),
      picture_path_(path_ + ".bild.mp4"),
      sound_path_(path_ + ".ton.pcm"),
      width_(width),
      height_(height) {
    SECURITY_ATTRIBUTES inherit = {sizeof(inherit), nullptr, TRUE};
    HANDLE read = nullptr;
    if (!CreatePipe(&read, &pipe_, &inherit, 1 << 22)) throw std::runtime_error("Aufnahme: keine Pipe");
    SetHandleInformation(pipe_, HANDLE_FLAG_INHERIT, 0);
    process_ = start_ffmpeg("-f rawvideo -pixel_format bgr0 -video_size " + std::to_string(width_) + "x" +
                                std::to_string(height_) + " -framerate " + std::to_string(kRecordFps) +
                                " -i - -vf scale=1920:1080:flags=neighbor:out_color_matrix=bt709"
                                " -c:v libx264 -preset veryfast -crf 18 -pix_fmt yuv420p -colorspace bt709"
                                " -color_primaries bt709 -color_trc bt709 -movflags +frag_keyframe+empty_moov \"" +
                                picture_path_ + "\"",
                            read);
    CloseHandle(read);
    if (!process_) throw std::runtime_error("Aufnahme: ffmpeg nicht gefunden (PATH)");
    sound_.open(sound_path_, std::ios::binary);
    if (!sound_) throw std::runtime_error("Aufnahme: " + sound_path_);
}

VideoWriter::~VideoWriter() {
    if (pipe_) CloseHandle(pipe_);
    if (process_) wait_success(process_);
}

void VideoWriter::frame(const Surface& picture, Mixer& mixer) {
    if (picture.width() != width_ || picture.height() != height_)
        throw std::runtime_error("Aufnahme: Bildgröße hat sich geändert");
    const char* data = reinterpret_cast<const char*>(picture.pixels());
    for (DWORD left = DWORD(width_) * height_ * 4, written = 0; left > 0; left -= written, data += written)
        if (!WriteFile(pipe_, data, left, &written, nullptr)) throw std::runtime_error("Aufnahme: ffmpeg ist weg");
    std::vector<int16_t> samples(size_t(mixer.rate() / kRecordFps) * 2);
    mixer.render(samples.data(), samples.size() / 2);
    sound_.write(reinterpret_cast<const char*>(samples.data()),
                 std::streamsize(samples.size()) * std::streamsize(sizeof(int16_t)));
    ++frames_;
}

bool VideoWriter::finish() {
    CloseHandle(pipe_);
    pipe_ = nullptr;
    sound_.close();
    const bool picture = wait_success(process_);
    process_ = nullptr;
    const bool muxed =
        picture && wait_success(start_ffmpeg(
                       "-i \"" + picture_path_ + "\" -f s16le -ar " + std::to_string(Mixer::kDefaultRate) +
                           " -ac 2 -i \"" + sound_path_ +
                           "\" -c:v copy -af loudnorm=I=-16:TP=-1.5:LRA=11 -ar 48000 -c:a aac -b:a 160k -shortest \"" +
                           path_ + "\"",
                       nullptr));
    if (muxed) {
        std::remove(picture_path_.c_str());
        std::remove(sound_path_.c_str());
    }
    return muxed;
}

}  // namespace gruntz
