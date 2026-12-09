// Niemand schummelt (Karte 3544): der Quelltext des Durchlaufs darf nichts aufrufen, was ein Spieler nicht hat. Läuft
// ohne Spieldaten, also auch in tools/check.ps1 und auf GitHub. Der Wegsucher (tools/route) gehört nicht zum
// Durchlauf: er probiert auf Kopien des Spielstands, heraus kommen nur Routenzeilen.
#include <fstream>
#include <sstream>
#include <string>

#include "check.h"

using gruntz::test::check;

namespace {

const char* const kForbidden[] = {
    // Zustand setzen oder verschenken
    "place_grunt", "give_tool", "give_toy", "set_tile", "set_health", "drop_item", "give_curse", "set_time_limit",
    "set_command_sink", "start_battle",
    // Kopien des Spielstands, Kontrollpunkt als Abkürzung
    "restore", "snapshot", "save_checkpoint",
    // Prüf-Autopilot und Entwicklerbefehle
    "teleport", "solve_level", "script_action", "flow/autopilot", "ScriptStep::Kind::Give", "jump_to",
    // Befehle am Befehlsprotokoll vorbei und freigeschaltete Level
    ".apply(", "set_unlocked", "const_cast"};

// Das erste verbotene Wort im Text, leer wenn keines.
std::string forbidden_in(const std::string& text) {
    for (const char* word : kForbidden)
        if (text.find(word) != std::string::npos) return word;
    return std::string();
}

}  // namespace

GRUNTZ_TEST(playthrough_uses_only_player_commands) {
    const std::string here = __FILE__;
    const std::string dir = here.substr(0, here.find_last_of("\\/"));
    for (const char* name : {"/test_playthrough.cpp", "/../engine/flow/route.h", "/../engine/flow/campaign_player.cpp",
                             "/../engine/flow/campaign_player.h"}) {
        std::ifstream in(dir + name);
        std::ostringstream text;
        text << in.rdbuf();
        const std::string found = forbidden_in(text.str());
        check(!text.str().empty() && found.empty(),
              std::string(name + 1) + " ohne verbotene Aufrufe" + (found.empty() ? "" : ": " + found));
    }
    // Gegenprobe: der Sucher schlägt wirklich an.
    check(forbidden_in("g.give_tool(id, \"WARPSTONEZ1\");") == "give_tool" &&
              forbidden_in("lp.game().place_grunt(id, p, true);") == "place_grunt" &&
              forbidden_in("g.command_move(x, y);").empty(),
          "der Sucher erkennt verbotene Aufrufe");
}
