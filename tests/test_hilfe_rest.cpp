// Restliche Abweichungen von der Spielhilfe (Karte 3456): je Punkt ein Fall.
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "anim/grunt_anim.h"
#include "anim/object_anim.h"
#include "check.h"
#include "flow/autopilot.h"
#include "flow/keys.h"
#include "flow/level_play.h"
#include "flow/session.h"
#include "flow/side_bar.h"
#include "flow/sound_sink.h"
#include "gfx/surface.h"
#include "mini_level.h"
#include "scene/grunt_view.h"
#include "scene/sprite_cache.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

GruntPose pose(Mini& m, int32_t id) {
    for (const GruntPose& p : m.game.poses())
        if (p.id == id) return p;
    return GruntPose();
}

// Zeichnet der Renderer an dieser Höhe über dem Grunt etwas?
bool drawn_at(Mini& m, const GruntPose& p, int dy) {
    SpriteCache sprites(m.data);
    GruntRenderer renderer(sprites);
    std::vector<DrawItem> out;
    int seq = 0;
    renderer.collect(p, 0, out, seq);
    return std::any_of(out.begin(), out.end(), [&](const DrawItem& d) { return d.y == p.y + dy; });
}

}  // namespace

// Interface "Toy Bar": beim Spielen ein Balken, der mit der Restzeit leerer wird.
GRUNTZ_TEST_DATA(hilfe_toy_bar) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    m.grunt(6, 4, "", 1);
    m.start();
    const int32_t me = m.ready(2, 4), foe = m.game.grunt_at(TilePos{6, 4});
    check(pose(m, foe).toy_time < 0 && !drawn_at(m, pose(m, foe), kGruntToyTimeOffsetY), "ohne Spielzeug kein Balken");
    m.game.give_toy(me, "BEACHBALL");
    m.game.select(me);
    m.game.command_toy(tile_center(6), tile_center(4));
    m.run_until(10000, [&] { return pose(m, foe).action == GruntAction::Play; });
    const int full = pose(m, foe).toy_time;
    check(full == 20 && drawn_at(m, pose(m, foe), kGruntToyTimeOffsetY), "voll gezeichnet (" + num(full) + ")");
    m.run(5000);
    const int later = pose(m, foe).toy_time;
    check(later >= 0 && later < full, "läuft ab (" + num(later) + ")");
    m.run_until(60000, [&] { return pose(m, foe).action != GruntAction::Play; });
    check(pose(m, foe).toy_time < 0, "nach dem Spielen kein Balken");
}

// Interface "Wingz Bar": nur während des Fliegens.
GRUNTZ_TEST_DATA(hilfe_wingz_bar) {
    Mini m(game_dir, 16, 10);
    for (int x = 4; x < 9; ++x)
        for (int y = 0; y < 10; ++y) m.set(x, y, "WATER");
    m.grunt(2, 4, "WINGZ");
    m.start();
    const int32_t me = m.ready(2, 4);
    check(pose(m, me).flight < 0 && !drawn_at(m, pose(m, me), kGruntFlightOffsetY), "am Boden kein Balken");
    m.order(me, 10, 4);
    const long long up = m.run_until(10000, [&] { return pose(m, me).flight >= 0; });
    check(up >= 0 && drawn_at(m, pose(m, me), kGruntFlightOffsetY), "über Wasser gezeichnet (" + num(up) + ")");
    m.run_until(20000, [&] { return m.idle(me); });
    check(m.info(me).alive && pose(m, me).flight < 0, "gelandet, kein Balken");
}

