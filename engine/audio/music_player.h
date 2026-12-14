#pragma once
// Musik: XMI aus GRUNTZ.REZ nach Standard-MIDI wandeln (xmi.h) und über midiOutOpen/midiOutShortMsg
// (winmm, auf jedem XP) mit eigenem Taktgeber abspielen. Ein Faden rückt den MidiSequencer alle 2 ms nach
// der Leistungsuhr vor (timeBeginPeriod(1) für feine Sleep-Schritte; XMI hat 120 Takte je Sekunde, also
// 8,3 ms Auflösung). Kein Miles (MSS32.DLL), keine DLS-Klänge: es klingt der Standard-Synthesizer des
// Systems (auf XP "Microsoft GS Wavetable SW Synth").
//
// Ohne MIDI-Gerät bricht nichts ab: der Spieler läuft still weiter (playing() und position() stimmen).
#include <windows.h>
#include <mmsystem.h>

#include <map>
#include <memory>
#include <string>

#include "audio/lock.h"
#include "audio/midi.h"

namespace gruntz {

class GameData;

// Liest eine XMI oder MID aus dem Archiv (Pfad mit oder ohne ".XMI"); nullptr, wenn sie fehlt oder kaputt ist (Log).
std::shared_ptr<const MidiSong> load_song(const GameData& data, const std::string& path);

class MusicPlayer {
public:
    // device: Nummer für midiOutOpen, Grundwert MIDI_MAPPER (das in der Systemsteuerung gewählte Gerät).
    explicit MusicPlayer(const GameData& data, UINT device = MIDI_MAPPER);
    ~MusicPlayer();
    MusicPlayer(const MusicPlayer&) = delete;
    MusicPlayer& operator=(const MusicPlayer&) = delete;

    bool has_output() const { return out_ != nullptr; }

    // Spielt eine XMI (Archivpfad, mit oder ohne ".XMI", z. B. "AREA1/MIDIZ/AMBIENT1") oder eine MID-Datei
    // aus dem Archiv. loop = true: am Ende von vorn. false, wenn die Datei fehlt oder kaputt ist (Log).
    bool play(const std::string& path, bool loop = true);
    // Intro einmal, danach das Thema in Schleife (Levelmusik, siehe level_music in sound_table.h).
    bool play_intro_then(const std::string& intro, const std::string& theme);
    void stop();
    bool playing();
    double position();         // Sekunden im laufenden Stück
    void set_volume(float v);  // 0..1, wirkt über Controller 7

    // Gewandeltes Stück aus dem Zwischenspeicher, nullptr wenn es fehlt.
    std::shared_ptr<const MidiSong> song(const std::string& path);

private:
    static unsigned __stdcall thread_main(void* self);
    void run();
    void send(uint32_t message);

    const GameData& data_;
    HMIDIOUT out_ = nullptr;
    CriticalSection lock_;
    MidiSequencer seq_;
    std::map<std::string, std::shared_ptr<const MidiSong>> cache_;
    HANDLE stop_event_ = nullptr;
    HANDLE thread_ = nullptr;
    bool period_set_ = false;
};

}  // namespace gruntz
