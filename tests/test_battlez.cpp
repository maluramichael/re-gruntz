// Battlez (Karte 3406): Menüseite mit den Schlachtfeldern aus GAME/BATTLEZ, Laden einer Karte.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

#include <cstring>
#include "assets/rez_archive.h"
#include "assets/world.h"
#include "check.h"
#include "flow/level_play.h"
#include "flow/save_game.h"
#include "flow/session.h"
#include "frontend/frontend.h"
#include "game/game.h"
#include "gfx/surface.h"
#include "session_run.h"

using namespace gruntz;
using gruntz::test::check;

namespace {
bool press_button(Session& s, const std::string& id) {
    ScriptStep st;
    st.kind = ScriptStep::Kind::Button;
    st.text = id;
    SessionInput in;
    if (!s.locate(st, in.pointer.x, in.pointer.y)) return false;
    s.update(16, in);
    in.pointer.left = true;
    s.update(16, in);
    in.pointer.left = false;
    s.update(16, in);
    return true;
}

// Rumble in the Rockz from the menu, with these opponents (0 none to 3 difficult) and MaxGruntz.
void start_rumble(Session& s, int third_opponent, int max_gruntz) {
    GameOptions o = s.frontend().options();
    o.battle_opponent[0] = o.battle_opponent[1] = 2;
    o.battle_opponent[2] = third_opponent;
    o.battle_max_gruntz = max_gruntz;
    s.frontend().set_options(o);
    s.frontend().jump_to("single");
    s.frontend().set_loading_auto_ms(0);
    s.update(16, SessionInput());
    check(press_button(s, "BATTLEZ") && press_button(s, "BATTLE2") && press_button(s, "START"), "Rumble: START");
    for (int t = 0; t < 4000 && !s.level(); t += 20) s.update(20, SessionInput());
}
}  // namespace

// Menu | Battlez: Einzelspieler BATTLEZ öffnet die Liste der Karten (Übung zuerst, dann nach der Zahl im Kopf),
// ein Eintrag lädt die Karte aus dem Archiv, Esc führt zurück auf die Seite.
GRUNTZ_TEST_DATA(feature_menu_battlez) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.jump_to("single");
    const SessionInput idle;
    s.update(16, idle);
    check(press_button(s, "BATTLEZ") && s.frontend().page() == Frontend::Page::Battlez,
          "Einzelspieler BATTLEZ öffnet die Seite");
    if (const char* dir = std::getenv("GRUNTZ_SHOT_DIR")) {
        Surface shot(640, 480);
        s.draw(shot);
        shot.save_bmp(std::string(dir) + "/battlez-menue.bmp");
    }
    const std::vector<std::string>& list = s.frontend().battlez_levels();
    check(list.size() == 9 && list[0] == "GAME/BATTLEZ/TRAINING.WWD",
          "9 Karten, Übung zuerst (" + std::to_string(list.size()) + ")");
    check(list.size() == 9 && list[1] == "GAME/BATTLEZ/RUMBLE IN THE ROCKZ.WWD" &&
              list[8] == "GAME/BATTLEZ/STAR WARZ.WWD",
          "danach nach der Zahl im Kopf (Battlez 1 bis 29)");
    check(press_button(s, "BATTLE1") && s.frontend().page() == Frontend::Page::BattleSetup,
          "Eintrag öffnet Battlez Setup");
    check(s.frontend().options().battle_opponent[0] == 2 && s.frontend().options().battle_max_gruntz == 8,
          "Vorgabe: drei Gegner normal, MaxGruntz 8");
    if (const char* dir = std::getenv("GRUNTZ_SHOT_DIR")) {
        Surface shot(640, 480);
        s.draw(shot);
        shot.save_bmp(std::string(dir) + "/battlez-setup.bmp");
    }
    check(press_button(s, "OPPONENT1") && s.frontend().options().battle_opponent[0] == 3, "Gegner 1: difficult");
    check(press_button(s, "OPPONENT1") && s.frontend().options().battle_opponent[0] == 0,
          "Gegner 1: none (nach difficult)");
    check(press_button(s, "MAXGRUNTZ") && s.frontend().options().battle_max_gruntz == 9, "MaxGruntz 9");
    check(press_button(s, "OPPONENT2") && press_button(s, "OPPONENT2") && press_button(s, "OPPONENT2") &&
              s.frontend().options().battle_opponent[1] == 1,
          "Gegner 2 easy");
    s.frontend().set_loading_auto_ms(0);
    check(press_button(s, "START"), "START");
    for (int t = 0; t < 4000 && !s.level(); t += 20) s.update(20, idle);
    check(s.level() && s.level()->path() == "GAME/BATTLEZ/TRAINING.WWD", "Karte aus dem Archiv gestartet");
    if (s.level()) {
        const Game& g = s.level()->game();
        check(!g.battle_team(1).in_game && g.battle_team(2).in_game && g.battle_team(2).difficulty == 0 &&
                  g.battle_team(3).difficulty == 1,
              "Setup: Gegner 1 none, 2 easy, 3 normal");
        check(g.battle_team(2).max_gruntz == 9, "MaxGruntz 9 gilt");
    }
    SessionInput esc;
    esc.escape = true;
    for (int t = 0; t < 200; t += 20) s.update(20, idle);
    s.update(20, esc);
    s.update(20, idle);
    check(press_button(s, "YES") && !s.level() && s.frontend().page() == Frontend::Page::Battlez,
          "Esc, Yes: zurück zu den Battlez-Karten");
    check(!s.frontend().level_won("GAME/BATTLEZ/TRAINING.WWD"), "Battlez schaltet keine Questz-Level frei");
}

