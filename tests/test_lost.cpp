// What comes after a defeat: the dialog, its choices and keys (docs/module-flow.md, "After a defeat").
#include <cstdlib>
#include <string>

#include "assets/rez_archive.h"
#include "check.h"
#include "flow/campaign_player.h"
#include "flow/keys.h"
#include "flow/level_play.h"
#include "flow/script.h"
#include "flow/session.h"
#include "gfx/surface.h"
#include "scene/sprite_cache.h"
#include "session_run.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {
// Level 1 with both own gruntz in the water.
struct LostLevel {
    explicit LostLevel(const std::string& game_dir) : data(game_dir), s(data, 640, 480, &sink) {
        s.set_side_bar(true);
        s.start_level(find_level_path(data, "1"));
        frames(7000);
        drown();
    }
    void drown() {
        Game& g = s.level()->game();
        for (const GruntInfo& i : g.grunts())
            if (i.team == 0) g.set_tile(i.tile, 157);
    }
    void frames(int ms) {
        run_frames({s, clock}, nullptr, ms, [] { return false; });
    }
    bool to_dialog() {
        run_frames({s, clock}, nullptr, 15000, [&] { return s.level()->lost_dialog(); });
        return s.level() && s.level()->lost_dialog();
    }
    void script(const std::string& steps) {
        ScriptPlayer player(parse_script("t=" + num(clock + 50) + ":" + steps));
        run_frames({s, clock}, &player, 600, [] { return false; });
    }
    void press(int code) {
        SessionInput in;
        in.keys = {code};
        in.restart = code == 'R';
        in.checkpoint = code == key::F9;
        s.update(20, in);
        s.update(20, SessionInput());
    }
    bool restarted() {
        return s.levels_started() == 2 && s.level() && s.level()->path() == "AREA1/WORLDZ/LEVEL1.WWD" &&
               !s.level()->lost_dialog() && s.level()->game().state() == GameState::Running &&
               s.level()->game().time_ms() < 1000;
    }
    bool in_menu() { return s.mode() == Session::Mode::Frontend && s.frontend().state() == Frontend::State::Menu; }

    const GameData data;
    RecordingSink sink;
    Session s;
    int32_t clock = 0;
};
}  // namespace

// The original stays in the level: the king dies, one second later the dialog stands over the game.
GRUNTZ_TEST_DATA(integration_lost_dialog) {
    LostLevel t(game_dir);
    LevelPlay& level = *t.s.level();
    level.set_bar_pos(SideBar::Pos::Hidden);
    run_frames({t.s, t.clock}, nullptr, 10000, [&] { return level.state() == GameState::Lost; });
    check(level.game().lost_reason() == LostReason::NoGruntz && level.game().lost_dialog_delay() == 5460,
          "both gruntz drowned: lost all gruntz, the king takes 4460 ms and the dialog 1000 more");
    t.frames(5000);
    check(t.s.level() && !level.lost_dialog(), "no dialog while the king dies");
    check(t.to_dialog(), "then the dialog, still in the level");
    check(level.side_bar()->pos() == SideBar::Pos::Right && level.side_bar()->tab() == SideBar::Tab::Game,
          "the folded side bar is back on the Game page");
    const uint32_t stopped = level.game().time_ms();
    t.script("esc; +100:click 560 225; +100:click 100 100");
    check(level.lost_dialog() && !level.quit_dialog() && !t.s.paused() && level.game().time_ms() == stopped,
          "Esc and clicks beside the buttons do nothing, the game stands still");

    Surface screen(640, 480);
    t.s.draw(screen);
    if (const char* dir = std::getenv("GRUNTZ_SHOT_DIR")) screen.save_bmp(std::string(dir) + "/lost-dialog.bmp");
    const auto shows = [&](const std::string& picture, int frame, int x, int y) {
        SpriteCache sprites(t.data);
        const Sprite* p = sprites.frame("GAME/IMAGEZ/STATUSBAR/TABZ/" + picture, frame);
        if (!p) return false;
        for (int row = 0; row < p->height; ++row)
            for (int col = 0; col < p->width; ++col) {
                const size_t i = size_t(row) * size_t(p->width) + size_t(col);
                if (p->opaque[i] && (p->pixels[i] ^ screen.pixels()[(y + row) * 640 + x + col]) & 0xFFFFFF)
                    return false;
            }
        return true;
    };
    check(shows("DIALOG/MISSIONSTATUS", 2, 97, 190) && shows("DIALOG/REASON", 3, 115, 222) &&
              shows("DIALOG/REPLAYLEVEL", 1, 114, 262) && shows("DIALOG/QUITTOMAINMENU", 1, 239, 262) &&
              shows("GAMETAB/MISSIONSTATUS", 2, 480, 215),
          "Mission Failed!, Lost all Gruntz, Replay Level and Quit where the original puts them");
}

GRUNTZ_TEST_DATA(integration_lost_replay) {
    LostLevel t(game_dir);
    check(t.to_dialog(), "dialog");
    t.script("button REPLAY");
    check(t.restarted() && t.sink.played("GAME/SOUNDZ/TABHIGHLIGHT1"), "Replay Level: the same level from the start");
}

GRUNTZ_TEST_DATA(integration_lost_quit) {
    LostLevel t(game_dir);
    check(t.to_dialog(), "dialog");
    t.script("button QUIT");
    check(t.in_menu(), "Quit: menu, no booty screen");
    LostLevel u(game_dir);
    check(u.to_dialog(), "dialog");
    playthrough::CampaignPlayer(u.s).leave_level();
    check(u.in_menu(), "the autopilot finds the way out as well");
}