// Completing a Questz Level: Toolz, Toyz und Powerupz zählen, was eigene Gruntz finden; Survivorz die beim Sieg
// lebenden.
GRUNTZ_TEST_DATA(hilfe_quest_stats) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    m.grunt(2, 7);
    m.icon(3, 4, "GAME_INGAMEICONZ_TOOLZ_GAUNTLETZ");
    m.icon(4, 4, "GAME_INGAMEICONZ_TOYZ_BEACHBALLZ");
    m.icon(5, 4, "GAME_INGAMEICONZ_POWERUPZ_ROIDZ");
    m.add("ExitTrigger", 12, 4);
    m.start();
    const LevelTotals t = count_level_totals(m.level);
    check(t.tools == 1 && t.toys == 1 && t.powerups == 1, "one of each in the level");
    const int32_t me = m.ready(2, 4);
    for (int x = 3; x <= 5; ++x) m.walk(me, x, 4);
    const Game::QuestStats q = m.game.quest_stats();
    check(q.tools == 1 && q.toys == 1 && q.powerups == 1,
          "je eins gefunden (" + num(q.tools) + ", " + num(q.toys) + ", " + num(q.powerups) + ")");
    m.game.give_tool(me, "WARPSTONEZ1");
    m.game.place_grunt(me, TilePos{12, 5}, kArrive);
    m.run_until(20000, [&] { return m.game.state() == GameState::Won; });
    check(m.game.state() == GameState::Won && m.game.quest_stats().survivors == 2,
          "beide überleben (" + num(m.game.quest_stats().survivors) + ")");
}

// A megaphone counts as the tool it calls out, the warpstone not at all, a giant rock hides a toy (Gruntz.exe 1.01,
// 0x004d6600 and 0x00465d50).
GRUNTZ_TEST_DATA(hilfe_quest_stats_kinds) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4);
    WwdObject& phone = m.add("InGameIcon", 3, 4);
    phone.image_set = "GAME_INGAMEICONZ_MEGAPHONEZ";
    phone.points = pickup_index("SHOVEL");
    m.icon(4, 4, "GAME_INGAMEICONZ_TOOLZ_WARPSTONEZ1");
    m.add("GiantRock", 8, 8).powerup = pickup_index("BEACHBALL");
    m.start();
    const LevelTotals t = count_level_totals(m.level);
    check(t.tools == 1 && t.toys == 1 && t.powerups == 0,
          "in the level: one tool, one toy (" + num(t.tools) + ", " + num(t.toys) + ")");
    const int32_t me = m.ready(2, 4);
    m.walk(me, 3, 4);
    m.walk(me, 4, 4);
    check(m.game.quest_stats().tools == 1, "found: one tool (" + num(m.game.quest_stats().tools) + ")");
}

// Secretz: der geheime Schalter und der geheime Teleporter, nicht die WARP-Buchstaben.
GRUNTZ_TEST_DATA(hilfe_secretz) {
    Mini m(game_dir, 16, 10);
    m.set(4, 4, "SWITCH_SECRET");
    m.add("TileTriggerSwitch", 4, 4);
    WwdObject& t = m.add("TileSecretTrigger", 8, 8);
    t.move_rect.left = Mini::link(4, 4);
    t.smarts = 1;
    WwdObject& tele = m.add("SecretTeleporterTrigger", 6, 4);
    tele.score = 10;  // Eingang
    tele.points = 8;
    tele.powerup = 11;  // Ausgang
    tele.damage = 8;
    tele.speed_x = 12;  // Ziel
    tele.speed_y = 8;
    tele.speed = 5000;
    m.icon(5, 4, "GAME_INGAMEICONZ_SECRETW");
    m.grunt(2, 4);
    m.start();
    const int32_t me = m.ready(2, 4);
    check(m.game.quest_stats().secrets == 0 && m.game.quest_stats().secrets_total == 2, "0 von 2");
    m.walk(me, 4, 4);
    check(m.game.quest_stats().secrets == 1, "Schalter zählt");
    m.walk(me, 5, 4);
    check(m.game.quest_stats().secrets == 1 && m.game.secret_letters() == "W", "Buchstabe ist kein Secret");
    m.walk(me, 6, 4);
    check(m.game.quest_stats().secrets == 2, "Teleporter zählt");
}

// Die Questz-Level haben je einen geheimen Schalter, einen geheimen Teleporter und den Buchstaben ihrer Stufe.
GRUNTZ_TEST_DATA(hilfe_secretz_all_levels) {
    const GameData data(game_dir);
    std::string bad;
    for (int n = 1; n <= 32; ++n) {
        const LevelPlay play(data, find_level_path(data, std::to_string(n)), 640, 480, nullptr);
        const BootyStats b = play.booty();
        if (b.secrets_total != 2 || b.letters_total != 1)
            bad += " " + std::to_string(n) + "(" + num(b.secrets_total) + "," + num(b.letters_total) + ")";
    }
    check(bad.empty(), "je 2 Secretz und 1 Buchstabe" + bad);
}

