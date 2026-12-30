// Musik unter macOS: der Sequenzer (midi.h) läuft im eigenen Takt, die MIDI-Nachrichten gehen an den DLS-Synthesizer
// von Apple (AudioToolbox, Klangbank gs_instruments.dls im System) hinter den Standardausgang. Laden, Spielen und
// Zwischenspeicher: music_player.cpp, Windows: music_player_win32.cpp. Im Hintergrundmodus (GRUNTZ_BACKGROUND) bleibt
// der Synthesizer zu: der Sequenzer läuft still weiter, playing() und position() stimmen.
// Linux has no synthesizer of the system: there Sf2Synth (sf2_synth.h) plays behind its own SDL device, and the audio
// callback drives the sequencer instead of the thread.
#ifdef __APPLE__
#include <AudioToolbox/AudioToolbox.h>
#else
#include "audio/sf2_synth.h"
#include "re/sdl/audio_output.h"
#endif

#include <chrono>
#include <stdexcept>

#include "audio/music_player.h"
#include "core/background.h"
#include "core/log.h"

namespace gruntz {
namespace {

constexpr auto kTick = std::chrono::milliseconds(2);
#ifndef __APPLE__
constexpr uint32_t kRate = 44100;
#endif

}  // namespace

#ifdef __APPLE__
// AUGraph ist seit macOS 10.? als veraltet markiert, funktioniert aber überall und braucht keine Zwischenschicht.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
struct MusicPlayer::Synth {
    AUGraph graph = nullptr;
    AudioUnit unit = nullptr;

    Synth() {
        if (NewAUGraph(&graph) != noErr) throw std::runtime_error("NewAUGraph");
        AudioComponentDescription synth = {kAudioUnitType_MusicDevice, kAudioUnitSubType_DLSSynth,
                                           kAudioUnitManufacturer_Apple, 0, 0};
        AudioComponentDescription out = {kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput,
                                         kAudioUnitManufacturer_Apple, 0, 0};
        AUNode synth_node = 0, out_node = 0;
        if (AUGraphAddNode(graph, &synth, &synth_node) != noErr || AUGraphAddNode(graph, &out, &out_node) != noErr ||
            AUGraphOpen(graph) != noErr || AUGraphConnectNodeInput(graph, synth_node, 0, out_node, 0) != noErr ||
            AUGraphNodeInfo(graph, synth_node, nullptr, &unit) != noErr || AUGraphInitialize(graph) != noErr ||
            AUGraphStart(graph) != noErr) {
            DisposeAUGraph(graph);
            throw std::runtime_error("AudioToolbox-Synthesizer nicht startbar");
        }
    }
    ~Synth() {
        AUGraphStop(graph);
        DisposeAUGraph(graph);
    }
    Synth(const Synth&) = delete;
    Synth& operator=(const Synth&) = delete;

    bool has_output() const { return true; }
    void send(uint32_t message) {
        MusicDeviceMIDIEvent(unit, message & 0xFF, (message >> 8) & 0xFF, (message >> 16) & 0xFF, 0);
    }
};
#pragma clang diagnostic pop
#else
struct MusicPlayer::Synth {
    Sf2Synth sf2{Sf2Synth::default_sound_font(), kRate};
    std::unique_ptr<re::sdl::AudioOutput> out;  // last member: its callback stops before sf2 goes

    bool has_output() const { return out && out->has_output(); }
    void send(uint32_t message) { sf2.send(message); }
};
#endif

MusicPlayer::MusicPlayer(const GameData& data, UINT) : data_(data) {
    if (background_mode()) {
        log_line("Musik aus (Hintergrundmodus, läuft still weiter)");
    } else {
        try {
            synth_ = std::make_unique<Synth>();
#ifdef __APPLE__
            log_line("Musik: Apple-DLS-Synthesizer geöffnet");
#else
            Sf2Synth& sf2 = synth_->sf2;
            synth_->out = std::make_unique<re::sdl::AudioOutput>(
                kRate,
                [this, &sf2](int16_t* frames, size_t count) {
                    const re::LockGuard guard(lock_);
                    sf2.play(seq_, frames, count);
                },
                "GRUNTZ_BACKGROUND");
            log_line("Music: TinySoundFont with %s", Sf2Synth::default_sound_font().c_str());
#endif
        } catch (const std::exception& e) {
            log_line("Musik aus (läuft still weiter): %s", e.what());
        }
    }
#ifndef __APPLE__
    if (synth_) return;  // the audio callback moves the sequencer
#endif
    thread_ = std::thread([this] { run(); });
}

MusicPlayer::~MusicPlayer() {
    {
        std::lock_guard<std::mutex> guard(stop_lock_);
        stop_ = true;
    }
    stop_cv_.notify_all();
    if (thread_.joinable()) thread_.join();
    {
        re::LockGuard guard(lock_);
        seq_.stop([this](uint32_t m) { send(m); });
    }
    synth_.reset();
}

bool MusicPlayer::has_output() const {
    return synth_ && synth_->has_output();
}

void MusicPlayer::send(uint32_t message) {
    if (synth_) synth_->send(message);
}

void MusicPlayer::run() {
    using Clock = std::chrono::steady_clock;
    auto last = Clock::now();
    const MidiSequencer::Sink sink = [this](uint32_t m) { send(m); };
    std::unique_lock<std::mutex> wait(stop_lock_);
    while (!stop_cv_.wait_for(wait, kTick, [this] { return stop_; })) {
        const auto now = Clock::now();
        double dt = std::chrono::duration<double>(now - last).count();
        last = now;
        // Nach langem Stillstand (Haltepunkt, Ruhezustand) nicht alle verpassten Noten auf einmal spielen.
        if (dt > 0.25) dt = 0.25;
        wait.unlock();
        {
            re::LockGuard guard(lock_);
            seq_.advance(dt, sink);
        }
        wait.lock();
    }
}

}  // namespace gruntz