// ---- Spiellogik (Game) ----
namespace {
const char* const kRumble = "GAME/BATTLEZ/RUMBLE IN THE ROCKZ.WWD";

constexpr bool kNotStarted = false;

struct Battle {
    explicit Battle(const GameData& data, const char* path = kRumble, bool start = true) {
        const ByteView bytes = data.load(path);
        level = WwdLevel::decode(bytes);
        game.load(data, level);
        if (start) game.start_battle(Game::BattleSetup{});
    }
    WwdLevel level;
    Game game;
    TilePos fort(int team) const {
        for (const WwdObject& o : level.main_plane().objects)
            if (o.logic == "ExitTrigger" && o.smarts == team) return tile_at(o.x, o.y);
        return {};
    }
    int32_t any_grunt(int team) const {
        for (const GruntInfo& g : game.grunts())
            if (g.team == team && g.alive) return g.id;
        return 0;
    }
};
// Two players and no computer: nobody walks by himself.
Game::BattleSetup two_players() {
    Game::BattleSetup setup;
    setup.active[2] = setup.active[3] = false;
    setup.difficulty[1] = -1;
    return setup;
}
void run_ms(Game& g, uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 100) g.tick(100);
}
}  // namespace

// Rules | Battlez: Start. Vier Teams, je ein Grunt auf jedem eigenen Erschaffungspunkt (Rumble in the Rockz: 5 je
// Team), Brunnen leer, Öfen leer; der Mensch ist Team 0 (Belege docs/module-battlez.md, FUN_004d2b50).
GRUNTZ_TEST_DATA(rules_battlez_start) {
    const GameData data(game_dir);
    const Battle b(data);
    check(b.game.is_battle(), "Karte gilt als Battlez");
    for (int t = 0; t < 4; ++t) {
        const Game::BattleTeamInfo i = b.game.battle_team(t);
        check(i.in_game && !i.defeated && i.grunts == 5,
              "Team " + std::to_string(t) + ": 5 Gruntz (" + std::to_string(i.grunts) + ")");
    }
    check(b.game.battle_team(0).difficulty == -1 && b.game.battle_team(1).difficulty == 1,
          "Platz 0 Mensch, die anderen Computer (normal)");
    check(b.game.goo(0) == 0 && !b.game.oven(0, 0) && b.game.battle_team(0).well == 0, "Brunnen und Öfen leer");
    const Battle none(data, kRumble, false);
    check(none.game.battle_team(0).grunts == 0, "ohne start_battle bleibt die Karte leer");
    // Platz 3 nicht im Spiel, MaxGruntz 3 für Platz 1.
    Battle two(data, kRumble, false);
    Game::BattleSetup s;
    s.active[3] = false;
    s.max_gruntz[1] = 3;
    two.game.start_battle(s);
    check(!two.game.battle_team(3).in_game && two.game.battle_team(3).grunts == 0,
          "Platz 3 nicht im Spiel: keine Gruntz");
    check(two.game.battle_team(1).grunts == 3,
          "MaxGruntz 3 begrenzt die Startgruntz (" + std::to_string(two.game.battle_team(1).grunts) + ")");
}

// Rules | Battlez: Goo-Brunnen. +1 alle 600 ms, bei 100 backt ein Grunt in 5 s im ersten freien Ofen.
GRUNTZ_TEST_DATA(rules_battlez_goo_well) {
    const GameData data(game_dir);
    Battle b(data);
    run_ms(b.game, 6000);
    const int w = b.game.battle_team(0).well;
    check(w >= 9 && w <= 10, "nach 6 s rund 10 Goo (" + std::to_string(w) + ")");
    run_ms(b.game, 54000);
    check(b.game.battle_team(0).well == 0 && !b.game.oven(0, 0),
          "nach 60 s voll: der Grunt backt, Brunnen wieder leer");
    run_ms(b.game, 5200);
    check(b.game.oven(0, 0), "nach 5 s Backzeit ist der Grunt im Ofen fertig");
}

