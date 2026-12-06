#pragma once
// Bildwahl nach Zeit für ANI-Animationen und Bildersätze ohne ANI.
#include <cstdint>
#include <vector>

namespace gruntz {

struct Animation;

// Schleife (Wasser, Leerlauf, Laufen) oder einmalig (Tod, Eintritt): einmalig hält nach dem Ende das letzte Bild.
enum class PlayMode : uint8_t { Loop, Once };

// Ein Bild einer Abfolge: Dauer und ob es etwas zeigt. ANI-Bildnummer 0 zeigt nichts: es gibt kein FRAME000.PID im
// Archiv (belegt); ENTRANCEZ/ONE.ANI beginnt mit 3000 ms Bild 0 (Grunt noch nicht da), EXITZ/DRAIN.ANI endet mit 1000
// ms Bild 0 (Grunt verschwunden), 8 ANIs enden mit einer Endmarke Bild 0 und Dauer 0 (z. B. SHOVELGRUNT/ITEM.ANI,
// <GEBIET>/ANIZ/STATICHAZARDIDLE.ANI, die nur aus dieser Marke besteht).
struct FrameTiming {
    int duration_ms = 0;
    bool visible = true;
};

// Dauer und Sichtbarkeit je Bild aus einer ANI (visible = Bildnummer != 0).
std::vector<FrameTiming> frame_timings(const Animation& a);

// Index des Bilds zur Zeit time_ms (ab Beginn der Animation), -1 bei leerer Abfolge.
// Regel wie Dizgruntled client/src/draw/SpriteDrawer.ts: Bild i gilt von der Summe der Dauern davor bis vor die Summe
// einschließlich i; Schleife rechnet modulo Gesamtdauer. Bilder mit Dauer 0 werden übersprungen. Einmalig nach dem
// Ende: das letzte Bild mit Dauer > 0 (eine Endmarke mit Dauer 0 zählt nicht; Dizgruntled zeigt dort das letzte Bild,
// auch die Endmarke, also nichts). Negative Zeit zählt als 0.
int frame_at_time(const std::vector<FrameTiming>& frames, int32_t time_ms, PlayMode mode);

int total_duration_ms(const std::vector<FrameTiming>& frames);

}  // namespace gruntz
