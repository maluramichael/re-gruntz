// Maus und Befehle wie in der Spielhilfe (Karte 3454): Linksklick und Mauszeiger über Game::can_act, Spielzeug an
// Gegner, Zauberstab, Grunt aus dem Ofen, Schredder und Reichweitenlinie.
#include <cstdlib>
#include <string>
#include <vector>

#include "check.h"
#include "flow/level_play.h"
#include "flow/save_game.h"
#include "flow/side_bar.h"
#include "gfx/surface.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

const char kHand[] = "GAME/IMAGEZ/CURSORZ/POINTER";
const std::string kCursor = "GAME/IMAGEZ/CURSORZ/";
constexpr bool kSideBar = true;  // Seitenleiste wie im echten Spiel

// Level 1 mit dem ersten eigenen Grunt auf freiem Feld: 9 x 5 Kacheln um ihn tragen seine Bodenkachel.
struct Field {
    GameData data;
    LevelPlay lp;
    int32_t id = 0;
    TilePos at;
    int32_t plain = 0;

    explicit Field(const std::string& dir)
        : data(dir), lp(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr, kSideBar) {
        wait(4000);
        for (const GruntInfo& g : lp.game().grunts())
            if (g.team == 0 && !id) id = g.id;
        at = info().tile;
        plain = lp.game().tile(at);
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 6; ++dx) lp.game().set_tile(TilePos{at.x + dx, at.y + dy}, plain);
        lp.set_camera(tile_center(at.x) - 160, tile_center(at.y) - 240);
        select_one();
    }
    GruntInfo info() {
        GruntInfo g;
        lp.game().grunt(id, g);
        return g;
    }
    void wait(int ms) {
        const LevelInput idle;
        for (int t = 0; t < ms; t += 20) {
            lp.close_overlay();
            lp.update(20, idle);
        }
    }
    void settle() {
        for (int i = 0; i < 400 && info().busy; ++i) wait(20);
    }
    void select_one() {
        lp.game().clear_selection();
        lp.game().select(id);
    }
    // Grunt zurück an den Ausgangsplatz, mit Werkzeug und allein gewählt.
    void reset(const std::string& tool) {
        select_one();
        lp.game().stop_selection();
        settle();
        lp.game().place_grunt(id, at);
        lp.game().give_tool(id, tool);
        lp.game().set_health(id, 20);
        wait(40);
    }
    TilePos right(int dx, int dy = 0) const { return TilePos{at.x + dx, at.y + dy}; }
    LevelInput over(TilePos t) const {
        LevelInput in;
        lp.tile_screen(t.x, t.y, in.pointer.x, in.pointer.y);
        return in;
    }
    void hover(TilePos t) { lp.update(20, over(t)); }
    void click(TilePos t, bool right_button = false) {
        LevelInput in = over(t);
        lp.update(20, in);
        (right_button ? in.pointer.right : in.pointer.left) = true;
        lp.update(20, in);
        in.pointer.left = in.pointer.right = false;
        lp.update(20, in);
    }
    void right_click(TilePos t) {
        LevelInput in = over(t);
        lp.update(20, in);
        in.pointer.right = true;
        lp.update(20, in);
        in.pointer.right = false;
        lp.update(20, in);
    }
    GameCommand::Kind last() { return lp.game().commands().back().kind; }
    size_t count() { return lp.game().commands().size(); }
};

}  // namespace

