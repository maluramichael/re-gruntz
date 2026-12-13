// Durchlauf der Kampagne mit Spielerbefehlen (Karte 3544, docs/durchspielen.md): Hauptmenü, Einzelspieler, Training 1
// bis 4, dann Level 1 bis 32 über Bootybildschirm und Gebietsseiten, am Ende der Abspann. Je Level eine Routendatei
// routes/NN_name.route, zur Laufzeit gelesen. Kopflos, ohne Ton, feste Zeitschritte.
//
// Der Fahrer (engine/flow/campaign_player.h, derselbe Code wie im Schaufenster der App) liest den Spielzustand und
// ändert ihn nur über das, was ein Spieler hat: Mausklicks in den Menüs, die Befehle aus engine/flow/route.h im Level
// und die Knöpfe Save Game und Load Game. Nach einem Level ohne Route oder mit gescheiterter Route beginnt das nächste
// direkt (-level), die Kette ist dort unterbrochen.
//
// GRUNTZ_PLAY_FROM und GRUNTZ_PLAY_TO (T1 bis T4, 1 bis 32) grenzen die Strecke ein, GRUNTZ_PLAY_ROUTES liest die
// Routen aus einem anderen Ordner. Ein Teillauf meldet keine Fortschrittszahl.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "assets/world.h"
#include "check.h"
#include "flow/campaign_player.h"
#include "flow/session.h"

using namespace gruntz;
using namespace gruntz::playthrough;
using gruntz::test::check;

namespace {

std::string route_dir() {
    if (const char* env = std::getenv("GRUNTZ_PLAY_ROUTES")) return env;
    const std::string here = __FILE__;
    return here.substr(0, here.find_last_of("\\/")) + "/../routes";
}

int range_end(const char* variable, int fallback) {
    const char* v = std::getenv(variable);
    if (!v || !*v) return fallback;
    for (int i = 0; i < kLevels; ++i)
        if (short_name(i) == v) return i;
    check(false, std::string(variable) + ": unbekanntes Level " + v);
    return fallback;
}

// Bei einem Hänger: was liegt wo, wer kann was.
void dump(Session& s) {
    LevelPlay* l = s.level();
    if (!l) {
        std::printf("     Level ist zu Ende (%s)\n", s.last_booty().survivors > 0 ? "gewonnen" : "verloren");
        return;
    }
    const Game& g = l->game();
    std::printf("     Levelzeit %u ms\n", g.time_ms());
    for (const GruntInfo& i : g.grunts())
        std::printf("     Grunt %d Team %d (%d,%d) Werkzeug '%s' Spielzeug '%s' Leben %d Ausdauer %d %s\n", i.id,
                    i.team, i.tile.x, i.tile.y, i.tool.c_str(), i.toy.c_str(), i.health, i.stamina,
                    i.busy ? "beschäftigt" : "untätig");
    for (const Game::Item& i : g.items())
        if (i.item != "COIN" && i.item != "HELPBOX")
            std::printf("     Gegenstand %s (%d,%d)\n", i.item.c_str(), i.tile.x, i.tile.y);
    const std::vector<std::string> slots = g.machine_slots();
    for (size_t i = 0; i < slots.size(); ++i)
        if (!slots[i].empty()) std::printf("     Maschine Platz %zu %s\n", i, slots[i].c_str());
    std::printf("     Brunnen %d, gebackene Gruntz %d, verdeckte Gegenstände %d\n", g.goo(), g.cooked_grunts(),
                g.hidden_items());
    for (const WwdObject& o : l->level().main_plane().objects)
        if (o.logic == "ExitTrigger") std::printf("     Fort (%d,%d)\n", o.x / 32, o.y / 32);
}

}  // namespace

GRUNTZ_TEST_DATA(flow_autopilot_campaign) {
    const int from = range_end("GRUNTZ_PLAY_FROM", 0), to = range_end("GRUNTZ_PLAY_TO", kLevels - 1);
    const std::string progress_file = "playthrough_progress.ini", save_file = "playthrough_save.txt";
    std::remove(progress_file.c_str());
    std::remove(save_file.c_str());
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.set_progress_file(progress_file);
    s.set_save_file(save_file);
    CampaignPlayer player(s);

    int won = 0, chain = 0, direct = 0;
    bool unbroken = from == 0;
    std::string open;
    for (int i = from; i <= to; ++i) {
        const std::vector<std::string> route = read_lines(route_dir() + "/" + route_file(i));
        if (route.empty()) {
            open += " " + short_name(i);
            unbroken = false;
            continue;
        }
        // Weiter über die Menüs, wenn das Spiel das Level anbietet, sonst direkt.
        bool started = !s.level() && player.menu_to_level(i);
        const bool by_menu = started;
        if (!started) {
            s.start_level(level_file(i));
            started = s.level() != nullptr;
            ++direct;
        }
        std::string why = "Level lädt nicht";
        const bool ok = started && player.play_level(i, route, CampaignPlayer::SaveCheck::Verify, why);
        check(ok, "Level " + short_name(i) + (by_menu ? "" : " (direkt gestartet)") +
                      (ok ? " gewonnen" : " nicht gewonnen: " + why));
        if (ok) {
            ++won;
            if (unbroken && by_menu) ++chain;
        } else {
            unbroken = false;
            open += " " + short_name(i);
            dump(s);
            player.leave_level();
        }
        if (ok && i == kLevels - 1) check(s.movie() != nullptr, "nach Level 32 läuft der Abspann");
    }
    std::remove(progress_file.c_str());
    std::remove(save_file.c_str());
    std::printf("     gewonnen %d von %d, davon %d am Stück ab dem Hauptmenü, %d direkt gestartet\n", won,
                to - from + 1, chain, direct);
    if (!open.empty()) std::printf("     offen:%s\n", open.c_str());
    if (from == 0 && to == kLevels - 1) gruntz::test::progress("autopilot_levels", won, kLevels);
}
