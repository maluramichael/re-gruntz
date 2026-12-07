// Vorlauf zeitgesteuerter Objekte (Karte 3536). In Gruntz.exe läuft die Levelzeit schon, während der Ladebildschirm
// auf den Klick wartet; selbstlaufende Brücken (FUN_00512aa0) und Fallen (FUN_004fc1e0, FUN_004fc2d0) rechnen ihre
// Phase aus dieser Zeit. Die Fallen wiederholen sich nach Animation + AniPad 500 ms + damage (ohne damage: Animation
// + AniPad). Gebiet 1 hat keine Falle, dort gilt die Vorgabe 1000 ms Ausbruch.
#include <string>
#include <vector>

#include "check.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

// Zeiten, zu denen die Brücke ihre Kachel wechselt, in den ersten until ms.
std::string bridge_changes(const std::string& dir, uint32_t lead, int points, int damage, uint32_t until) {
    Mini m(dir, 12, 8);
    m.set(5, 4, "BRIDGE_HIP");
    WwdObject& t = m.trigger(5, 4, {}, points, damage);
    t.health = 0;
    m.start(lead);
    std::string last = m.type(5, 4), out = last == "BRIDGE_HIP" ? "hoch" : "unten";
    for (uint32_t ms = 10; ms <= until; ms += 10) {
        m.run(10);
        if (m.type(5, 4) != last) {
            last = m.type(5, 4);
            out += " " + num(ms);
        }
    }
    return out;
}

// Zeiten der Wechsel zwischen Ausbruch (G) und Ruhe (I) einer Falle in den ersten until ms.
std::string hazard_changes(const std::string& dir, uint32_t lead, int points, int damage, uint32_t until) {
    Mini m(dir, 12, 8);
    WwdObject& h = m.add("StaticHazard", 5, 4);
    h.points = points;
    h.damage = damage;
    m.start(lead);
    std::string out;
    char last = 0;
    for (uint32_t ms = 0; ms <= until; ms += 10) {
        if (ms) m.run(10);
        char state = last;
        for (const ObjectChange& c : m.game.take_object_changes()) {
            if (c.ani.find("STATICHAZARDGO") != std::string::npos) state = 'G';
            if (c.ani.find("STATICHAZARDIDLE") != std::string::npos) state = 'I';
        }
        if (state != last) out += std::string(out.empty() ? "" : " ") + state + num(ms);
        last = state;
    }
    return out;
}

void expect(const std::string& got, const std::string& want, const std::string& what) {
    check(got == want, what + ": " + want + " (" + got + ")");
}

}  // namespace

GRUNTZ_TEST_DATA(load_lead_bridge) {
    // points 1000, damage 4000 (zurück nach weiteren 4000): ohne Vorlauf wechselt sie bei 1000, 5000, 9000.
    expect(bridge_changes(game_dir, 0, 1000, 4000, 9000), "hoch 1000 5000 9000", "Brücke ohne Vorlauf");
    expect(bridge_changes(game_dir, 3000, 1000, 4000, 9000), "unten 2000 6000", "3000 ms Vorlauf: schon unten");
    expect(bridge_changes(game_dir, 7000, 1000, 4000, 9000), "hoch 2000 6000", "7000 ms Vorlauf: wieder oben");
    expect(bridge_changes(game_dir, 3000, 4000, 4000, 9000), "hoch 1000 5000 9000", "Verzögerung über dem Vorlauf");
}

GRUNTZ_TEST_DATA(load_lead_hazard) {
    // damage 2000: Wiederholung alle 1000 + 500 + 2000 ms.
    expect(hazard_changes(game_dir, 0, 0, 2000, 7100), "G0 I1000 G3500 I4500 G7000", "ohne Vorlauf");
    // Vorlauf 3000 liegt in der Pause: nächster Ausbruch nach 500 ms.
    expect(hazard_changes(game_dir, 3000, 0, 2000, 5100), "I0 G500 I1500 G4000 I5000", "Vorlauf in der Pause");
    // Vorlauf im Fenster (1000 von 1500 ms): bricht sofort aus, aber nur bis zum Ende des Fensters.
    expect(hazard_changes(game_dir, 3000, 2000, 2000, 6100), "G0 I500 G2500 I3500 G6000", "Vorlauf im Ausbruch");
    // damage 0: alle 1500 ms, aus der Ruhe heraus erst zum vollen Takt von 3000 ms.
    expect(hazard_changes(game_dir, 3000, 0, 0, 3100), "G0 I1000 G1500 I2500 G3000", "ohne damage, voller Takt");
    expect(hazard_changes(game_dir, 2000, 0, 0, 2600), "I0 G1000 I2000 G2500", "ohne damage, in der Pause");
    expect(hazard_changes(game_dir, 3000, 5000, 2000, 3100), "I0 G2000 I3000", "Verzögerung über dem Vorlauf");
}
