// Speed-Modus (Karte 3447): Ladeprüfung aller Level der Kampagne (Training 1 bis 4, Level 1 bis 32) im Zeitraffer.
// Der Prüf-Autopilot schenkt einem Grunt den Warpstein und setzt ihn ans Fort. Das prüft Laden, Logik und
// Siegweg, löst aber kein Level; wer was wirklich löst, zeigt tests/test_playthrough.cpp (Karte 3544).
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "flow/autopilot.h"
#include "flow/level_play.h"
#include "flow/script.h"
#include "flow/session.h"

using namespace gruntz;
using gruntz::test::check;

GRUNTZ_TEST_DATA(flow_load_all_levels) {
    const GameData data(game_dir);
    std::vector<std::string> levels;
    for (int t = 1; t <= 4; ++t) levels.push_back("AREA1/WORLDZ/TRAINING" + std::to_string(t) + ".WWD");
    for (int n = 1; n <= 32; ++n) levels.push_back(find_level_path(data, std::to_string(n)));
    int won = 0, stones = 0;
    std::string failed;
    for (const std::string& path : levels) {
        try {
            LevelPlay lp(data, path, 640, 480, nullptr, kWithBar);
            const SolveResult r = solve_level(lp);
            if (r.won)
                ++won;
            else
                failed += "\n     " + path + ": " + r.detail;
            if (r.has_warpstone)
                ++stones;
            else
                std::printf("     ohne Warpstein im Level: %s\n", path.c_str());
        } catch (const std::exception& ex) {
            failed += "\n     " + path + ": Ausnahme " + ex.what();
        }
    }
    check(won == int(levels.size()), std::to_string(won) + " von " + std::to_string(levels.size()) +
                                         " Leveln geladen und mit Abkürzung beendet (nicht gelöst)" + failed);
    check(stones > 0, std::to_string(stones) + " Level mit Warpstein");
}

// Speed-Modus: teleport und give als Skriptbefehle, Skript aus Datei, Aufnahme und Wiedergabe.
GRUNTZ_TEST_DATA(flow_speed_script_and_replay) {
    const std::string script_file = "speed_test_script.txt", record_file = "speed_test_record.txt";
    std::ofstream(script_file) << "# Kommentar\nt=100:teleport,5,6\n+50:give GAUNTLETZ\n";
    const std::vector<ScriptStep> steps = parse_script(load_script_text("@" + script_file));
    check(steps.size() == 2 && steps[0].kind == ScriptStep::Kind::Teleport && steps[0].v[1] == 6 &&
              steps[1].time_ms == 150 && steps[1].text == "GAUNTLETZ",
          "Skript aus Datei mit teleport und give");
    const GameData data(game_dir);
    uint32_t recorded_at = 0;
    {
        Session s(data, 640, 480, nullptr);
        s.set_record_file(record_file);
        s.start_level(find_level_path(data, "1"));
        for (int i = 0; i < 600; ++i) s.update(20, SessionInput());
        check(s.script_action(steps[1]), "give rüstet den ersten Grunt aus");
        recorded_at = s.level()->game().time_ms();
    }  // das Ende der Sitzung schreibt die Aufnahme
    Session s(data, 640, 480, nullptr);
    check(s.load_game_from(record_file) && s.level() && s.level()->game().time_ms() == recorded_at,
          "Wiedergabe steht auf der aufgenommenen Levelzeit");
    std::remove(script_file.c_str());
    std::remove(record_file.c_str());
}