// WARP Letterz: die Buchstaben bleiben über die vier Level eines Gebiets in progress.ini.
GRUNTZ_TEST_DATA(hilfe_warp_letters_saved) {
    const GameData data(game_dir);
    const std::string file = "warp_progress_test.ini";
    std::ofstream(file, std::ios::trunc) << "unlocked = 5\nwarp2 = 2\n";
    auto win = [&](Session& s, const std::string& level, const char* letter) {
        s.start_level(find_level_path(data, level));
        Game& game = s.level()->game();
        s.level()->update(100, LevelInput());
        for (int i = 0; i < 600; ++i) s.update(20, SessionInput());
        const int32_t id = first_own_grunt(game);
        GruntInfo info;
        game.grunt(id, info);
        bool got = false;
        for (int dx = -2; dx <= 2 && !got; ++dx)
            for (int dy = -2; dy <= 2 && !got; ++dy) {
                const TilePos p{info.tile.x + dx, info.tile.y + dy};
                if ((dx || dy) && !game.grunt_at(p) && game.drop_item(p, letter))
                    got = game.place_grunt(id, p, kArrive);
            }
        for (int i = 0; i < 100; ++i) s.update(20, SessionInput());
        const bool won = solve_level(*s.level()).won;
        s.update(20, SessionInput());
        return got && won;
    };
    {
        Session s(data, 640, 480, nullptr);
        s.set_progress_file(file);
        check(s.warp_letters(1) == "A", "aus der Datei gelesen (" + s.warp_letters(1) + ")");
        check(win(s, "1", "SECRETW"), "Level 1 mit Buchstabe gewonnen");
        check(s.warp_letters(1) == "WA" && s.last_booty().warp_letters == "WA" && s.last_booty().stage == 1,
              "Gebiet 1 hat W und A (" + s.warp_letters(1) + ")");
    }
    Session s(data, 640, 480, nullptr);
    s.set_progress_file(file);
    std::remove(file.c_str());
    check(s.warp_letters(1) == "WA" && s.warp_letters(2).empty() && s.frontend().unlocked() == 5,
          "gespeichert, Freischaltung bleibt");
}

