// Easy Mode des Originals (Gruntz.exe, docs/module-game.md): halber Schaden, keine Fallen, keine Geheimbuchstaben.
#include <string>

#include <cstdlib>
#include "check.h"
#include "flow/save_game.h"
#include "flow/session.h"
#include "mini_level.h"

using namespace gruntz;
using gruntz::test::check;
using gruntz::test::Mini;
using gruntz::test::num;

GRUNTZ_TEST_DATA(easy_damage) {
    for (const bool easy : {false, true}) {
        Mini m(game_dir, 16, 10);
        m.game.set_easy(easy);
        m.grunt(2, 4);
        m.set(3, 4, "SPIKEZ");
        m.grunt(10, 4);
        m.grunt(11, 4, "CLUB", 1);
        m.objects().back().points = 1;  // DumbChaser
        m.objects().back().direction = 2;
        m.grunt(13, 7);
        m.icon(14, 7, "GAME_INGAMEICONZ_POWERUPZ_DEATHTOUCH");
        m.start();
        const int32_t a = m.ready(2, 4);
        const int32_t b = m.ready(10, 4);
        m.walk(a, 3, 4);
        m.run(100);
        const int spikes = 20 - m.info(a).health;
        m.run_until(8000, [&] { return m.info(b).health < 20; });
        const int club = 20 - m.info(b).health;
        check(spikes == (easy ? 1 : 2) && club == (easy ? 4 : 8),
              std::string(easy ? "easy" : "normal") + ": Stacheln " + num(spikes) + ", Keule " + num(club));
    }
}

GRUNTZ_TEST_DATA(easy_level) {
    for (const bool easy : {false, true}) {
        Mini m(game_dir, 16, 8);
        m.game.set_easy(easy);
        m.grunt(2, 2);
        m.icon(3, 2, "GAME_INGAMEICONZ_SECRETW");
        m.set(5, 5, "CRUMBLE");
        m.set(6, 5, "DCRUMBLE");
        WwdObject& fire = m.add("StaticHazard", 8, 2);
        fire.damage = 100;
        m.grunt(8, 2);
        m.start();
        const int32_t g = m.ready(2, 2), burnt = m.game.grunt_at(TilePos{8, 2});
        m.walk(g, 3, 2);
        m.run(5000);
        GruntInfo i;
        check(m.game.secret_letters().empty() == easy, "Geheimbuchstabe liegt nur ohne Easy da");
        check(m.type(5, 5) == (easy ? "BRIDGE" : "CRUMBLE") && m.type(6, 5) == (easy ? "DBRIDGE" : "DCRUMBLE"),
              "Brücken " + m.type(5, 5) + " " + m.type(6, 5));
        bool shown = false;  // das Bild erfährt von der festen Brücke
        for (const TileChange& c : m.game.take_tile_changes()) shown = shown || (c.x == 5 && c.y == 5);
        check(shown == easy, "Kachel 5,5 geht ans Bild nur im Easy Mode");
        check((m.game.grunt(burnt, i) && i.health == 20) == easy, "Falle zündet nur ohne Easy");
    }
}

// Ein Spielstand aus dem Easy Mode wird im Easy Mode nachgespielt, auch wenn der Schalter inzwischen aus ist.
GRUNTZ_TEST_DATA(easy_save) {
    const std::string path = std::string(std::getenv("TEMP")) + "/re-gruntz-test-easy-save.txt";
    SaveGame sg;
    sg.level_path = "AREA1/WORLDZ/LEVEL1.WWD";
    sg.easy = true;
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    SaveGame back;
    check(write_save_game(path, sg) && read_save_game(path, back) && back.easy, "easy steht im Spielstand");
    check(s.load_game_from(path) && s.level()->game().easy() && s.level()->save_state().easy,
          "Laden startet das Level im Easy Mode");
}
