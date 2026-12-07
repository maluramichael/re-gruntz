#pragma once
// Entwicklerhilfen zum schnellen Prüfen (Speed-Modus, Karte 3447): Gruntz versetzen, Werkzeug geben und ein Level im
// Zeitraffer bis zum Sieg treiben. Das ist eine Ladeprüfung mit Abkürzung, kein Lösen (der Durchlauf mit
// Spielerbefehlen steht in tests/test_playthrough.cpp, Karte 3544). Dieser Autopilot löst keine Rätsel: er gibt dem
// ersten eigenen Grunt den Warpstein und setzt ihn ans Fort. Damit prüft er in Sekunden, dass ein Level lädt, die Logik
// läuft und der Siegweg bis zum Bootybildschirm trägt. Im normalen Spiel ruft das niemand auf.
#include <string>

#include "game/game.h"

namespace gruntz {

class LevelPlay;

struct SolveResult {
    bool won = false;
    std::string detail;          // was fehlgeschlagen ist, leer bei Erfolg
    uint32_t game_ms = 0;        // verbrauchte Spielzeit
    bool has_warpstone = false;  // das Level enthält einen Warpstein (Gegenstand oder verdeckt)
};

// Erster lebender eigener Grunt, 0 wenn keiner.
int32_t first_own_grunt(const Game& game);
// Ersten eigenen Grunt auf die Kachel setzen (wie angekommen) und die Kamera dorthin; false, wenn die Kachel belegt
// ist.
bool teleport_first_grunt(LevelPlay& level, TilePos tile);
// Das Level bis zum Sieg treiben, höchstens max_ms Spielzeit.
SolveResult solve_level(LevelPlay& level, uint32_t max_ms = 60000);

}  // namespace gruntz