// Rules | Battlez: Fort einnehmen. Ein Grunt eines anderen Teams im 3x3-Feld erobert das Fort: der Besitzer scheidet
// aus, seine Gruntz sprengen sich, Erschaffungspunkte gehen an den Eroberer, der Eroberer verschwindet; 3 s später
// Niederlage.
GRUNTZ_TEST_DATA(rules_battlez_conquer_fort) {
    const GameData data(game_dir);
    Battle b(data);
    const TilePos f = b.fort(0);
    const int32_t raider = b.any_grunt(1);
    check(raider != 0 && b.game.place_grunt(raider, TilePos{f.x + 1, f.y + 1}, kArrive),
          "Grunt von Team 1 neben Fort 0 gesetzt");
    check(b.game.battle_team(0).defeated, "Team 0 ausgeschieden");
    check(b.game.fort_owner(0) == 1 && b.game.battle_team(1).forts == 1, "Fort 0 gehört Team 1 (Fortz 1)");
    run_ms(b.game, 500);
    check(b.game.battle_team(0).grunts == 0, "Gruntz von Team 0 sind tot");
    check(b.game.state() == GameState::Running, "Niederlage erst nach 3 s");
    run_ms(b.game, 3000);
    check(b.game.state() == GameState::Lost, "Niederlage");
    bool conquered = false;
    for (const GameEvent& e : b.game.take_events())
        conquered |= e.kind == GameEventKind::Conquered && e.detail == "0 1";
    check(conquered, "Ereignis Conquered 0 1");
}

// Rules | Battlez: Sieg. Alle drei Computerforts fallen an den Menschen, nach 3 s Sieg.
GRUNTZ_TEST_DATA(rules_battlez_win) {
    const GameData data(game_dir);
    Battle b(data);
    for (int t = 1; t <= 3; ++t) {
        const TilePos f = b.fort(t);
        const int32_t raider = b.any_grunt(0);
        check(raider != 0 && b.game.place_grunt(raider, TilePos{f.x - 1, f.y - 1}, kArrive),
              "Grunt von Team 0 neben Fort " + std::to_string(t));
        run_ms(b.game, 2500);  // der Eroberer geht ab, bevor der nächste kommt
    }
    check(b.game.battle_team(0).forts == 3, "drei Forts erobert");
    run_ms(b.game, 3500);
    check(b.game.state() == GameState::Won, "Sieg");
}

// Rules | Battlez: Computergegner. Nach 40 s sind Nachschub und Marsch zu sehen, und zwei Läufe gleichen sich
// (deterministisch).
GRUNTZ_TEST_DATA(rules_battlez_ai) {
    const GameData data(game_dir);
    auto run = [&](std::string& key) {
        Battle b(data);
        run_ms(b.game, 40000);
        const Game::BattleTeamInfo i = b.game.battle_team(1);
        for (const GruntInfo& g : b.game.grunts())
            key += std::to_string(g.id) + ":" + std::to_string(g.team) + "," + std::to_string(g.tile.x) + "," +
                   std::to_string(g.tile.y) + ";";
        return i;
    };
    std::string k1, k2;
    const Game::BattleTeamInfo i = run(k1);
    run(k2);
    check(i.made > 5, "Team 1 hat Nachschub gebaut (" + std::to_string(i.made) + " Gruntz insgesamt)");
    check(k1 == k2, "zwei Läufe ergeben denselben Stand");
}

// Rules | Battlez: a fixed match against three computers, team 0 idle. State checksum and living Gruntz are pinned, so
// a change in forts, goo well, computer players or curses does not pass unnoticed. After an intended rule change take
// the new values from the output of the case and raise kProtocolVersion (engine/net/protocol.h).
// Recorded on Windows (MSVC x86) and Linux (clang x86-64) with identical values; macOS was not run.
GRUNTZ_TEST_DATA(rules_battlez_fingerprint) {
    struct Pin {
        uint32_t ms, checksum;
        size_t grunts;
    };
    constexpr Pin kPins[] = {{60000, 0x23eb75b5, 26}, {120000, 0x3449d4d0, 26}, {300000, 0x8496948d, 26}};
    const GameData data(game_dir);
    Battle b(data);
    uint32_t at = 0;
    for (const Pin& pin : kPins) {
        run_ms(b.game, pin.ms - at);
        at = pin.ms;
        size_t alive = 0;
        for (const GruntInfo& g : b.game.grunts()) alive += g.alive ? 1 : 0;
        const std::string name = std::to_string(pin.ms / 1000) + " s";
        if (pin.ms < 300000) check(b.game.state() == GameState::Running, name + ": the match is still running");
        std::printf("     %s: checksum %08x, %zu Gruntz\n", name.c_str(), b.game.checksum(), alive);
#ifdef __APPLE__
        std::printf("     %s: not recorded for macOS\n", name.c_str());
#else
        check(b.game.checksum() == pin.checksum && alive == pin.grunts, name + ": pinned state");
#endif
    }
}

