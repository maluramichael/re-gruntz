#pragma once
// Punktweiser Übergang zwischen zwei Bildschirmen (Karte 3465): Das Original löst das alte Bild Pixel für Pixel in das
// neue auf (an einer Aufnahme beim Wechsel von der Hilfe ins Hauptmenü gesehen). Dauer und Pixelreihenfolge sind eigene
// Wahl. Nur Darstellung: gruntz.exe nutzt es im Fenster, Bildaufnahmen und Skripte bleiben davon unberührt.
#include <cstdint>
#include <vector>

namespace gruntz {

class Surface;

class Dissolve {
public:
    static constexpr int kMs = 300;
    // screen: fertig gezeichnetes Bild, id kennzeichnet den Bildschirm (< 0: ohne Übergang, z. B. Level und Film),
    // ms seit dem vorigen Bild. Beim Wechsel von id mischt es das zuletzt gezeigte Bild punktweise hinein.
    void apply(Surface& screen, int id, int ms);
    bool running() const { return elapsed_ < kMs; }

private:
    std::vector<uint32_t> last_, from_;
    int width_ = 0;
    int id_ = -1;
    int elapsed_ = kMs;
};

}  // namespace gruntz