// Interface | Linksklick (B1): ohne Werkzeugsymbol läuft der Grunt, auch mit Bombe, Zeitbombe, Fernwaffe oder Stab;
// mit Symbol benutzt er das Werkzeug.
GRUNTZ_TEST_DATA(mouse_left_click_walks) {
    Field f(game_dir);
    for (const char* tool : {"", "BOMB", "TIMEBOMB", "NERFGUN", "WAND", "SPY", "GAUNTLETZ"}) {
        f.reset(tool);
        f.click(f.right(2));
        const std::string name = *tool ? tool : "ohne Werkzeug";
        check(f.last() == GameCommand::Kind::Move, name + ": Klick auf Boden ist ein Laufbefehl");
        f.settle();
        f.wait(1500);
        check(f.info().alive && f.info().tile == f.right(2) && f.info().health == 20,
              name + ": Grunt steht heil auf der Zielkachel");
    }
    f.reset("GAUNTLETZ");
    f.lp.game().set_tile(f.right(3), f.lp.game().rules().first_tile_of("ROCK"));
    f.wait(40);
    f.click(f.right(3));
    check(f.last() == GameCommand::Kind::Use, "Gauntletz auf Fels: Werkzeugbefehl");
    f.settle();
    f.wait(4000);
    check(!(f.lp.game().traits(f.right(3)) & kTraitBreak), "Fels ist zerschlagen");
    // Zwei gewählte Gruntz: die Hand, also laufen.
    f.reset("SHOVEL");
    f.lp.game().set_tile(f.right(3, 1), f.lp.game().rules().first_tile_of("FHOLE"));
    f.lp.game().select_rect(0, 0, f.lp.view().width(), f.lp.view().height());
    check(f.lp.game().selection().size() == 2, "beide Gruntz gewählt");
    f.hover(f.right(3, 1));
    check(f.lp.cursor_set() == kHand, "zu zweit: Hand über dem Erdhügel");
    f.click(f.right(3, 1));
    check(f.last() == GameCommand::Kind::Move, "zu zweit: Laufbefehl");
}

// Interface | Karte 3757 (Hilfetexte 33061, 33063): Linksklick mit der Schaufel auf ein offenes Loch füllt es, der
// Grunt stirbt nicht; erst der Rechtsklick lässt ihn hineinlaufen.
GRUNTZ_TEST_DATA(mouse_shovel_left_click_fills_hole) {
    Field f(game_dir);
    const TilePos hole = f.right(3, 1);
    const int32_t open = f.lp.game().rules().first_tile_of("HOLE");
    f.reset("SHOVEL");
    f.lp.game().set_tile(hole, open);
    f.hover(hole);
    check(f.lp.cursor_set() == kCursor + "SHOVELZ" && f.lp.cursor_animates(), "über dem Loch: bewegte Schaufel");
    f.click(hole);
    check(f.last() == GameCommand::Kind::Use, "Linksklick mit Schaufel auf das Loch: Werkzeugbefehl");
    f.settle();
    f.wait(5000);
    check(f.info().alive && f.info().health == 20, "Grunt lebt und ist heil");
    check(f.lp.game().tile(hole) != open && !(f.lp.game().traits(hole) & kTraitHole), "das Loch ist gefüllt");

    f.reset("SHOVEL");
    f.lp.game().set_tile(hole, open);
    f.right_click(hole);
    check(f.last() == GameCommand::Kind::Move, "Rechtsklick auf das Loch: Laufbefehl");
    f.settle();
    f.wait(3000);
    GruntInfo after;
    check(!f.lp.game().grunt(f.id, after) || !after.alive || after.health < 20,
          "Rechtsklick: der Grunt läuft ins Loch (wie im Original)");
}

// Karte 3757: Hat der Grunt nach dem ersten Loch noch keine Ausdauer, wartet er neben dem zweiten, statt
// hineinzulaufen.
GRUNTZ_TEST_DATA(mouse_shovel_waits_for_stamina) {
    Field f(game_dir);
    const int32_t open = f.lp.game().rules().first_tile_of("HOLE");
    const TilePos first = f.right(1), second = f.right(1, 1);
    f.reset("SHOVEL");
    f.lp.game().set_tile(first, open);
    f.lp.game().set_tile(second, open);
    f.click(first);
    for (int i = 0; i < 400 && (f.lp.game().traits(first) & kTraitHole); ++i) f.wait(20);
    check(!(f.lp.game().traits(first) & kTraitHole), "erstes Loch gefüllt");
    check(f.info().stamina < 20, "danach ohne Ausdauer (" + std::to_string(f.info().stamina) + ")");
    f.click(second);
    check(f.last() == GameCommand::Kind::Use, "zweiter Linksklick: Werkzeugbefehl");
    f.wait(12000);
    check(f.info().alive && f.info().health == 20, "Grunt lebt und ist heil");
    check(!(f.lp.game().traits(second) & kTraitHole), "zweites Loch gefüllt");
}