// Rules | Battlez: the alert of the fort. An enemy less than 8 tiles away is reported once, only to the owner; one who
// comes back within 30 s is not, one who comes back later is.
GRUNTZ_TEST_DATA(rules_battlez_fort_alert) {
    const GameData data(game_dir);
    Battle b(data, kRumble, kNotStarted);
    b.game.start_battle(two_players());
    const TilePos f = b.fort(0);
    const int32_t raider = b.any_grunt(1);
    TilePos home;
    for (const GruntInfo& g : b.game.grunts())
        if (g.id == raider) home = g.tile;
    auto alerts = [&](uint32_t ms) {
        run_ms(b.game, ms);
        int n = 0;
        for (const GameEvent& e : b.game.take_events()) {
            if (e.kind != GameEventKind::FortAlert) continue;
            ++n;
            check(e.only_team == 0 && e.x == tile_center(f.x) && e.y == tile_center(f.y), "only the owner is told");
        }
        return n;
    };
    // The square of the distance counts, 64 is outside: the guard points of the fort lie at 8 and 3 tiles (73) and at 3
    // and 7 tiles (58).
    const TilePos close_by{f.x + 3, f.y + 7};
    check(alerts(7000) == 0, "no enemy, no alert");
    check(b.game.place_grunt(raider, TilePos{f.x + 8, f.y + 3}, kArrive), "enemy at 8 and 3 tiles");
    check(alerts(14000) == 0, "outside: no alert");
    check(b.game.place_grunt(raider, close_by, kArrive), "enemy at 3 and 7 tiles");
    check(alerts(6800) == 1, "one alert within a loop of the warlord");
    check(alerts(40000) == 0, "the enemy stays: no second alert");
    // Calm (2.4 s), joy (7.45 s) and the next look (6.6 s) take less than 17 s.
    check(b.game.place_grunt(raider, home, kArrive) && alerts(17000) == 0, "the enemy is gone");
    check(b.game.place_grunt(raider, close_by, kArrive) && alerts(6900) == 1, "he is back: alert");
    check(b.game.place_grunt(raider, home, kArrive) && alerts(2500) == 0, "gone again");
    check(b.game.place_grunt(raider, close_by, kArrive) && alerts(20000) == 0,
          "back within 30 s: the warlord panics without a message");
    GruntInfo info;
    check(b.game.grunt(raider, info) && info.alive, "the enemy lived through all of it");
}

// Rules | Curses: ein Fluch wirkt 30 s auf das Team (give_curse), die Zeit läuft ab.
GRUNTZ_TEST_DATA(rules_battlez_curse_timer) {
    const GameData data(game_dir);
    Battle b(data);
    b.game.give_curse(0, Game::ScreenShake);
    check(b.game.curse_remaining(0, Game::ScreenShake) == 30000 && b.game.curse_remaining(0, Game::MiniCam) == 0,
          "Fluch 30 s, die anderen aus");
    run_ms(b.game, 10000);
    const int left = b.game.curse_remaining(0, Game::ScreenShake);
    check(left > 19000 && left <= 20000, "nach 10 s noch 20 s (" + std::to_string(left) + ")");
    run_ms(b.game, 20500);
    check(b.game.curse_remaining(0, Game::ScreenShake) == 0, "nach 30 s abgelaufen");
}

// Display | Curses: die Darstellung der Flüche auf dem Spielfeld (Schwarzbild, Minikamera, Wackeln, Zufallsfarben).
GRUNTZ_TEST_DATA(display_battlez_curses) {
    const GameData data(game_dir);
    LevelPlay lp(data, kRumble, 640, 480, nullptr, kWithBar);
    const LevelInput idle;
    lp.update(16, idle);
    Surface base(640, 480);
    lp.draw(base);
    auto black_share = [](const Surface& s, int x0, int y0, int x1, int y1) {
        int black = 0, total = 0;
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x, ++total)
                black += (s.pixels()[size_t(y) * size_t(s.width()) + size_t(x)] & 0xFFFFFF) == 0;
        return total ? black * 100 / total : 0;
    };
    check(black_share(base, 0, 0, 480, 480) < 10, "ohne Fluch kaum Schwarz auf dem Spielfeld");
    lp.game().give_curse(0, Game::MiniCam);
    lp.update(16, idle);
    Surface mini(640, 480);
    lp.draw(mini);
    check(black_share(mini, 0, 0, 480, 60) == 100 && black_share(mini, 0, 0, 40, 480) == 100,
          "Minikamera: Rand schwarz");
    check(black_share(mini, 240 - 80, 240 - 80, 240 + 80, 240 + 80) < 10, "Minikamera: Mitte (192 x 192) sichtbar");
    lp.game().give_curse(0, Game::MiniCam, 1);
    lp.game().give_curse(0, Game::BlackScreen);
    lp.update(16, idle);
    Surface dark(640, 480);
    lp.draw(dark);
    check(black_share(dark, 0, 0, 480, 480) > 85,
          "Schwarzbild: fast alles schwarz (" + std::to_string(black_share(dark, 0, 0, 480, 480)) + " %)");
    lp.game().give_curse(0, Game::BlackScreen, 1);
    lp.game().give_curse(0, Game::ScreenShake);
    Surface a(640, 480), b(640, 480);
    lp.update(16, idle);
    lp.draw(a);
    for (int i = 0; i < 4; ++i) lp.update(16, idle);
    lp.draw(b);
    check(a.pixels()[240 * 640 + 200] != 0 && std::memcmp(a.pixels(), b.pixels(), size_t(640) * 480 * 4) != 0,
          "Wackeln: das Bild ändert sich von selbst");
}

