#pragma once
// XMI (Extended MIDI, Miles AIL) nach Standard-MIDI (SMF Format 0) wandeln.
//
// Formatwissen, nur gelesen, kein Code übernommen:
//   - ModdingWiki "XMI Format" (https://moddingwiki.shikadi.net/wiki/XMI_Format): IFF-Aufbau, Pausen als
//     Summe von 7-Bit-Werten, Note On mit Dauer statt Note Off, kein Running Status, Controller 116/117
//     (AIL FOR/NEXT-Schleife), 114 (Bank), 120 (Sequenzindex).
//   - ScummVM audio/midiparser_xmidi.cpp (GPL, nur gelesen): feste Zeitbasis 60 PPQN bei 500.000 µs je
//     Viertel, also 120 Takte je Sekunde; Tempo-Ereignisse werden auf 500.000 festgesetzt; Notendauer 0
//     wird zu 1; FOR/NEXT-Logik (Wiederholung 0 = endlos, NEXT mit Wert < 64 bricht ab).
//   - OpenClaw libwap/XmiFile.cpp (GPL-Projekt, nur gelesen): rechnet ebenfalls mit 120 Hz.
//
// Aufbau (belegt an allen 37 XMI in GRUNTZ.REZ, tests/test_audio.cpp):
//   "FORM" <u32 BE Länge> "XDIR" { "INFO" <u32 BE 2> <u16 LE Zahl der Stücke> }
//   "CAT " <u32 BE Länge> "XMID" { "FORM" <u32 BE> "XMID" { ["TIMB"] ["RBRN"] "EVNT" <Ereignisse> } ... }
//   Alle 37 Gruntz-Dateien enthalten genau ein Stück, genau ein Tempo-Ereignis am Anfang und keine
//   FOR/NEXT-Controller; die Schleife über das ganze Stück macht der Spieler (MusicPlayer).
//
// Zeitbasis: Ein XMI-Takt ist 1/120 s, unabhängig vom gespeicherten Tempo (Quellen oben, vermutet aber
// doppelt gestützt). Das Ergebnis hat deshalb 60 PPQN und Tempo 500.000 µs: ein SMF-Takt = ein XMI-Takt.
// Das gespeicherte XMI-Tempo steht in XmiStats::xmi_tempo (nur zur Auskunft).
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/bytes.h"

namespace gruntz {

struct XmiStats {
    size_t sequences = 0;       // Stücke in der Datei (INFO)
    size_t notes = 0;           // Note On mit Dauer
    size_t events = 0;          // Ereignisse im EVNT-Block (ohne Pausen)
    size_t loop_starts = 0;     // Controller 116 (FOR)
    size_t loop_ends = 0;       // Controller 117 (NEXT/BREAK)
    uint32_t ticks = 0;         // Länge in XMI-Takten (bis zur Endmarke oder letzten Note Off)
    uint32_t xmi_tempo = 0;     // erstes Tempo-Ereignis der Datei in µs je Viertel (0 = keins)
    bool has_timbres = false;   // TIMB-Block vorhanden
    bool has_branches = false;  // RBRN-Block vorhanden
};

// Zahl der Stücke in einer XMI-Datei.
size_t xmi_sequence_count(ByteView xmi);

// Wandelt Stück `sequence` in eine SMF-Datei (Format 0, eine Spur, 60 PPQN). Wirft std::runtime_error
// mit Grund bei kaputten Dateien.
std::vector<uint8_t> xmi_to_smf(ByteView xmi, size_t sequence = 0, XmiStats* stats = nullptr);

constexpr uint16_t kXmiSmfDivision = 60;   // Takte je Viertel im Ergebnis
constexpr uint32_t kXmiSmfTempo = 500000;  // µs je Viertel im Ergebnis
constexpr uint32_t kXmiTicksPerSecond = 120;

}  // namespace gruntz
