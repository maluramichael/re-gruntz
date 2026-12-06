#pragma once
// Standard-MIDI-Dateien (SMF Format 0 und 1) lesen und als Folge von Kurznachrichten abspielen.
// Aufbau nach der öffentlichen MIDI-1.0-Spezifikation (Standard MIDI Files 1.0, MMA): Kopf "MThd",
// Spuren "MTrk", Zeitabstände als VLQ, Running Status, Meta-Ereignisse FF, SysEx F0/F7.
// Der Sequenzer kennt kein Gerät (Tests rücken ihn ohne Ausgabe vor); MusicPlayer (music_player.h)
// schickt seine Nachrichten an midiOutShortMsg.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "core/bytes.h"

namespace gruntz {

// Eine Kanalnachricht zu ihrer Zeit. SysEx und Meta-Ereignisse außer Tempo werden nicht gespielt.
struct MidiEvent {
    double time = 0;       // Sekunden ab Stückbeginn (Tempo eingerechnet)
    uint32_t tick = 0;     // Takt ab Stückbeginn
    uint32_t message = 0;  // gepackt wie midiOutShortMsg: Status | Daten1 << 8 | Daten2 << 16
};

struct MidiSong {
    uint16_t format = 0;
    uint16_t division = 0;  // Takte je Viertel (SMPTE-Zeitbasis wird in Sekunden umgerechnet)
    size_t tracks = 0;
    size_t meta_events = 0;
    size_t sysex_events = 0;
    size_t tempo_changes = 0;
    bool end_marker = false;  // jede Spur endet mit FF 2F
    uint32_t length_ticks = 0;
    double length_seconds = 0;      // bis zur spätesten Endmarke
    std::vector<MidiEvent> events;  // nach Zeit geordnet

    // Wirft std::runtime_error mit Grund bei kaputten Dateien.
    static MidiSong parse(ByteView smf);
};

// Spielt Stücke nach der Uhr ab: advance(dt) gibt alle fälligen Nachrichten aus.
// - loop = true: am Ende von vorn (Ambient-Musik). queue(): nächstes Stück nach dem Ende des laufenden
//   (Intro, dann Thema in Schleife, wie Dizgruntled SoundManager.playMusic).
// - Controller 116/117 (AIL FOR/NEXT, Bedeutung nach ScummVM midiparser_xmidi.cpp): FOR merkt die Stelle
//   und die Wiederholungszahl (0 = endlos), NEXT mit Wert >= 64 springt zurück. In Gruntz kommen sie
//   nicht vor (belegt), die Logik ist für andere XMI da.
// - Lautstärke: Controller 7 wird mit dem Musikregler skaliert, set_volume schickt ihn neu.
// - Beim Stopp, Wechsel und Schleifensprung werden hängende Noten abgeschaltet.
class MidiSequencer {
public:
    using Sink = std::function<void(uint32_t message)>;

    void start(std::shared_ptr<const MidiSong> song, bool loop, const Sink& out);
    void queue(std::shared_ptr<const MidiSong> song, bool loop);
    void stop(const Sink& out);
    void advance(double seconds, const Sink& out);
    void set_volume(float v, const Sink& out);

    bool active() const { return bool(song_); }
    double position() const { return time_; }
    const MidiSong* song() const { return song_.get(); }
    uint32_t loops_done() const { return loops_done_; }

private:
    struct LoopMark {
        size_t index;  // erstes Ereignis nach FOR
        double time;
        uint8_t remaining;
    };
    void send(uint32_t message, const Sink& out);
    void silence(const Sink& out);
    void reset_state();
    void begin(std::shared_ptr<const MidiSong> song, bool loop);

    std::shared_ptr<const MidiSong> song_;
    bool loop_ = false;
    std::shared_ptr<const MidiSong> next_;
    bool next_loop_ = false;
    size_t index_ = 0;
    double time_ = 0;
    uint32_t loops_done_ = 0;
    std::vector<LoopMark> marks_;
    float volume_ = 1.0f;
    uint8_t channel_volume_[16] = {};
    uint8_t held_[16][128] = {};
};

}  // namespace gruntz