// Rules | Curses: Ein Computergrunt auf einem Fluch-Symbol legt den Fluch 30 s auf den Menschen, nicht auf sich; die
// Statistik zählt ihn. (Die Karten tragen die Flüche als InGameIcon, z. B. BLACKSCREEN, SCREENSHAKE.)
GRUNTZ_TEST_DATA(rules_battlez_curse_pickup) {
    const GameData data(game_dir);
    Battle b(data);
    TilePos at;
    std::string kind;
    for (const WwdObject& o : b.level.main_plane().objects)
        if (o.logic == "InGameIcon" && o.image_set.find("SCREENSHAKE") != std::string::npos) {
            at = tile_at(o.x, o.y);
            kind = "SCREENSHAKE";
            break;
        }
    check(!kind.empty(), "ein Fluch-Symbol auf der Karte");
    b.game.place_grunt(b.any_grunt(1), TilePos{at.x, at.y}, true);
    check(b.game.curse_remaining(0, Game::ScreenShake) > 29000,
          "Mensch verflucht (" + std::to_string(b.game.curse_remaining(0, Game::ScreenShake)) + " ms)");
    check(b.game.curse_remaining(1, Game::ScreenShake) == 0 && b.game.curse_remaining(2, Game::ScreenShake) == 0,
          "der Aufheber und die anderen Computer nicht");
    check(b.game.battle_team(1).curses == 1, "Statistik Cursez 1");
}

// Rules | Items: Stoppuhr. Mit Zeitlimit addiert sie eine Minute, bei Ablauf sterben die eigenen Gruntz; ohne Limit
// nichts.
GRUNTZ_TEST_DATA(rules_stopwatch) {
    const GameData data(game_dir);
    Battle b(data);
    const int32_t id = b.any_grunt(0);
    GruntInfo gi;
    check(b.game.grunt(id, gi), "Grunt da");
    b.game.drop_item(TilePos{gi.tile.x + 1, gi.tile.y}, "STOPWATCH");
    b.game.place_grunt(id, TilePos{gi.tile.x + 1, gi.tile.y}, kArrive);
    check(b.game.time_left_ms() == 0, "ohne Limit ändert die Stoppuhr nichts");
    b.game.set_time_limit(10000);
    run_ms(b.game, 3000);
    check(b.game.time_left_ms() > 6900 && b.game.time_left_ms() <= 7000,
          "Zeitlimit läuft (" + std::to_string(b.game.time_left_ms()) + " ms)");
    b.game.drop_item(TilePos{gi.tile.x + 2, gi.tile.y}, "STOPWATCH");
    b.game.place_grunt(id, TilePos{gi.tile.x + 2, gi.tile.y}, kArrive);
    check(b.game.time_left_ms() > 66900, "Stoppuhr addiert 60 s (" + std::to_string(b.game.time_left_ms()) + " ms)");
    run_ms(b.game, 68000);
    check(b.game.time_left_ms() == 0 && b.game.battle_team(0).grunts == 0,
          "Zeit abgelaufen: die eigenen Gruntz sind tot");
}

