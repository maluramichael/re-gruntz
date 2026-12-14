#include "audio/music_player.h"

#include <process.h>

#include <stdexcept>

#include "assets/rez_archive.h"
#include "audio/xmi.h"
#include "core/log.h"

namespace gruntz {
namespace {

constexpr DWORD kTickMs = 2;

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

MusicPlayer::MusicPlayer(const GameData& data, UINT device) : data_(data) {
    const MMRESULT r = midiOutOpen(&out_, device, 0, 0, CALLBACK_NULL);
    if (r != MMSYSERR_NOERROR) {
        out_ = nullptr;
        log_line("Musik aus (läuft still weiter): midiOutOpen fehlgeschlagen (Fehler %u, %u Geräte)", unsigned(r),
                 unsigned(midiOutGetNumDevs()));
    } else {
        if (device == MIDI_MAPPER)
            log_line("Musik: MIDI-Mapper geöffnet");
        else
            log_line("Musik: MIDI-Ausgabe %u geöffnet", unsigned(device));
    }
    period_set_ = timeBeginPeriod(1) == TIMERR_NOERROR;
    stop_event_ = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    if (stop_event_)
        thread_ = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, &MusicPlayer::thread_main, this, 0, nullptr));
    if (!thread_) {
        if (stop_event_) CloseHandle(stop_event_);
        if (out_) midiOutClose(out_);
        if (period_set_) timeEndPeriod(1);
        throw std::runtime_error("Musik: Faden nicht startbar");
    }
    SetThreadPriority(thread_, THREAD_PRIORITY_ABOVE_NORMAL);
}

MusicPlayer::~MusicPlayer() {
    SetEvent(stop_event_);
    WaitForSingleObject(thread_, INFINITE);
    CloseHandle(thread_);
    CloseHandle(stop_event_);
    {
        ScopedLock guard(lock_);
        seq_.stop([this](uint32_t m) { send(m); });
    }
    if (out_) {
        midiOutReset(out_);
        midiOutClose(out_);
    }
    if (period_set_) timeEndPeriod(1);
}

void MusicPlayer::send(uint32_t message) {
    if (out_) midiOutShortMsg(out_, message);
}

std::shared_ptr<const MidiSong> MusicPlayer::song(const std::string& path) {
    const std::string p = normalize_rez_path(path);
    {
        ScopedLock guard(lock_);
        auto it = cache_.find(p);
        if (it != cache_.end()) return it->second;
    }
    std::shared_ptr<const MidiSong> s = load_song(data_, p);
    ScopedLock guard(lock_);
    cache_[p] = s;
    return s;
}

bool MusicPlayer::play(const std::string& path, bool loop) {
    std::shared_ptr<const MidiSong> s = song(path);
    if (!s) return false;
    ScopedLock guard(lock_);
    seq_.start(std::move(s), loop, [this](uint32_t m) { send(m); });
    return true;
}

bool MusicPlayer::play_intro_then(const std::string& intro, const std::string& theme) {
    std::shared_ptr<const MidiSong> a = song(intro), b = song(theme);
    if (!a && !b) return false;
    ScopedLock guard(lock_);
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
    ScopedLock guard(lock_);
    seq_.stop([this](uint32_t m) { send(m); });
}

bool MusicPlayer::playing() {
    ScopedLock guard(lock_);
    return seq_.active();
}

double MusicPlayer::position() {
    ScopedLock guard(lock_);
    return seq_.position();
}

void MusicPlayer::set_volume(float v) {
    ScopedLock guard(lock_);
    seq_.set_volume(v, [this](uint32_t m) { send(m); });
}

unsigned __stdcall MusicPlayer::thread_main(void* self) {
    static_cast<MusicPlayer*>(self)->run();
    return 0;
}

void MusicPlayer::run() {
    LARGE_INTEGER freq, last, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);
    const MidiSequencer::Sink sink = [this](uint32_t m) { send(m); };
    while (WaitForSingleObject(stop_event_, kTickMs) == WAIT_TIMEOUT) {
        QueryPerformanceCounter(&now);
        double dt = double(now.QuadPart - last.QuadPart) / double(freq.QuadPart);
        last = now;
        // Nach langem Stillstand (Haltepunkt, Ruhezustand) nicht alle verpassten Noten auf einmal spielen.
        if (dt > 0.25) dt = 0.25;
        ScopedLock guard(lock_);
        seq_.advance(dt, sink);
    }
}

}  // namespace gruntz