namespace {

// Training 2 mit Seitenleiste, bedient wie von einem Spieler: nur Mausklicks auf Kacheln.
struct Training2 {
    LevelPlay lp;
    const LevelInput idle;
    int32_t id = 0;

    explicit Training2(const GameData& data) : lp(data, "AREA1/WORLDZ/TRAINING2.WWD", 640, 480, nullptr, kSideBar) {
        run(8000, idle);
        for (const GruntInfo& g : lp.game().grunts())
            if (g.team == 0 && !id) id = g.id;
    }
    void run(int ms, const LevelInput& in) {
        for (int t = 0; t < ms; t += 20) {
            lp.close_overlay();  // Hilfetexte halten das Spiel an und fangen den Klick
            lp.update(20, in);
        }
    }
    LevelInput over(TilePos t) const {
        LevelInput in;
        lp.tile_screen(t.x, t.y, in.pointer.x, in.pointer.y);
        return in;
    }
    void left_click(TilePos t) {
        LevelInput in = over(t);
        run(20, in);
        in.pointer.left = true;
        run(20, in);
        in.pointer.left = false;
        run(20, in);
    }
    void right_click(TilePos t) {
        LevelInput in = over(t);
        run(20, in);
        in.pointer.right = true;
        run(20, in);
        in.pointer.right = false;
        run(20, in);
    }
    GruntInfo info() {
        GruntInfo g;
        lp.game().grunt(id, g);
        return g;
    }
    // Grunt auf die freie Kachel über dem Schaufelbild, allein gewählt, Bild darauf.
    void start_next_to(TilePos shovel) {
        lp.game().place_grunt(id, TilePos{shovel.x, shovel.y - 1});
        lp.game().clear_selection();
        lp.game().select(id);
        lp.set_camera(tile_center(shovel.x) - 160, tile_center(shovel.y) - 240);
    }
    // Läuft, bis der Grunt die Schaufel hat (und, wenn gewünscht, mit dem Aufheben fertig ist).
    void wait_for_tool(bool finish_pickup) {
        for (int t = 0; t < 6000; t += 20) {
            run(20, idle);
            const GruntInfo g = info();
            if (g.tool == "SHOVEL" && (!finish_pickup || !g.busy)) break;
        }
    }
};

}  // namespace

// Dasselbe an den echten Löchern von Training 2 (Karte 3757), wie ein Spieler: Schaufel mit Rechtsklick holen (sie
// liegt bei (24,16)), dann mit Linksklick auf das Loch, entweder nach dem Aufheben oder schon währenddessen.
GRUNTZ_TEST_DATA(mouse_shovel_training2_holes) {
    const GameData data(game_dir);
    const TilePos shovel{24, 16};
    for (const bool during_pickup : {false, true})
        for (const TilePos hole : {TilePos{23, 17}, TilePos{27, 12}, TilePos{24, 17}}) {
            Training2 t(data);
            const std::string name = std::string(during_pickup ? "beim Aufheben, " : "danach, ") + "Loch (" +
                                     std::to_string(hole.x) + "," + std::to_string(hole.y) + ")";
            t.start_next_to(shovel);
            t.right_click(shovel);
            t.wait_for_tool(!during_pickup);
            check(t.info().alive && t.info().tool == "SHOVEL" && t.info().busy == during_pickup,
                  name + ": Schaufel in der Hand");
            check(bool(t.lp.game().traits(hole) & kTraitHole), name + " ist ein offenes Loch");
            t.run(20, t.over(hole));
            check(t.lp.cursor_set() == kCursor + "SHOVELZ", name + ": Schaufelzeiger statt Hand");
            const size_t before = t.lp.game().commands().size();
            t.left_click(hole);
            check(t.lp.game().commands().size() == before + 1 &&
                      t.lp.game().commands().back().kind == GameCommand::Kind::Use,
                  name + ": Linksklick ist genau ein Werkzeugbefehl");
            t.run(9000, t.idle);
            check(t.info().alive && !(t.lp.game().traits(hole) & kTraitHole), name + ": Loch gefüllt, Grunt lebt");
        }
}