// Flow | Battlez: Sieg im Spiel führt auf die Battle-Statz-Seite (MULTI.PCX, eine Spalte je Team), Klick zurück zur
// Kartenliste.
GRUNTZ_TEST_DATA(flow_battlez_booty) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.frontend().jump_to("single");
    const SessionInput idle;
    s.update(16, idle);
    check(press_button(s, "BATTLEZ"), "Battlez-Seite");
    s.frontend().set_loading_auto_ms(0);
    check(press_button(s, "BATTLE2") && press_button(s, "START"), "Rumble in the Rockz gewählt, START");
    for (int t = 0; t < 4000 && !s.level(); t += 20) s.update(20, idle);
    check(s.level() != nullptr, "Karte läuft");
    if (!s.level()) return;
    Game& g = s.level()->game();
    for (int t = 1; t <= 3; ++t) {
        TilePos f;
        for (const WwdObject& o : s.level()->level().main_plane().objects)
            if (o.logic == "ExitTrigger" && o.smarts == t) f = tile_at(o.x, o.y);
        int32_t raider = 0;
        for (const GruntInfo& gi : g.grunts())
            if (gi.team == 0 && gi.alive) raider = gi.id;
        g.place_grunt(raider, TilePos{f.x - 1, f.y - 1}, kArrive);
        for (int ms = 0; ms < 2500; ms += 100) g.tick(100);
    }
    for (int t = 0; t < 8000 && s.frontend().state() != Frontend::State::Booty; t += 100) s.update(100, idle);
    check(s.frontend().state() == Frontend::State::Booty, "Battle-Statz-Seite nach dem Sieg");
    Surface shot(640, 480);
    s.draw(shot);
    int lit = 0;
    for (size_t i = 0; i < size_t(640) * 480; ++i) lit += (shot.pixels()[i] & 0xFFFFFF) != 0;
    check(lit > 200000, "Seite gezeichnet (" + std::to_string(lit) + " Bildpunkte)");
    if (const char* dir = std::getenv("GRUNTZ_SHOT_DIR")) shot.save_bmp(std::string(dir) + "/battlez-statz.bmp");
    for (int t = 0; t < 3000; t += 100) s.update(100, idle);  // die Seite nimmt den Klick erst nach einer Sperre an
    SessionInput click;
    click.pointer.left = true;
    s.update(20, click);
    s.update(20, idle);
    check(s.frontend().state() == Frontend::State::Menu && s.frontend().page() == Frontend::Page::Battlez,
          "Klick auf der Statistik: zurück zur Kartenliste (Seite " + std::to_string(int(s.frontend().page())) + ")");
}

// Display | Battlez: Mit dem Fort wechseln Pads und Fahnen des Verlierers die Farbe (Recolor, Teamfarbe des Siegers,
// Fahnen dazu das Bild des Siegers). Rumble in the Rockz: Team 0 hat 5 Pads und 5 Fahnen.
GRUNTZ_TEST_DATA(display_battlez_conquer_recolor) {
    const GameData data(game_dir);
    Battle b(data);
    b.game.take_object_changes();
    const TilePos f = b.fort(0);
    b.game.place_grunt(b.any_grunt(2), TilePos{f.x + 1, f.y + 1}, true);
    int pads = 0, flags = 0;
    for (const ObjectChange& c : b.game.take_object_changes()) {
        if (c.kind != ObjectChange::Kind::Recolor) continue;
        check(c.color == "BLUE", "Teamfarbe des Siegers (Team 2: BLUE)");
        if (c.image_set.empty())
            ++pads;
        else {
            ++flags;
            check(c.image_set == "GAME/IMAGEZ/FORTRESSFLAGZ/PATTON", "Fahne mit dem Bild von PATTON");
        }
    }
    check(pads == 5 && flags == 5,
          "5 Pads und 5 Fahnen umgefärbt (" + std::to_string(pads) + " / " + std::to_string(flags) + ")");
}

// Pixels in the yellow of the notices at the top of a playfield of 640x480.
static int yellow_at_top(const Surface& s) {
    int n = 0;
    for (int y = 4; y < 40; ++y)
        for (int x = 40; x < 440; ++x) {
            const uint32_t c = s.pixels()[size_t(y) * 640 + size_t(x)];
            n += ((c >> 16) & 0xFF) > 230 && ((c >> 8) & 0xFF) > 190 && (c & 0xFF) < 60;
        }
    return n;
}

// Display | Battlez: Die Meldung "<Verlierer> was conquered by <Sieger>!" erscheint oben im Spielfeld und verschwindet
// nach 5 s.
GRUNTZ_TEST_DATA(display_battlez_conquer_notice) {
    const GameData data(game_dir);
    LevelPlay lp(data, kRumble, 640, 480, nullptr, kWithBar);
    const LevelInput idle;
    lp.update(16, idle);
    auto yellow_top = [&] {
        Surface s(640, 480);
        lp.draw(s);
        return yellow_at_top(s);
    };
    const int before = yellow_top();
    TilePos f;
    for (const WwdObject& o : lp.level().main_plane().objects)
        if (o.logic == "ExitTrigger" && o.smarts == 0) f = tile_at(o.x, o.y);
    int32_t raider = 0;
    for (const GruntInfo& g : lp.game().grunts())
        if (g.team == 1) raider = g.id;
    lp.game().place_grunt(raider, TilePos{f.x + 1, f.y + 1}, kArrive);
    lp.update(16, idle);
    check(yellow_top() > before + 80, "Meldung zeichnet gelbe Schrift oben (" + std::to_string(before) + " -> " +
                                          std::to_string(yellow_top()) + ")");
    for (int t = 0; t < 5200; t += 100) lp.update(100, idle);
    check(yellow_top() <= before + 20, "Meldung nach 5 s weg");
}

// A match of two players in which a grunt of the other one is put near the fort of `attacked`, for one loop of the
// warlord or until the notice stands there.
struct FortAttack {
    test::RecordingSink sink;
    const Game::BattleSetup setup = two_players();
    LevelPlay lp;
    Surface screen{640, 480};
    int before = 0, most = 0;  // yellow pixels at the top without the notice, and the most since then