// The numbers of the four levels of an area stay in progress.ini and are summed after its fourth stage; a file from
// before the statistics loads, a broken line counts nothing.
GRUNTZ_TEST_DATA(hilfe_area_statistics) {
    const GameData data(game_dir);
    const std::string file = "area_statistics_test.ini";
    auto load = [&](const std::string& text) {
        std::ofstream(file, std::ios::trunc) << text;
        auto s = std::make_unique<Session>(data, 640, 480, nullptr);
        s->set_progress_file(file);
        return s;
    };
    const std::string old = "unlocked = 5\nwarp2 = 2\n";
    check(!load(old)->area_statistics(1) && load(old)->warp_letters(1) == "A", "old file: no statistics, letter kept");
    const std::string first = "stats1 = 1000 2 1 3 4 1 1 0 2 5 6 1 2\nstats2 = 2000 3 0 1 1 0 2 1 1 7 7 2 2\n";
    check(!load(old + first)->area_statistics(1), "nothing before the fourth stage");
    const std::string all =
        old + first + "stats3 = 4000 1 5 2 2 1 1 3 3 1 9 0 2\nstats4 = 8000 4 2 6 8 2 3 1 1 2 2 1 2\n";
    const std::optional<BootyCounts> sum = load(all)->area_statistics(1);
    check(sum && sum->to_text() == "15000 10 8 12 15 4 7 5 7 15 24 4 8",
          "sums of four levels (" + (sum ? sum->to_text() : "none") + ")");
    const std::optional<BootyCounts> broken =
        load("stats3 = 5 x\nstats4 = 1 1 1 1 1 1 1 1 1 1 1 1 1\n")->area_statistics(1);
    check(broken && broken->time_ms == 1, "a broken line counts nothing");

    const std::unique_ptr<Session> s = load(all);
    s->start_level(find_level_path(data, "1"));
    const bool won = solve_level(*s->level()).won;
    s->update(20, SessionInput());
    std::ifstream in(file);
    const std::string saved((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    std::remove(file.c_str());
    const BootyStats& b = s->last_booty();
    BootyCounts expected;
    expected += b;
    for (const char* other :
         {"2000 3 0 1 1 0 2 1 1 7 7 2 2", "4000 1 5 2 2 1 1 3 3 1 9 0 2", "8000 4 2 6 8 2 3 1 1 2 2 1 2"})
        expected += *BootyCounts::from_text(other);
    check(won && b.won && b.world && b.world->to_text() == expected.to_text(),
          "a level of a finished area won again: its new numbers are in the sums");
    check(saved.find("stats1 = " + b.to_text() + "\n") != std::string::npos &&
              saved.find("stats2 = 2000 ") != std::string::npos,
          "a win replaces the numbers of its level, the others stay");
}

// Statz Page: wer stirbt, behält seine Zeile mit Totenkopf.
GRUNTZ_TEST_DATA(hilfe_statz_skull) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.grunt(2, 6);
    m.set(4, 2, "WATER");
    m.start();
    const int32_t a = m.ready(2, 2);
    SpriteCache sprites(m.data);
    SideBar bar(sprites);
    bar.set_tab(SideBar::Tab::Statz);
    bar.sync(m.game);
    int row = 0;
    while (row < SideBar::kStatzRows && bar.statz_grunt(row) != a) ++row;
    Surface before(640, 480), after(640, 480);
    bar.draw(before, 480, m.game, 0);
    m.game.place_grunt(a, TilePos{4, 2}, kArrive);
    m.run(5000);
    bar.draw(after, 480, m.game, 0);
    GruntInfo gone;
    check(!m.game.grunt(a, gone) && m.game.fallen(a), "ertrunken und abgeräumt");
    check(row < SideBar::kStatzRows && bar.statz_grunt(row) == a, "Zeile bleibt (" + num(row) + ")");
    int skull = 0, changed = 0;
    for (int y = 240 - 31 + row * 18 - 9; y < 240 - 31 + row * 18 + 9; ++y)
        for (int x = 480 + 80 - 39; x < 480 + 80 - 19; ++x) {
            const size_t i = size_t(y) * 640 + size_t(x);
            changed += before.pixels()[i] != after.pixels()[i];
            skull += after.pixels()[i] != before.pixels()[size_t(i + 640 * 18 * 5)];
        }
    check(changed > 20 && skull > 20, "Totenkopf statt Kopf, nicht leer (" + num(changed) + ", " + num(skull) + ")");
}

// Pressure Platez: die karierte Fahne geht hoch.
GRUNTZ_TEST_DATA(hilfe_checkpoint_flag_rises) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.set(4, 2, "SWITCH_CHECK");
    m.add("TileTriggerSwitch", 4, 2);
    m.add("CheckpointTrigger", 7, 5).move_rect.left = Mini::link(4, 2);
    m.start();
    const int32_t g = m.ready(2, 2);
    m.game.take_object_changes();
    m.walk(g, 4, 2);
    bool waving = false;
    for (const ObjectChange& c : m.game.take_object_changes())
        waving |= c.kind == ObjectChange::Kind::Added && c.ani == "GAME/ANIZ/CHECKPOINTFLAGSET.ANI" &&
                  c.x == tile_center(7) && c.y == tile_center(5);
    check(waving, "Fahne weht");
}