// Interface | Mauszeiger (B2): Hand, wenn dort nichts Besonderes geht; bewegtes Werkzeugsymbol, wo es geht; nach der
// Vormerkung steht das Symbol auf unbrauchbaren Kacheln still, und der Klick tut dort nichts.
GRUNTZ_TEST_DATA(mouse_dynamic_pointer) {
    Field f(game_dir);
    const TilePos mound = f.right(3, 1), ground = f.right(2);
    f.reset("SHOVEL");
    f.lp.game().set_tile(mound, f.lp.game().rules().first_tile_of("FHOLE"));
    f.hover(ground);
    check(f.lp.cursor_set() == kHand && !f.lp.cursor_animates(), "Schaufel über Boden: Hand");
    f.hover(mound);
    check(f.lp.cursor_set() == kCursor + "SHOVELZ" && f.lp.cursor_animates(), "über dem Erdhügel: bewegte Schaufel");
    f.hover(f.at);
    check(f.lp.cursor_set() == kHand, "über dem eigenen Grunt: Hand");
    LevelInput bar;
    bar.pointer.x = 600;
    bar.pointer.y = 300;
    f.lp.update(20, bar);
    check(f.lp.cursor_set() == kHand, "über der Seitenleiste: Hand");
    f.lp.game().clear_selection();
    f.hover(mound);
    check(f.lp.cursor_set() == kHand, "ohne Auswahl: Hand");

    f.select_one();
    LevelInput t = f.over(ground);
    t.tool_key = true;
    f.lp.update(20, t);
    check(f.lp.armed() == LevelPlay::Armed::Tool && f.lp.cursor_set() == kCursor + "SHOVELZ" && !f.lp.cursor_animates(),
          "T über Boden: Schaufel, steht still");
    const size_t before = f.count();
    f.click(ground);
    check(f.count() == before && f.lp.armed() == LevelPlay::Armed::Tool, "Klick dort: kein Befehl, bleibt vorgemerkt");
    f.hover(mound);
    check(f.lp.cursor_animates(), "über dem Erdhügel: bewegt sich");
    f.click(mound);
    check(f.last() == GameCommand::Kind::Use && f.lp.armed() == LevelPlay::Armed::None, "Klick dort: Werkzeugbefehl");

    // Bombe: das Symbol gibt es auf Boden nur nach der Vormerkung.
    f.reset("BOMB");
    f.hover(ground);
    check(f.lp.cursor_set() == kHand, "Bombe über Boden: Hand");
    t = f.over(ground);
    t.tool_key = true;
    f.lp.update(20, t);
    check(f.lp.cursor_set() == kCursor + "BOMBZ" && f.lp.cursor_animates(), "vorgemerkt: bewegte Bombe");
    f.click(ground);
    check(f.last() == GameCommand::Kind::Use, "Klick: dorthin rennen und sprengen");
}

// Interface | Weapon Range Line (B21): bei vorgemerkter Fernwaffe eine Linie zum Zeiger, rot in Reichweite, sonst grau.
GRUNTZ_TEST_DATA(mouse_range_line) {
    Field f(game_dir);
    f.reset("ROCK");  // Reichweite 4
    check(f.lp.game().tool_range(f.id) == 4, "Reichweite des Steins");
    auto mid_color = [&](TilePos t) {
        const LevelInput in = f.over(t);
        f.lp.update(20, in);
        Surface s(640, 480);
        f.lp.draw(s);
        int gx = 0, gy = 0;
        f.lp.tile_screen(f.at.x, f.at.y, gx, gy);
        return s.pixels()[size_t((gy + in.pointer.y) / 2) * 640 + size_t((gx + in.pointer.x) / 2)] & 0xFFFFFF;
    };
    const uint32_t red = 0xFF0000, grey = 0x484848;
    check(mid_color(f.right(3)) != red, "ohne Vormerkung keine Linie");
    LevelInput t = f.over(f.right(3));
    t.tool_key = true;
    f.lp.update(20, t);
    check(mid_color(f.right(3)) == red && f.lp.cursor_animates(), "3 Kacheln: rote Linie");
    check(mid_color(f.right(6)) == grey && !f.lp.cursor_animates(), "6 Kacheln: dunkelgraue Linie");
}

