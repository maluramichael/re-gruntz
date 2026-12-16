#pragma once
// Kampagnenfahrer (Karte 3544, docs/durchspielen.md): spielt das Spiel vom Hauptmenü über Training 1 bis 4 und Level 1
// bis 32 mit den Mitteln eines Spielers: Mausklicks in den Menüs, die Befehle aus flow/route.h im Level, Save Game und
// Load Game. Je Level eine Routendatei NN_name.route, zur Laufzeit gelesen. Benutzt vom Test
// (tests/test_playthrough.cpp) und vom Schaufenster der App (-showcase). Der Quelltext darf nichts aufrufen, was ein
// Spieler nicht hat (tests/test_playthrough_rules.cpp prüft ihn).
#include <functional>
#include <string>
#include <vector>

#include "flow/session.h"

namespace gruntz::playthrough {

constexpr int kLevels = 36;  // Training 1 bis 4, dann Level 1 bis 32

// 0 bis 3 Training, danach Level 1 bis 32.
std::string short_name(int index);         // "T1" bis "T4", "1" bis "32"
int level_index(const std::string& name);  // Umkehrung von short_name, -1 bei unbekanntem Namen
std::string level_file(int index);         // Pfad im REZ, z. B. "AREA1/WORLDZ/LEVEL1.WWD"
std::string route_file(int index);         // "05_level01.route"
std::vector<std::string> read_lines(const std::string& path);

// Wird nach jedem Schritt an die Session gerufen (Zeichnen, Nachrichten). false: der Lauf soll enden, der Fahrer wirft
// dann Aborted.
using FrameHook = std::function<bool(Session&)>;
struct Aborted {};

class CampaignPlayer {
public:
    explicit CampaignPlayer(Session& session, FrameHook frame = {});

    // Vor jedem Befehl der Route (Nummer ab 1, Anzahl, Zeile), für die Einblendung der Aufnahme.
    using OrderHook = std::function<void(size_t, size_t, const std::string&)>;
    void set_on_order(OrderHook hook) { on_order_ = std::move(hook); }

    // Ein Schritt der Session (kStepMs), Eingaben leer.
    void frames(int ms);
    // Linksklick an einer Bildstelle.
    void click_at(int x, int y);
    // Knopf der Seite anklicken, false wenn es ihn nicht gibt.
    bool click_button(const std::string& name);
    // Von Titel, Booty- oder Gebietsseite bis ins Level index, wie ein Spieler.
    bool menu_to_level(int index);
    // Zurück ins Menü, wie über Esc und Yes (nach einem gescheiterten Level).
    void leave_level();
    // Ein Level von seiner Startlage bis zum Sieg. SaveCheck::Verify: der Spielstand wird vor dem letzten Befehl
    // abgelegt und geladen und muss danach gleich sein (braucht eine Spielstanddatei an der Session).
    enum class SaveCheck { Skip, Verify };
    bool play_level(int index, const std::vector<std::string>& route, SaveCheck save, std::string& why);

private:
    OrderHook on_order_;
    void update(const SessionInput& in);
    friend class SessionHost;

    Session& s_;
    FrameHook frame_;
};

}  // namespace gruntz::playthrough