    FortAttack(const GameData& data, int attacked) : lp(data, kRumble, 640, 480, &sink, kWithBar, &setup) {
        lp.update(16, LevelInput());
        before = most = yellow();
        TilePos f;
        for (const WwdObject& o : lp.level().main_plane().objects)
            if (o.logic == "ExitTrigger" && o.smarts == attacked) f = tile_at(o.x, o.y);
        // A guard point at the first fort, a switch at the second: both can be walked on.
        const TilePos p = attacked == 0 ? TilePos{f.x + 3, f.y + 7} : TilePos{f.x - 3, f.y + 4};
        for (const GruntInfo& g : lp.game().grunts())
            if (g.team != attacked && lp.game().place_grunt(g.id, p, kArrive)) break;
        for (int t = 0; t < 7000 && most <= before + 80; t += 100) {
            lp.update(100, LevelInput());
            most = (std::max)(most, yellow());
        }
        const std::vector<GruntInfo> all = lp.game().grunts();
        check(std::any_of(all.begin(), all.end(), [&](const GruntInfo& g) { return g.alive && g.tile == p; }),
              "the enemy stands near the fort of team " + std::to_string(attacked));
    }
    int yellow() {
        lp.draw(screen);
        return yellow_at_top(screen);
    }
    long voices() const {
        return long(std::count_if(sink.plays.begin(), sink.plays.end(), [](const test::RecordingSink::Play& p) {
            return p.path.find("WARLORDZGRUNTMP/PANIC") != std::string::npos;
        }));
    }
};

// Display | Battlez: "ALERT - Your Fort is under attack!" stands at the top of the playfield for 5 s, with a voice of
// the warlord; an attack on the fort of another team shows nothing.
GRUNTZ_TEST_DATA(display_battlez_fort_alert) {
    const GameData data(game_dir);
    FortAttack own(data, 0);
    check(own.most > own.before + 80 && own.voices() == 1, "own fort: yellow text and one voice");
    if (const char* dir = std::getenv("GRUNTZ_SHOT_DIR"))
        own.screen.save_bmp(std::string(dir) + "/battlez-fort-alert.bmp");
    for (int t = 0; t < 5200; t += 100) own.lp.update(100, LevelInput());
    check(own.yellow() <= own.before + 20, "gone after 5 s");
    const FortAttack other(data, 1);
    check(other.most <= other.before + 20 && other.voices() == 0, "the fort of another team: no text, no voice");
}

// Interface | Battlez-Seite (Karte 3441): in Battlez ist der Mehrspieler-Reiter aktiv; die Warlord-Köpfe wählen das
// Team, dessen Gruntz darunter stehen (die Zeilenzahl folgt dem Team).
GRUNTZ_TEST_DATA(ui_battlez_page) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.start_level(kRumble);
    const SessionInput idle;
    for (int t = 0; t < 2000; t += 20) s.update(20, idle);
    LevelPlay& lp = *s.level();
    check(press_button(s, "TAB:MULTIPLAYERTAB") && lp.side_bar()->tab() == SideBar::Tab::Multiplayer,
          "Battlez-Reiter wählbar");
    check(lp.side_bar()->view_team() == 0, "zuerst das eigene Team");
    check(press_button(s, "HEAD:2") && lp.side_bar()->view_team() == 2, "Klick auf den Kopf von Team 2");
    lp.set_camera(0, 0);
    check(press_button(s, "BAR:0"), "erste Zeile von Team 2 angeklickt");
    s.update(20, idle);
    TilePos t2;
    for (const GruntInfo& g : lp.game().grunts())
        if (g.team == 2) {
            t2 = g.tile;
            break;
        }
    check(std::abs(lp.cam_x() + lp.play_w() / 2 - t2.x * 32) <= 64 ||
              std::abs(lp.cam_x() - (lp.level().main_plane().tiles_x * 32 - lp.play_w())) <= 4,
          "Hauptschirm auf einen Grunt von Team 2 (Kamera " + std::to_string(lp.cam_x()) + ", Grunt " +
              std::to_string(t2.x * 32) + ")");
    if (const char* dir = std::getenv("GRUNTZ_SHOT_DIR")) {
        Surface sh(640, 480);
        s.draw(sh);
        sh.save_bmp(std::string(dir) + "/battlez-seite.bmp");
    }
}