// Tools | Spielzeug an den Gegner (B11): auch ein Grunt mit Fernwaffe oder Bombe geht hin und gibt es ihm.
GRUNTZ_TEST_DATA(mouse_toy_beats_weapon) {
    for (const char* tool : {"ROCK", "BOMB"}) {
        Mini m(game_dir, 16, 8);
        m.grunt(2, 4);
        m.grunt(5, 4, "", 1);
        m.start();
        const int32_t me = m.ready(2, 4), foe = m.game.grunt_at(TilePos{5, 4});
        m.game.give_tool(me, tool);
        m.game.give_toy(me, "BEACHBALL");
        m.game.select(me);
        check(m.game.can_act(me, TilePos{5, 4}, Game::Aim::Toy), "Gegner ist ein Ziel für das Spielzeug");
        m.game.command_toy(tile_center(5), tile_center(4));
        const long long t = m.run_until(5000, [&] { return m.info(foe).action == GruntAction::Play; });
        check(t >= 0 && m.info(me).alive && m.info(me).toy.empty() && m.info(foe).health == 20,
              std::string(tool) + ": Gegner spielt, niemand ist verletzt (" + num(t) + ")");
    }
}

// Tools | Zauberstab (B12): Befehl ohne Ziel, zaubert am Standort, steht im Spielstand; der Stab greift nicht an.
GRUNTZ_TEST_DATA(mouse_wand_casts_from_action_optionz) {
    auto build = [&](Mini& m) {
        m.grunt(2, 4);
        m.icon(3, 4, "GAME_INGAMEICONZ_TOOLZ_WAND");
        m.objects().back().face_dir = 1;  // Frost
        m.grunt(6, 4, "", 1);
        m.start();
    };
    Mini m(game_dir, 16, 8);
    build(m);
    const int32_t foe = m.game.grunt_at(TilePos{6, 4}), g = m.ready(2, 4);
    m.walk(g, 3, 4);
    check(!m.game.can_act(g, TilePos{4, 4}, Game::Aim::Pointer) && !m.game.can_act(g, TilePos{6, 4}, Game::Aim::Tool),
          "mit dem Stab gibt es kein Mausziel");
    m.game.select(g);
    check(m.game.command_cast(), "Zauberbefehl angenommen");
    const long long t = m.run_until(3000, [&] { return m.info(foe).action == GruntAction::Death; });
    check(t >= 1110 && t <= 1130, "Frost nach 1120 ms (" + num(t) + ")");
    m.run(2000);
    check(m.info(g).health == 15 && m.info(g).tile == (TilePos{3, 4}), "am Standort gezaubert, 5 Lebenspunkte");

    // Nachgespielt (über die Spielstand-Datei) ergibt sich dasselbe.
    SaveGame save, loaded;
    save.level_path = "X";
    save.time_ms = m.game.time_ms();
    save.commands = m.game.commands();
    const char* const file = "test_mouse.sav";
    check(write_save_game(file, save) && read_save_game(file, loaded), "Spielstand geschrieben und gelesen");
    std::remove(file);
    Mini r(game_dir, 16, 8);
    build(r);
    for (const GameCommand& c : loaded.commands) {
        r.game.tick(c.time_ms - r.game.time_ms());
        r.game.apply(c);
    }
    r.game.tick(loaded.time_ms - r.game.time_ms());
    check(r.info(g).health == 15 && r.info(g).tile == (TilePos{3, 4}) && r.info(foe).action == m.info(foe).action,
          "nachgespielt: gleicher Zustand");

    // Rechtsklick auf einen Gegner: nur hingehen, nicht zuschlagen.
    Mini a(game_dir, 16, 8);
    a.grunt(2, 4, "WAND");
    a.grunt(6, 4, "", 1);
    a.start();
    const int32_t me = a.ready(2, 4);
    a.order(me, 6, 4);
    bool swung = false;
    a.run_until(5000, [&] {
        swung |= a.info(me).action == GruntAction::Attack;
        return swung;
    });
    check(!swung && std::abs(a.info(me).tile.x - 6) <= 1 && std::abs(a.info(me).tile.y - 4) <= 1,
          "Zauberstab: steht neben dem Gegner und schlägt nicht");

    // Über die Oberfläche: Klick auf das Symbol der Action Optionz zaubert, T ebenso.
    Field f(game_dir);
    f.reset("WAND");
    f.click(f.at, true);
    check(f.lp.action_grunt() == f.id, "Action Optionz offen");
    int bx = 0, by = 0;
    f.lp.action_box(bx, by);
    LevelInput chip;
    chip.pointer.x = bx + 12 + 12;
    chip.pointer.y = by + 14 + 12;
    f.lp.update(20, chip);
    chip.pointer.left = true;
    f.lp.update(20, chip);
    chip.pointer.left = false;
    f.lp.update(20, chip);
    check(f.last() == GameCommand::Kind::Cast && f.lp.armed() == LevelPlay::Armed::None, "Klick aufs Symbol zaubert");
    f.wait(8000);
    LevelInput key;
    key.tool_key = true;
    const size_t before = f.count();
    f.lp.update(20, key);
    check(f.count() == before + 1 && f.last() == GameCommand::Kind::Cast, "T zaubert ebenfalls");
}