// Spellz: Stäbe und Rollen am Boden tragen die Farbe ihres Zaubers, auch freigelegte.
GRUNTZ_TEST_DATA(hilfe_spell_colors) {
    Mini m(game_dir);
    m.grunt(2, 2, "GAUNTLETZ");
    m.set(4, 2, "ROCK");
    WwdObject& covered = m.add("CoveredPowerup", 4, 2);
    covered.powerup = pickup_index("SCROLL");
    covered.face_dir = 3;
    m.start();
    const int32_t g = m.ready(2, 2);
    m.game.take_object_changes();
    m.walk(g, 4, 2, 20000, kUse);
    std::string color;
    for (const ObjectChange& c : m.game.take_object_changes())
        if (c.kind == ObjectChange::Kind::Added && c.item == "SCROLL") color = c.color;
    check(color == "ORANGE", "freigelegte Rolle: orange (" + color + ")");

    const WwdLevel level = WwdLevel::decode(m.data.load("AREA1/WORLDZ/LEVEL1.WWD"));
    WwdObject wand;
    wand.logic = "InGameIcon";
    wand.image_set = "GAME_INGAMEICONZ_TOOLZ_WANDZ";
    wand.face_dir = 6;
    const std::vector<ObjectVisual> v = describe_object(level, wand);
    check(!v.empty() && v.front().color == "RED", "Stab im Level: rot");
    SpriteCache sprites(m.data);
    for (const char* set : {"GAME/IMAGEZ/INGAMEICONZ/TOOLZ/WANDZ", "GAME/IMAGEZ/INGAMEICONZ/TOYZ/SCROLLZ"}) {
        const Sprite* plain = sprites.frame(set, 1);
        const Sprite* red = sprites.frame(set, 1, "RED");
        const Sprite* white = sprites.frame(set, 1, "WHITE");
        auto differ = [](const Sprite* a, const Sprite* b) {
            int n = 0;
            for (size_t i = 0; a && b && i < a->pixels.size() && i < b->pixels.size(); ++i)
                n += a->opaque[i] && a->pixels[i] != b->pixels[i];
            return n;
        };
        check(differ(red, plain) >= 20 && differ(white, red) >= 20,
              std::string("Farbe wirkt sichtbar: ") + set + " (" + num(differ(red, plain)) + " Pixel)");
    }
}

// Powerupz Invisibility: kaum zu sehen.
GRUNTZ_TEST_DATA(hilfe_ghost_faint) {
    Mini m(game_dir);
    m.grunt(2, 2);
    m.icon(3, 2, "GAME_INGAMEICONZ_POWERUPZ_GHOST");
    m.start();
    const int32_t g = m.ready(2, 2);
    SpriteCache sprites(m.data);
    GruntRenderer renderer(sprites);
    auto strongest = [&] {
        const Sprite* s = renderer.sprite(pose(m, g));
        int top = 0;
        if (s && s->alpha.empty())
            top = 255;
        else if (s)
            top = *std::max_element(s->alpha.begin(), s->alpha.end());
        return top;
    };
    check(strongest() == 255, "sichtbar ohne Powerup");
    m.walk(g, 3, 2);
    m.run(2000);
    const int faint = strongest();
    check(pose(m, g).ghost && faint > 0 && faint <= 51, "kaum zu sehen (" + num(faint) + " von 255)");
}

// Moviez: das Finale erst, wenn das Spiel durchgespielt ist.
GRUNTZ_TEST_DATA(hilfe_final_movie_locked) {
    const GameData data(game_dir);
    const std::string file = "final_progress_test.ini";
    std::remove(file.c_str());
    auto final_enabled = [](Session& s) {
        s.frontend().set_movies_available(true);
        s.jump_to("moviez");
        bool on = false;
        for (const Frontend::ButtonInfo& b : s.frontend().buttons())
            if (b.id == "FINAL") on = b.enabled;
        return on;
    };
    {
        Session s(data, 640, 480, nullptr);
        check(final_enabled(s), "ohne Spielstand (Prüflauf) frei");
        s.set_progress_file(file);
        check(!final_enabled(s), "neuer Spielstand: gesperrt");
        s.start_level(find_level_path(data, "32"));
        check(solve_level(*s.level()).won, "Level 32 gewonnen");
        s.update(20, SessionInput());
        check(final_enabled(s), "nach Level 32 frei");
    }
    Session s(data, 640, 480, nullptr);
    s.set_progress_file(file);
    std::remove(file.c_str());
    check(final_enabled(s), "bleibt frei");
}