GRUNTZ_TEST_DATA(integration_lost_keys) {
    {
        LostLevel t(game_dir);
        check(t.to_dialog(), "dialog");
        t.press('R');
        check(t.restarted(), "R in the dialog: the level again");
        t.drown();
        run_frames({t.s, t.clock}, nullptr, 20000, [&] { return t.s.level()->state() == GameState::Lost; });
        t.press('R');
        check(t.s.levels_started() == 3 && t.s.level()->state() == GameState::Running, "R before the dialog as well");
    }
    LostLevel t(game_dir);
    check(t.to_dialog(), "dialog");
    t.press('Q');
    check(t.in_menu(), "Q: menu");
}

GRUNTZ_TEST_DATA(integration_lost_checkpoint) {
    LostLevel t(game_dir);
    LevelPlay& level = *t.s.level();
    level.save_checkpoint();
    const uint32_t saved = level.game().time_ms();
    run_frames({t.s, t.clock}, nullptr, 10000, [&] { return level.state() == GameState::Lost; });
    t.press(key::F9);
    check(level.state() == GameState::Running && level.game().time_ms() < saved + 100, "F9 before the dialog");
    check(t.to_dialog(), "lost again: the full delay and the dialog");
    t.press(key::F9);
    check(!level.lost_dialog() && level.state() == GameState::Running && level.game().time_ms() < saved + 100,
          "F9 in the dialog: back at the checkpoint");
}

// Battlez: the choice is Statz alone, the keys of Questz do nothing.
GRUNTZ_TEST_DATA(integration_lost_battlez) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.set_side_bar(true);
    s.start_level("GAME/BATTLEZ/RUMBLE IN THE ROCKZ.WWD");
    int32_t clock = 0;
    run_frames({s, clock}, nullptr, 200, [] { return false; });
    check(s.level() && s.level()->game().is_battle(), "Battlez map runs");
    if (!s.level()) return;
    Game& g = s.level()->game();
    TilePos fort;
    for (const WwdObject& o : s.level()->level().main_plane().objects)
        if (o.logic == "ExitTrigger" && o.smarts == 0) fort = tile_at(o.x, o.y);
    int32_t raider = 0;
    for (const GruntInfo& i : g.grunts())
        if (i.team == 1 && i.alive) raider = i.id;
    g.place_grunt(raider, TilePos{fort.x + 1, fort.y + 1}, kArrive);
    run_frames({s, clock}, nullptr, 15000, [&] { return s.level()->lost_dialog(); });
    check(s.level()->lost_dialog() && g.lost_reason() == LostReason::FortTaken,
          "fort lost: dialog, Fortress overtaken");
    Surface screen(640, 480);
    s.draw(screen);
    if (const char* dir = std::getenv("GRUNTZ_SHOT_DIR")) screen.save_bmp(std::string(dir) + "/lost-battlez.bmp");
    int x = 0, y = 0;
    check(!s.level()->lost_dialog_button("REPLAY", x, y) && !s.level()->lost_dialog_button("QUIT", x, y),
          "neither Replay Level nor Quit");
    SessionInput keys;
    keys.keys = {'Q', 'S'};
    s.update(20, keys);
    check(s.level() && s.level()->lost_dialog(), "Q and S do nothing");
    ScriptPlayer statz(parse_script("t=" + num(clock + 50) + ":button STATZ"));
    run_frames({s, clock}, &statz, 600, [] { return false; });
    check(s.frontend().state() == Frontend::State::Booty && s.last_booty().battle, "Statz: the statistics");
}

GRUNTZ_TEST_DATA(integration_lost_booty) {
    LostLevel t(game_dir);
    const GameData& data = t.data;
    const RecordingSink& sink = t.sink;
    Session& s = t.s;
    int32_t& clock = t.clock;
    check(t.to_dialog(), "dialog");
    t.press('S');
    check(s.mode() == Session::Mode::Frontend && s.frontend().state() == Frontend::State::Booty,
          "S in the dialog: booty screen");
    const BootyStats& b = s.last_booty();
    check(b.deaths == 2 && b.coins == 0 && b.coins_total == 3 && b.level_path == "AREA1/WORLDZ/LEVEL1.WWD",
          "Booty: 2 Tode, 0 von 3 Münzen");
    ScriptPlayer click(parse_script("t=" + num(clock + 3000) + ":click 320 240"));
    run_frames({s, clock}, &click, 3500, [&] { return s.frontend().state() == Frontend::State::Menu; });
    bool booty_music = false;
    for (const auto& m : sink.musics)
        if (m.second == "STATEZ/BOOTY/SOUNDZ/LOOP.WAV") booty_music = true;
    check(booty_music && sink.played("STATEZ/BOOTY/SOUNDZ/FANFARE"), "Booty: Fanfare und Schleife");
    check(s.frontend().state() == Frontend::State::Menu && s.frontend().page() == Frontend::Page::Area,
          "Klick auf dem Bootybildschirm: zurück zur Levelwahl");
    check(find_level_path(data, "AREA1/WORLDZ/LEVEL2") == "AREA1/WORLDZ/LEVEL2.WWD",
          "Levelpfad ohne Endung wird ergänzt");
    bool thrown = false;
    try {
        find_level_path(data, "99");
    } catch (const std::runtime_error&) {
        thrown = true;
    }
    check(thrown, "Level 99 gibt es nicht");
}
