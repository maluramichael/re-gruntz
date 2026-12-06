// Levelobjekte (progress/features.txt, Bereich Objects, Karte 3260). Regeln nach den Dizgruntled-Controllern, die
// je Fall genannt sind.
#include <string>

#include "check.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

// Zählt Töne mit diesem Namensteil an Kachel p seit dem letzten Aufruf.
int sounds_at(Mini& m, const std::string& part, TilePos p) {
    int n = 0;
    for (const GameEvent& e : m.game.take_events())
        if (e.kind == GameEventKind::Sound && e.sound.find(part) != std::string::npos && e.x == tile_center(p.x) &&
            e.y == tile_center(p.y))
            ++n;
    return n;
}

}  // namespace

// Objects | Teleporters (WormholeController, GruntController.teleport): Betreten bringt den Grunt ans Ziel, er
// landet nach 4600 ms und ist nach 6370 ms bereit; ein grünes Wurmloch öffnet sich 5370 ms nach der Benutzung neu.
GRUNTZ_TEST_DATA(feature_teleporter) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    WwdObject& t = m.add("Teleporter", 5, 4);
    t.speed_x = 11;
    t.speed_y = 6;
    m.start();
    const int32_t g = m.ready(2, 4);
    m.order(g, 5, 4);
    const long long gone = m.run_until(10000, [&] { return m.info(g).tile == (TilePos{11, 6}); });
    check(gone >= 0 && m.info(g).action == GruntAction::Entrance, "auf das Wurmloch: Grunt erscheint bei (11,6)");
    m.game.take_events();
    const long long ready = m.run_until(10000, [&] { return !m.info(g).busy; });
    check(ready >= 6360 && ready <= 6380, "nach 6370 ms bereit (" + num(ready) + ")");
    check(m.game.grunt_at(TilePos{11, 6}) == g, "belegt die Zielkachel");
    // Benutzt bei gone, neu offen bei gone + 5370: in den nächsten Millisekunden der Ton am Start.
    const long long reopen = m.run_until(2000, [&] { return sounds_at(m, "TELEPORTEROPEN", TilePos{5, 4}) > 0; });
    check(reopen >= 0, "grünes Wurmloch öffnet sich neu (" + num(reopen) + " ms nach der Bereitschaft)");
}

// Objects | Secret teleporters and secret levels (WormholeTriggerController): der geheime Auslöser öffnet ein rotes
// Wurmloch am Eingang, das zum Ziel führt. Geheimlevel-Dateien gibt es in den Daten nicht (docs/module-game.md).
GRUNTZ_TEST_DATA(feature_secret_teleporter) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 6);
    WwdObject& t = m.add("SecretTeleporterTrigger", 3, 6);
    t.score = 6;
    t.points = 6;
    t.speed_x = 12;
    t.speed_y = 3;
    m.start();
    const int32_t g = m.ready(2, 6);
    m.game.take_events();
    m.walk(g, 3, 6);
    bool voice = false;
    for (const GameEvent& e : m.game.take_events()) voice |= e.sound.find("SECRETSPOT") != std::string::npos;
    m.run(1000);
    m.walk(g, 6, 6, 20000);
    check(voice, "Auslöser: Stimme SECRETSPOT");
    const long long t2 = m.run_until(8000, [&] { return m.info(g).tile == (TilePos{12, 3}) && !m.info(g).busy; });
    check(t2 >= 0, "rotes Wurmloch bei (6,6) führt nach (12,3)");
}