// Menu Navigation: Pfeil hoch und runter, Enter.
GRUNTZ_TEST_DATA(hilfe_menu_arrow_keys) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    Frontend& f = s.frontend();
    auto tap = [&](int key, int mouse_x, int mouse_y) {
        SessionInput in;
        in.pointer.x = mouse_x;
        in.pointer.y = mouse_y;
        if (key) in.keys.push_back(key);
        s.update(16, in);
    };
    s.jump_to("main");
    tap(0, -1, -1);
    tap(key::Down, -1, -1);
    tap(key::Down, -1, -1);  // MULTIPLAYER
    tap(key::Down, -1, -1);
    tap(key::Enter, -1, -1);
    check(f.page() == Frontend::Page::Options, "dreimal runter, Enter: Optionz");
    s.jump_to("main");
    tap(0, -1, -1);
    tap(key::Up, -1, -1);
    tap(key::Enter, -1, -1);
    check(s.quit(), "von oben nach oben: Quit");

    Session t(data, 640, 480, nullptr);
    t.jump_to("single");
    int x = 0, y = 0;
    t.frontend().button_center("BACK", x, y);
    SessionInput in;
    in.pointer.x = x;
    in.pointer.y = y;
    t.update(16, in);  // Maus ruht auf BACK
    in.keys = {key::Down};
    t.update(16, in);  // weiter zum ersten Eintrag (Quick Start)
    in.keys = {key::Down};
    t.update(16, in);
    in.keys = {key::Enter};
    t.update(16, in);
    check(t.frontend().page() == Frontend::Page::Questz, "eine ruhende Maus nimmt die Wahl nicht zurück");
}

// Optionz "Voicez" und Strg+V: eigene Lautstärke für die Stimmen.
GRUNTZ_TEST_DATA(hilfe_voice_volume) {
    struct VoiceSink : SoundSink {
        float voice = -1, sound = -1;
        Handle play(const std::string&, float, float, bool) override { return 0; }
        void stop(Handle) override {}
        void set_volume(Handle, float) override {}
        void stop_all() override {}
        void music(const std::string&, const std::string&) override {}
        void set_levels(float v, float) override { sound = v; }
        void set_voice_level(float v) override { voice = v; }
    } sink;
    check(is_voice_path("VOICES/DEATHZ/HOLEA.WAV") && !is_voice_path("GAME/SOUNDZ/TREASURE"), "Stimmen am Pfad");
    const GameData data(game_dir);
    Session s(data, 640, 480, &sink);
    s.jump_to("options");
    ScriptStep step;
    step.kind = ScriptStep::Kind::Button;
    step.text = "VOICE-";
    SessionInput in;
    check(s.locate(step, in.pointer.x, in.pointer.y), "Knopf VOICE- auf der Optionsseite");
    s.update(16, in);
    in.pointer.left = true;
    s.update(16, in);
    in.pointer.left = false;
    s.update(16, in);
    check(s.frontend().options().voice == 90 && sink.voice > 0.89f && sink.voice < 0.91f && sink.sound == 1.0f,
          "Stimmen leiser, Geräusche nicht");
    s.start_level(find_level_path(data, "1"));
    SessionInput keys;
    s.update(16, keys);
    keys.ctrl = true;
    keys.keys = {'V'};
    s.update(16, keys);
    check(s.frontend().options().voice == 0 && sink.voice == 0.0f && sink.sound == 1.0f, "Strg+V: Stimmen aus");
    s.update(16, keys);
    check(s.frontend().options().voice == 90, "noch einmal: wieder da");
}