// Interface | Grunt aus dem Ofen (B3) und Schredder (B22) mit der Maus, auf einer Battlez-Karte (Brunnen und Maschine
// füllen sich von selbst).
GRUNTZ_TEST_DATA(mouse_oven_and_shredder) {
    const GameData data(game_dir);
    Game::BattleSetup setup;
    for (int i = 1; i < 4; ++i) setup.difficulty[i] = 0;
    LevelPlay lp(data, "GAME/BATTLEZ/TRAINING.WWD", 640, 480, nullptr, kWithBar, &setup);
    PointerInput p;
    // Ein Bild wie in der Session: erst die Leiste, dann das Level.
    auto frame = [&](int x, int y, bool left) {
        p.x = x;
        p.y = y;
        p.left = left;
        lp.bar_input(p);
        LevelInput in;
        in.pointer = p;
        lp.update(20, in);
    };
    auto wait_for = [&](bool oven, bool chip) {
        const LevelInput idle;
        for (int t = 0; t < 200000; t += 100) {
            bool slot = false;
            for (const std::string& s : lp.game().machine_slots()) slot |= !s.empty();
            if ((!oven || lp.game().cooked_grunts() > 0) && (!chip || slot)) break;
            lp.update(100, idle);
        }
        for (int t = 0; t < 1200; t += 100) lp.update(100, idle);  // Chip fällt auf seinen Platz
    };
    auto own = [&] {
        int n = 0;
        for (const GruntInfo& g : lp.game().grunts()) n += g.team == 0 && g.alive;
        return n;
    };

    wait_for(true, true);
    check(lp.game().cooked_grunts() > 0, "ein Grunt ist gebacken");
    TilePos pad{-1, -1};
    for (const WwdObject& o : lp.level().main_plane().objects)
        if (o.logic == "GruntCreationPoint" && pad.x < 0 && lp.game().creation_pad(tile_at(o.x, o.y)))
            pad = tile_at(o.x, o.y);
    check(pad.x >= 0, "eigener Erschaffungspunkt");
    if (pad.x < 0) return;
    // Den Grunt, der darauf steht, auf die nächste freie Kachel daneben setzen.
    auto free_pad = [&] {
        const int32_t id = lp.game().grunt_at(pad);
        const LevelInput idle;
        for (int t = 0; t < 5000 && id && lp.game().grunt_at(pad) == id; t += 100) {
            for (int dy = -6; dy <= 6 && lp.game().grunt_at(pad) == id; ++dy)
                for (int dx = -6; dx <= 6 && lp.game().grunt_at(pad) == id; ++dx) {
                    const TilePos q{pad.x + dx, pad.y + dy};
                    if (std::abs(dx) + std::abs(dy) > 2 && !lp.game().grunt_at(q) && !lp.game().creation_pad(q) &&
                        !(lp.game().traits(q) & (kTraitSolid | kTraitNogo | kTraitWater | kTraitDeath | kTraitHole)))
                        lp.game().place_grunt(id, q);
                }
            lp.update(100, idle);
        }
        lp.set_camera(tile_center(pad.x) - 240, tile_center(pad.y) - 240);
        return !lp.game().grunt_at(pad);
    };
    int px = 0, py = 0;
    auto aim = [&] { lp.tile_screen(pad.x, pad.y, px, py); };
    const int ox = 480 + 80 - 32;
    auto full_oven = [&] {
        lp.side_bar()->set_tab(SideBar::Tab::Gruntz);
        for (int i = 0; i < 4; ++i)
            if (lp.game().oven(i)) return i;
        return -1;
    };
    auto oven_y = [](int i) { return 240 - 7 + i * 54; };

    check(free_pad(), "Punkt frei geräumt");
    aim();
    int oven = full_oven(), cooked = lp.game().cooked_grunts(), before = own();
    frame(ox, oven_y(oven), false);
    frame(ox, oven_y(oven), true);
    check(lp.grabbed_baked(), "Druck auf den Ofen: Grunt am Zeiger");
    const size_t commands = lp.game().commands().size();
    frame(px + 96, py, true);
    frame(px + 96, py, false);
    check(!lp.grabbed_baked() && lp.game().cooked_grunts() == cooked && lp.game().commands().size() == commands,
          "daneben losgelassen: zurück in den Ofen, kein Befehl");
    frame(ox, oven_y(oven), true);
    frame(px, py, true);
    frame(px, py, false);
    check(own() == before + 1 && lp.game().grunt_at(pad) != 0 &&
              lp.game().commands().back().kind == GameCommand::Kind::DropGrunt &&
              lp.game().commands().back().c == oven + 1,
          "auf den Erschaffungspunkt gezogen: neuer Grunt, Befehl mit Ofennummer");

    // Zweiter Weg: Klick auf den Ofen, Klick auf den Punkt.
    wait_for(true, false);
    check(free_pad(), "Punkt wieder frei");
    aim();
    oven = full_oven();
    before = own();
    frame(ox, oven_y(oven), false);
    frame(ox, oven_y(oven), true);
    frame(ox, oven_y(oven), false);
    check(lp.grabbed_baked(), "Klick auf den Ofen: der Grunt bleibt am Zeiger");
    frame(px, py, false);
    frame(px, py, true);
    frame(px, py, false);
    check(!lp.grabbed_baked() && own() == before + 1, "Klick auf den Punkt setzt ihn ab");

    // Dritter Weg: Doppelklick auf den Punkt.
    wait_for(true, false);
    check(free_pad(), "Punkt wieder frei");
    aim();
    cooked = lp.game().cooked_grunts();
    frame(px, py, false);
    frame(px, py, true);
    frame(px, py, false);
    check(lp.game().cooked_grunts() == cooked && !lp.game().grunt_at(pad), "ein Klick allein setzt nichts ab");
    frame(px, py, true);
    frame(px, py, false);
    check(lp.game().cooked_grunts() == cooked - 1 && lp.game().grunt_at(pad) != 0, "Doppelklick setzt einen Grunt ab");

    // Schredder.
    wait_for(false, true);
    lp.side_bar()->set_tab(SideBar::Tab::Resource);
    int slot = -1;
    const std::vector<std::string> slots = lp.game().machine_slots();
    for (int i = int(slots.size()) - 1; i >= 0; --i)
        if (!slots[size_t(i)].empty()) slot = i;
    check(slot >= 0, "Gegenstand in der Maschine");
    if (slot < 0) return;
    const int cx = 480 + 80 - 39 + 42 * (slot / 4), cy = 240 + 188 - 34 * (slot % 4);
    frame(cx, cy, false);
    frame(cx, cy, true);
    check(lp.side_bar()->dragging() == slot, "Chip gegriffen");
    frame(560, 466, true);
    frame(560, 466, false);
    check(
        lp.game().machine_slots()[size_t(slot)].empty() && lp.game().commands().back().kind == GameCommand::Kind::Shred,
        "in den Schredder gezogen: weg, steht im Spielstand");
}
