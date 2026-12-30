#include "audio/music_player.h"

#include <stdexcept>

#include "assets/rez_archive.h"
#include "audio/xmi.h"
#include "core/log.h"

namespace gruntz {
namespace {

bool ends_with(const std::string& s, const char* suffix) {
    const std::string x(suffix);
    return s.size() >= x.size() && s.compare(s.size() - x.size(), x.size(), x) == 0;
}

}  // namespace

std::shared_ptr<const MidiSong> load_song(const GameData& data, const std::string& path) {
    std::string p = normalize_rez_path(path);
    if (!ends_with(p, ".XMI") && !ends_with(p, ".MID")) p += ".XMI";
    try {
        const ByteView bytes = data.load(p);
        if (ends_with(p, ".MID")) return std::make_shared<MidiSong>(MidiSong::parse(bytes));
        XmiStats st;
        const std::vector<uint8_t> smf = xmi_to_smf(bytes, 0, &st);
        auto song = std::make_shared<MidiSong>(MidiSong::parse(ByteView(smf.data(), smf.size())));
        log_line("Musik: %s gewandelt, %zu Noten, %.1f s", p.c_str(), st.notes, song->length_seconds);
        return song;
    } catch (const std::exception& e) {
        log_line("Musik: %s: %s", p.c_str(), e.what());
        return nullptr;
    }
}

std::shared_ptr<const MidiSong> MusicPlayer::song(const std::string& path) {
    const std::string p = normalize_rez_path(path);
    {
        const re::LockGuard guard(lock_);
        auto it = cache_.find(p);
        if (it != cache_.end()) return it->second;
    }
    std::shared_ptr<const MidiSong> s = load_song(data_, p);
    const re::LockGuard guard(lock_);
    cache_[p] = s;
    return s;
}

bool MusicPlayer::play(const std::string& path, bool loop) {
    std::shared_ptr<const MidiSong> s = song(path);
    if (!s) return false;
    const re::LockGuard guard(lock_);
    seq_.start(std::move(s), loop, [this](uint32_t m) { send(m); });
    return true;
}

bool MusicPlayer::play_intro_then(const std::string& intro, const std::string& theme) {
    std::shared_ptr<const MidiSong> a = song(intro), b = song(theme);
    if (!a && !b) return false;
    const re::LockGuard guard(lock_);
    const MidiSequencer::Sink sink = [this](uint32_t m) { send(m); };
    if (!a) {
        seq_.start(std::move(b), true, sink);
        return true;
    }
    seq_.start(std::move(a), false, sink);
    if (b) seq_.queue(std::move(b), true);
    return true;
}

void MusicPlayer::stop() {
    const re::LockGuard guard(lock_);
    seq_.stop([this](uint32_t m) { send(m); });
}

bool MusicPlayer::playing() {
    const re::LockGuard guard(lock_);
    return seq_.active();
}

double MusicPlayer::position() {
    const re::LockGuard guard(lock_);
    return seq_.position();
}

void MusicPlayer::set_volume(float v) {
    const re::LockGuard guard(lock_);
    seq_.set_volume(v, [this](uint32_t m) { send(m); });
}

}  // namespace gruntz