// Destruct Button: alle eigenen Gruntz sprengen sich, der König springt, das Level ist verloren. Der Befehl steht im
// Spielstand.
GRUNTZ_TEST_DATA(hilfe_destruct) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.set_side_bar(true);
    s.start_level(find_level_path(data, "1"));
    auto run = [&](int ms) {
        for (int t = 0; t < ms && s.level(); t += 20) s.update(20, SessionInput());
    };
    run(12000);
    ScriptStep step;
    step.kind = ScriptStep::Kind::Button;
    step.text = "DESTRUCT";
    SessionInput in;
    check(s.locate(step, in.pointer.x, in.pointer.y), "Knopf Destruct auf der Game-Seite");
    s.update(20, in);
    in.pointer.left = true;
    s.update(20, in);
    in.pointer.left = false;
    s.update(20, in);
    Game& game = s.level()->game();
    int alive = 0;
    for (const GruntInfo& g : game.grunts())
        if (g.team == 0 && g.alive) ++alive;
    check(alive == 0 && game.state() == GameState::Running, "Gruntz sprengen sich, der König springt noch");
    const SaveGame save = s.level()->save_state();
    check(!save.commands.empty() && save.commands.back().kind == GameCommand::Kind::Destruct, "Befehl aufgezeichnet");

    LevelPlay replay(data, save.level_path, 640, 480, nullptr);
    replay.restore_from(save);
    for (int i = 0; i < 300 && replay.state() == GameState::Running; ++i) replay.update(20, LevelInput());
    check(replay.state() == GameState::Lost, "nachgespielt: ebenso verloren");

    run(5000);
    check(!s.level() || s.level()->state() == GameState::Lost, "verloren");
    run(5000);
    check(s.level() && s.level()->lost_dialog(), "dialog of the defeat");
    SessionInput statz;
    statz.keys = {'S'};
    s.update(20, statz);
    check(!s.level() && s.last_booty().deaths > 0, "Bootybildschirm mit den Toden");
}

// Wingz: der Tornado ist zu sehen, fliegt zum Ziel und verschwindet beim Einschlag.
GRUNTZ_TEST_DATA(hilfe_tornado_drawn) {
    Mini m(game_dir, 16, 10);
    m.grunt(2, 4, "WINGZ");
    m.grunt(6, 4, "", 1);
    m.start();
    const int32_t me = m.ready(2, 4);
    m.game.take_object_changes();
    m.order(me, 6, 4, kUse);
    int32_t tornado = 0, moved_to = 0;
    bool gone = false, impact = false;
    SpriteCache sprites(m.data);
    bool loads = false;
    m.run_until(8000, [&] {
        for (const ObjectChange& c : m.game.take_object_changes()) {
            if (c.kind == ObjectChange::Kind::Added && c.image_set == "GRUNTZ/IMAGEZ/WINGZGRUNT/PROJECTILE/OBJECT") {
                tornado = c.item_id;
                const SpriteClip* clip = sprites.clip(c.image_set, c.ani, c.color);
                loads = clip && clip->complete();
            }
            if (tornado && c.item_id == tornado && c.kind == ObjectChange::Kind::Moved) moved_to = c.x;
            if (tornado && c.item_id == tornado && c.kind == ObjectChange::Kind::Removed) gone = true;
        }
        for (const GameEvent& e : m.game.take_events())
            impact |= e.animation == "GRUNTZ/ANIZ/WINGZGRUNT/PROJECTILEIMPACT";
        return gone;
    });
    check(tornado != 0 && loads, "Tornado erscheint mit ladbaren Bildern");
    check(moved_to > tile_center(3), "fliegt zum Ziel (" + num(moved_to) + ")");
    check(gone && impact, "beim Einschlag weg, mit Einschlagbild");
}

// Spyz: der Inhalt der ausspionierten Spielzeugkiste ist zu sehen und verschwindet mit ihr.
GRUNTZ_TEST_DATA(hilfe_spied_toybox_shows_toy) {
    Mini m(game_dir, 16, 10);
    m.grunt(5, 4, "GAUNTLETZ");
    m.grunt(7, 4, "SPY");
    m.set(6, 4, "ROCK");
    WwdObject& box = m.add("CoveredPowerup", 6, 4);
    box.powerup = pickup_index("TOYBOX");
    box.points = pickup_index("BEACHBALL");
    box.score = 1;  // Kiste des Gegners
    m.start();
    const int32_t smash = m.ready(5, 4), spy = m.ready(7, 4);
    m.walk(smash, 6, 4, 20000, kUse);
    m.walk(smash, 2, 4);
    m.game.take_object_changes();
    m.walk(spy, 6, 4, 20000, kUse);
    const std::string icon = "GAME/IMAGEZ/STATUSBAR/TABZ/STATZTAB/SMALLICONZ/FRAME";
    int32_t label = 0;
    std::string image;
    for (const ObjectChange& c : m.game.take_object_changes())
        if (c.kind == ObjectChange::Kind::Added && c.image_set.compare(0, icon.size(), icon) == 0) {
            label = c.item_id;
            image = c.image_set;
        }
    SpriteCache sprites(m.data);
    check(label != 0 && sprites.frame(image, 1), "Symbol über der Kiste (" + image + ")");
    m.walk(spy, 6, 4);
    bool gone = false;
    for (const ObjectChange& c : m.game.take_object_changes())
        gone |= c.kind == ObjectChange::Kind::Removed && c.item_id == label;
    check(gone && m.info(spy).toy == "BEACHBALL", "mit der Kiste weg (" + m.info(spy).toy + ")");
}