namespace {
using Neighbour = std::pair<int32_t, TilePos>;

// Stellt bis zu vier weitere Gruntz des Teams 0 nahe um den Zaubernden (Test, nicht der Durchlauf).
std::vector<Neighbour> gather_neighbours(Game& game, int32_t caster, TilePos at) {
    static const int dx[] = {1, -1, 0, 0, 1, 1, -1, -1}, dy[] = {0, 0, 1, -1, 1, -1, 1, -1};
    std::vector<Neighbour> nearby;
    for (const GruntInfo& g : game.grunts()) {
        if (g.team != 0 || g.id == caster || !g.alive || nearby.size() >= 4) continue;
        bool placed = false;
        for (int d = 1; d < 6 && !placed; ++d)
            for (int k = 0; k < 8 && !placed; ++k) {
                const TilePos p{at.x + dx[k] * d, at.y + dy[k] * d};
                placed = game.place_grunt(g.id, p);
                if (placed) nearby.push_back({g.id, p});
            }
    }
    return nearby;
}

struct SpellEffects {
    bool toys = false, teleported = false;
};

// Was ein Zauber mit den Nahen gemacht hat: spielen sie mit einem Spielzeug, stehen sie weit weg.
void note_effects(const Game& game, const std::vector<Neighbour>& nearby, SpellEffects& fx) {
    for (const GruntInfo& g : game.grunts())
        for (const Neighbour& n : nearby) {
            if (g.id != n.first || !g.alive) continue;
            if (g.action == GruntAction::Play) fx.toys = true;
            if (std::max(std::abs(g.tile.x - n.second.x), std::abs(g.tile.y - n.second.y)) > 12) fx.teleported = true;
        }
}
}  // namespace

// Rules | Battlez: Stab und Rolle wirken einen zufälligen Zauber, darunter Random Toyz (Nahe spielen mit einem
// Spielzeug) und Teleport (Nahe landen weit weg). Spielhilfe "Spellz": "In a Battlez game, Magic Wandz will cast
// totally random Spellz". Jeder Versuch lädt die Karte neu und lässt vor dem Zauber etwas anders lange laufen, damit
// die Zufallsfolge eine andere ist.
GRUNTZ_TEST_DATA(rules_battlez_random_spells) {
    const GameData data(game_dir);
    SpellEffects fx;
    int casts = 0;
    for (int attempt = 0; attempt < 40 && !(fx.toys && fx.teleported); ++attempt) {
        Battle b(data);
        const int32_t caster = b.any_grunt(0);
        if (caster == 0 || !b.game.give_tool(caster, "WAND")) continue;
        run_ms(b.game, 1000 + 130 * uint32_t(attempt));
        TilePos at{-1, -1};
        for (const GruntInfo& g : b.game.grunts())
            if (g.id == caster) at = g.tile;
        const std::vector<Neighbour> nearby = gather_neighbours(b.game, caster, at);
        b.game.select(caster);
        if (nearby.empty() || !b.game.command_cast()) continue;
        ++casts;
        run_ms(b.game, 1500);
        note_effects(b.game, nearby, fx);
    }
    check(casts > 0, "Zauber gewirkt (" + std::to_string(casts) + ")");
    check(fx.toys, "ein Zauber lässt Nahe mit einem Spielzeug spielen (Random Toyz)");
    check(fx.teleported, "ein Zauber setzt Nahe weit weg (Teleport)");
}

// Flow | Battlez: a saved match comes back with its own setup, whatever the options say by then.
GRUNTZ_TEST_DATA(flow_battlez_save_keeps_setup) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.set_save_file("battlez-setup.sav");
    start_rumble(s, 0, 5);
    check(s.level() != nullptr, "the match runs");
    if (!s.level()) return;
    while (s.level()->game().time_ms() < 20000) s.update(20, SessionInput());
    const uint32_t saved_at = s.level()->game().time_ms();
    const uint32_t straight = s.level()->game().checksum();
    check(s.save_game(), "saved");

    GameOptions o = s.frontend().options();
    o.battle_opponent[2] = 2;
    o.battle_max_gruntz = 8;
    s.frontend().set_options(o);
    check(s.load_game() && s.level(), "loaded");
    if (!s.level()) return;
    const Game& g = s.level()->game();
    check(g.battle_team(1).in_game && g.battle_team(2).in_game && !g.battle_team(3).in_game, "the same two opponents");
    check(g.battle_team(1).max_gruntz == 5, "MaxGruntz 5");
    check(g.time_ms() == saved_at && g.checksum() == straight, "the same state as the straight run");
    check(s.frontend().options().battle_opponent[2] == 2 && s.frontend().options().battle_max_gruntz == 8,
          "loading leaves the options of the player alone");
    std::remove("battlez-setup.sav");
}

// Flow | Battlez: a save from before the setup was stored starts with the options, as it did then.
GRUNTZ_TEST_DATA(flow_battlez_old_save_takes_options) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    GameOptions o = s.frontend().options();
    o.battle_opponent[2] = 0;
    s.frontend().set_options(o);
    SaveGame old;
    old.level_path = kRumble;
    old.time_ms = 1000;
    check(write_save_game("battlez-old.sav", old) && s.load_game_from("battlez-old.sav") && s.level(), "loaded");
    if (s.level())
        check(s.level()->game().battle_team(2).in_game && !s.level()->game().battle_team(3).in_game,
              "teams as the options say");
    std::remove("battlez-old.sav");
}
