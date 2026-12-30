// Musik unter Windows: MIDI über winmm (Teil von audio/music_player.h; Laden, Spielen und Zwischenspeicher stehen in
// music_player.cpp). Unter macOS: music_player_mac.cpp.
#include <process.h>

#include <stdexcept>

#include "audio/music_player.h"
#include "core/log.h"

namespace gruntz {
namespace {

constexpr DWORD kTickMs = 2;

}  // namespace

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
        const re::LockGuard guard(lock_);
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
        const re::LockGuard guard(lock_);
        seq_.advance(dt, sink);
    }
}

}  // namespace gruntz