// Grunt Ovenz: fünf Öfen; der fünfte backt, wenn vier voll sind.
GRUNTZ_TEST_DATA(hilfe_five_ovens) {
    Mini m(game_dir, 40, 10);
    m.grunt(1, 4, "GOOBER");
    for (int i = 0; i < 20; ++i) m.add("GruntPuddle", 3 + i, 4);
    m.start();
    const int32_t me = m.ready(1, 4);
    for (int i = 0; i < 20; ++i) {
        m.run_until(10000, [&] { return m.info(me).stamina == 20 && m.idle(me); });
        m.walk(me, 3 + i, 4, 20000, kUse);
    }
    m.run(8000);
    check(m.game.cooked_grunts() == 5 && m.game.oven(4),
          "20 Pfützen, 5 Gruntz in den Öfen (" + num(m.game.cooked_grunts()) + ")");
}

// Grunt Ovenz: sind alle fünf Öfen voll, bleibt der Brunnen voll; sobald einer frei wird, kocht der nächste Grunt.
GRUNTZ_TEST_DATA(hilfe_full_well) {
    Mini m(game_dir, 40, 10);
    m.grunt(1, 4, "GOOBER");
    m.add("GruntCreationPoint", 10, 7);
    constexpr int kPuddles = 25;  // 20 für fünf Öfen, 4 für den vollen Brunnen, eine zu viel
    for (int i = 0; i < kPuddles; ++i) m.add("GruntPuddle", 3 + i, 4);
    m.start();
    const int32_t me = m.ready(1, 4);
    for (int i = 0; i < kPuddles; ++i) {
        m.run_until(10000, [&] { return m.info(me).stamina == 20 && m.idle(me); });
        m.walk(me, 3 + i, 4, 20000, kUse);
    }
    m.run(8000);
    check(m.game.cooked_grunts() == 5 && m.game.goo() == 4,
          "fünf volle Öfen, der Brunnen bleibt voll (" + num(m.game.cooked_grunts()) + ", " + num(m.game.goo()) + ")");
    check(m.game.drop_cooked_grunt(TilePos{10, 7}) != 0, "ein Grunt aus dem Ofen");
    check(m.game.cooked_grunts() == 4, "Ofen frei, der neue Grunt kocht noch");
    const long long t = m.run_until(7000, [&] { return m.game.cooked_grunts() == 5; });
    check(t >= 4990 && t <= 5020 && m.game.goo() == 0,
          "nach 5000 ms wieder fünf, der Brunnen ist leer (" + num(t) + ", " + num(m.game.goo()) + ")");
}

// Destruct: während der König springt, kommt kein neuer Grunt aus dem Ofen, und am Ende ist das Level verloren.
GRUNTZ_TEST_DATA(hilfe_destruct_blocks_ovens) {
    Mini m(game_dir, 16, 10);
    m.grunt(1, 4, "GOOBER");
    m.add("GruntCreationPoint", 10, 4);
    for (int i = 0; i < 4; ++i) m.add("GruntPuddle", 3 + i, 4);
    m.start();
    const int32_t me = m.ready(1, 4);
    for (int i = 0; i < 4; ++i) {
        m.run_until(10000, [&] { return m.info(me).stamina == 20 && m.idle(me); });
        m.walk(me, 3 + i, 4, 20000, kUse);
    }
    m.run(8000);
    check(m.game.cooked_grunts() == 1, "ein Grunt im Ofen");
    check(m.game.command_destruct(), "Destruct");
    check(m.game.drop_cooked_grunt(TilePos{10, 4}) == 0, "kein Nachschub während des Sprungs");
    m.run(6000);
    check(m.game.state() == GameState::Lost, "verloren");
}
