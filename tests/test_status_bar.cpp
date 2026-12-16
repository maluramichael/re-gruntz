// Karte 3512 (Spielhilfe "Side Tabz", "Side Tab Arrowz", "Statz Page", "Hot Keyz"): Side Tabz, Grunt-Kamera, Leiste
// nach links und rechts, Leiste einklappen. Bedient über die Session mit Maus und Tasten ohne Fenster.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "flow/keys.h"
#include "flow/level_play.h"
#include "flow/session.h"
#include "flow/side_bar.h"
#include "gfx/surface.h"
#include "mini_level.h"
#include "scene/sprite_cache.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

const char kLevel1[] = "AREA1/WORLDZ/LEVEL1.WWD";

void run(Session& s, int ms) {
    const SessionInput idle;
    for (int t = 0; t < ms; t += 20) s.update(20, idle);
}
void press_at(Session& s, int x, int y, bool right = false) {
    SessionInput in;
    in.pointer.x = x;
    in.pointer.y = y;
    s.update(20, in);
    (right ? in.pointer.right : in.pointer.left) = true;
    s.update(20, in);
    s.update(20, in);  // gehalten
    (right ? in.pointer.right : in.pointer.left) = false;
    s.update(20, in);
}
void key_press(Session& s, int k, bool ctrl = false) {
    SessionInput in;
    in.keys = {k};
    in.ctrl = ctrl;
    s.update(20, in);
}
// Mitte eines Knopfs der Leiste, wie ihn auch das Skript findet.
bool where(Session& s, const std::string& name, int& x, int& y) {
    ScriptStep step;
    step.kind = ScriptStep::Kind::Button;
    step.text = name;
    return s.locate(step, x, y);
}
void click(Session& s, const std::string& name, bool right = false) {
    int x = 0, y = 0;
    check(where(s, name, x, y), "Knopf " + name);
    press_at(s, x, y, right);
}
void double_click(Session& s, const std::string& name) {
    run(s, 600);  // nicht mit dem Klick davor zusammen
    click(s, name);
    click(s, name);
}
size_t commands(LevelPlay& lp) {
    return lp.game().commands().size();
}
bool selected_only(LevelPlay& lp, int32_t id) {
    const std::vector<int32_t> sel = lp.game().selection();
    return sel.size() == 1 && sel.front() == id;
}
GruntInfo info(LevelPlay& lp, int32_t id) {
    GruntInfo g;
    lp.game().grunt(id, g);
    return g;
}
// Steht der Grunt in der Mitte des Spielfelds (oder die Kamera am Levelrand)?
bool centered_on(LevelPlay& lp, int32_t id) {
    for (const GruntPose& p : lp.poses()) {
        if (p.id != id) continue;
        const WwdPlane& plane = lp.level().main_plane();
        const int ex = std::max(0, std::min(plane.tiles_x * 32 - lp.play_w(), p.x - lp.play_w() / 2));
        const int ey = std::max(0, std::min(plane.tiles_y * 32 - 480, p.y - 240));
        return std::abs(lp.cam_x() - ex) <= 2 && std::abs(lp.cam_y() - ey) <= 2;
    }
    return false;
}
Surface shot(Session& s) {
    Surface sh(640, 480);
    s.draw(sh);
    return sh;
}
std::array<int, 3> rgb_at(const Surface& s, int x, int y) {
    const uint32_t c = s.pixels()[size_t(y) * 640 + size_t(x)];
    return {int((c >> 16) & 255), int((c >> 8) & 255), int(c & 255)};
}
int differing(const Surface& a, const Surface& b, int x0, int y0, int w, int h) {
    int n = 0;
    for (int y = y0; y < y0 + h; ++y)
        for (int x = x0; x < x0 + w; ++x) n += a.pixels()[y * 640 + x] != b.pixels()[y * 640 + x];
    return n;
}

}  // namespace

// Interface | Side tabs: Pfeil auf der Statz-Seite öffnet und schließt, Kopf grün, gelb, rot, Linksklick wählt und
// zentriert, Rechtsklick schließt ohne Befehl ins Spielfeld, Doppelklick auf den Grunt schaltet um, mit dem Grunt weg.
GRUNTZ_TEST_DATA(ui_side_tabs) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.start_level(kLevel1);
    run(s, 3000);
    LevelPlay& lp = *s.level();
    SideBar& bar = *lp.side_bar();
    const int32_t id = bar.statz_grunt(0);
    check(id != 0, "Zeile 0 hat einen Grunt");
    if (!id) return;
    lp.game().set_health(id, 20);
    lp.set_camera(0, 0);
    click(s, "TAB:STATZTAB");
    check(!bar.side_tab_open(0) && bar.side_tab_at(466, 209) < 0, "zu Beginn kein Side Tab");
    const Surface closed = shot(s);
    const size_t before = commands(lp);
    click(s, "ARROW:0");
    check(bar.side_tab_open(0) && bar.side_tab_at(452, 200) == 0 && bar.side_tab_at(479, 216) == 0 &&
              bar.side_tab_at(451, 209) < 0 && bar.side_tab_at(466, 218) < 0,
          "Pfeil öffnet den Reiter links an der Leiste (28 Pixel, Höhe der Zeile)");
    const Surface open = shot(s);
    check(differing(closed, open, 452, 200, 28, 17) > 100, "der Reiter ist zu sehen");
    check(differing(closed, open, 490, 200, 20, 18) > 0, "der Pfeil der Zeile dreht sich");
    click(s, "ARROW:5");
    check(!bar.side_tab_open(5), "Zeile ohne Grunt: nichts zu öffnen");
    check(commands(lp) == before, "Öffnen ist kein Befehl");

    // Grund des Kopfs nach Schaden (Grenzen aus Gruntz.exe: 80 und 40 von 100).
    auto head = [&](int health) {
        lp.game().set_health(id, health);
        run(s, 20);
        return rgb_at(shot(s), 458, 209);
    };
    const auto green = head(16), yellow = head(15), red = head(7);
    check(green[1] > green[0] && green[1] > green[2], "16 von 20: grün");
    check(yellow[0] > 150 && yellow[1] > 120 && yellow[2] < 100, "15 von 20: gelb");
    check(red[0] > red[1] + 60, "7 von 20: rot");
    lp.game().set_health(id, 20);

    // Linksklick: zentrieren und auswählen, auch auf einer anderen Seite der Leiste.
    click(s, "TAB:GAMETAB");
    lp.set_camera(600, 600);
    lp.game().clear_selection();
    click(s, "SIDETAB:0");
    check(selected_only(lp, id), "Linksklick auf den Reiter wählt den Grunt");
    check(centered_on(lp, id), "und zentriert auf ihn");

    // Rechtsklick schließt und geht nicht ins Spielfeld.
    const size_t n = commands(lp);
    const TilePos stand = info(lp, id).tile;
    click(s, "SIDETAB:0", true);
    run(s, 1500);
    check(!bar.side_tab_open(0), "Rechtsklick schließt den Reiter");
    check(commands(lp) == n && info(lp, id).tile == stand, "der Rechtsklick ist kein Laufbefehl");

    // Doppelklick auf den Grunt öffnet und schließt seinen Reiter; der zweite Klick wählt nicht noch einmal.
    int gx = 0, gy = 0;
    check(lp.own_grunt_screen(1, gx, gy), "Grunt 1 vorhanden");
    lp.set_camera(lp.cam_x() + gx - 240, lp.cam_y() + gy - 240);
    check(lp.own_grunt_screen(1, gx, gy) && gx > 0 && gx < 452, "Grunt 1 im Spielfeld");
    std::vector<int32_t> own;
    for (const GruntInfo& g : lp.game().grunts())
        if (g.team == 0) own.push_back(g.id);
    const int row = bar.statz_row_of(*std::min_element(own.begin(), own.end()));
    run(s, 600);
    const size_t c0 = commands(lp);
    press_at(s, gx, gy);
    press_at(s, gx, gy);
    check(bar.side_tab_open(row), "Doppelklick auf den Grunt öffnet seinen Reiter");
    check(commands(lp) == c0 + 1, "nur der erste Klick ist ein Befehl");
    run(s, 600);
    press_at(s, gx, gy);
    run(s, 600);
    press_at(s, gx, gy);
    check(bar.side_tab_open(row), "zwei einzelne Klicks schalten nicht um");
    run(s, 600);
    press_at(s, gx, gy);
    press_at(s, gx, gy);
    check(!bar.side_tab_open(row), "wieder Doppelklick: zu");

    // Der Reiter verschwindet mit dem Grunt. Ohne Session, sonst führt die Niederlage aus dem Level.
    click(s, "TAB:STATZTAB");
    click(s, "ARROW:0");
    check(bar.side_tab_open(0), "Reiter offen");
    check(lp.game().command_destruct(), "alle sprengen sich");
    GruntInfo gone;
    for (int t = 0; t < 10000 && lp.game().grunt(id, gone); t += 20) lp.update(20, LevelInput{});
    lp.bar_input(PointerInput{});
    check(!lp.game().grunt(id, gone) && !bar.side_tab_open(0), "mit dem Grunt weg geht der Reiter zu");
}

// Ein aus der Grunt-Maschine gezogener Chip fällt auch, wenn die Taste über einem Side Tab losgelassen wird.
GRUNTZ_TEST_DATA(ui_side_tab_chip_release) {
    gruntz::test::Mini m(game_dir, 16, 8);
    m.grunt(2, 2);
    m.set(13, 6, "ROCK");
    WwdObject& covered = m.add("CoveredPowerup", 13, 6);
    covered.powerup = pickup_index("MEGAPHONEZ");
    covered.points = pickup_index("SHOVEL");
    covered.score = 0;
    m.icon(5, 2, "GAME_INGAMEICONZ_MEGAPHONEZ");
    m.start();
    const int32_t g = m.ready(2, 2);
    m.order(g, 5, 2);
    m.run_until(5000, [&] { return !m.game.machine_slots()[0].empty(); });
    m.run(1000);
    SpriteCache sprites(m.data);
    SideBar bar(sprites);
    bar.sync(m.game);
    bar.toggle_side_tab(0, m.game);
    check(bar.side_tab_open(0), "Side Tab offen");
    bar.set_tab(SideBar::Tab::Resource);
    PointerInput p;
    p.x = 560 - 39;  // Platz 0
    p.y = 240 + 188;
    bar.update(p, 480, m.game);
    p.left = true;
    bar.update(p, 480, m.game);
    check(bar.dragging() == 0, "Chip gegriffen");
    p.x = 466;
    p.y = 209;
    bar.update(p, 480, m.game);
    p.left = false;
    bar.update(p, 480, m.game);
    int slot = -1, x = 0, y = 0;
    check(bar.dragging() < 0 && bar.take_drop(slot, x, y) && slot == 0,
          "über dem Side Tab losgelassen: der Chip ist nicht mehr am Zeiger");
}

// Interface | Grunt Cam: Doppelklick auf Statz-Zeile oder Side Tab und Strg+C; der Hauptschirm folgt dem Grunt und
// zeigt die Kamera unten rechts. Zentrieren, Rechtsklick auf den Reiter und eine andere Auswahl beenden sie.
GRUNTZ_TEST_DATA(ui_grunt_cam) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.start_level(kLevel1);
    run(s, 3000);
    LevelPlay& lp = *s.level();
    const int32_t id = lp.side_bar()->statz_grunt(0), other = lp.side_bar()->statz_grunt(1);
    check(id && other, "zwei eigene Gruntz");
    if (!id || !other) return;
    click(s, "TAB:STATZTAB");
    lp.set_camera(600, 600);
    double_click(s, "BAR:0");
    check(lp.following() == id && selected_only(lp, id), "Doppelklick auf die Zeile: Kamera auf dem gewählten Grunt");

    click(s, "BAR:1");
    check(lp.following() == 0 && centered_on(lp, other), "Klick auf eine andere Zeile zentriert und beendet sie");

    // Sie folgt dem laufenden Grunt (der in Zeile 1 kann in Level 1 weit laufen).
    double_click(s, "BAR:1");
    check(lp.following() == other, "Doppelklick auf Zeile 1");
    const TilePos start = info(lp, other).tile;
    for (const TilePos d : {TilePos{5, 0}, TilePos{0, 5}, TilePos{-5, 0}, TilePos{0, -5}, TilePos{3, 3}}) {
        lp.game().command_move((start.x + d.x) * 32 + 16, (start.y + d.y) * 32 + 16);
        run(s, 2500);
        if (!(info(lp, other).tile == start)) break;
    }
    check(!(info(lp, other).tile == start), "der Grunt ist gelaufen");
    check(lp.following() == other && centered_on(lp, other), "die Kamera ist ihm gefolgt");

    // Das Kamerabild liegt unten rechts im Spielfeld, um (440, 440).
    double_click(s, "BAR:0");
    const Surface on = shot(s);
    lp.game().clear_selection();
    run(s, 40);
    check(lp.following() == 0, "ohne Auswahl keine Kamera");
    check(differing(on, shot(s), 418, 432, 44, 16) > 200, "Kamerabild nur bei laufender Kamera");

    // Doppelklick auf den Side Tab, Rechtsklick darauf beendet.
    click(s, "ARROW:0");
    lp.set_camera(600, 600);
    double_click(s, "SIDETAB:0");
    check(lp.following() == id, "Doppelklick auf den Side Tab");
    click(s, "SIDETAB:0", true);
    check(lp.following() == 0, "Rechtsklick auf den Side Tab beendet die Kamera");

    // Strg+C nur bei genau einem gewählten Grunt (FUN_0047ce60), eine andere Auswahl beendet.
    lp.game().select(id);
    lp.game().select(other, true);
    key_press(s, 'C', true);
    check(lp.following() == 0, "Strg+C mit zwei Gruntz zentriert nur");
    lp.game().select(id);
    key_press(s, 'C', true);
    check(lp.following() == id, "Strg+C mit einem Grunt");
    lp.game().select(other);
    run(s, 40);
    check(lp.following() == 0, "anderen Grunt gewählt: Kamera aus");
}

// Interface | Status bar left and right: [ und ] und die Pfeile neben der Überschrift; Spielfeld, Übersichtskarte,
// Mausbefehle und Side Tabz ziehen mit, die Seite gilt auch im nächsten Level.
GRUNTZ_TEST_DATA(ui_status_bar_move) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.start_level(kLevel1);
    run(s, 3000);
    LevelPlay& lp = *s.level();
    SideBar& bar = *lp.side_bar();
    click(s, "TAB:STATZTAB");
    click(s, "ARROW:0");
    lp.set_camera(300, 200);
    const int mid = lp.cam_x() + lp.play_w() / 2;
    const Surface right = shot(s);
    const size_t n = commands(lp);

    key_press(s, key::BracketLeft);
    check(lp.bar_x() == 0 && lp.play_x() == 160 && lp.play_w() == 480, "[: Leiste links");
    check(lp.cam_x() + lp.play_w() / 2 == mid, "die Bildmitte bleibt an derselben Weltstelle");
    LevelPlay::MinimapRect m;
    check(lp.minimap_rect(m) && m.x + m.w <= 160, "Übersichtskarte in der linken Leiste");
    const Surface left = shot(s);
    check(differing(right, left, 0, 0, 160, 480) > 10000 && rgb_at(left, 80, 190) == rgb_at(right, 560, 190),
          "die Leiste ist links gezeichnet");
    check(bar.side_tab_open(0) && bar.side_tab_at(160, 209) == 0 && bar.side_tab_at(187, 209) == 0,
          "Side Tab jetzt rechts an der Leiste, noch offen");

    // Mausbefehle treffen die richtige Weltstelle: Grunt anklicken und auf eine Kachel schicken.
    lp.set_camera(0, 0);
    int gx = 0, gy = 0;
    check(lp.own_grunt_screen(1, gx, gy) && gx > 160, "Grunt rechts neben der Leiste");
    lp.game().clear_selection();
    press_at(s, gx, gy);
    const std::vector<int32_t> sel = lp.game().selection();
    check(sel.size() == 1, "Klick wählt den Grunt");
    if (sel.size() != 1) return;
    const TilePos from = info(lp, sel.front()).tile;
    int tx = 0, ty = 0;
    lp.tile_screen(from.x + 4, from.y, tx, ty);
    check(tx == (from.x + 4) * 32 + 16 + 160 - lp.cam_x(), "Kachel um 160 verschoben gezeichnet");
    press_at(s, tx, ty, true);
    const GameCommand move = lp.game().commands().back();
    check(move.kind == GameCommand::Kind::Move && tile_at(move.a, move.b) == TilePos{from.x + 4, from.y},
          "Rechtsklick meint die Kachel unter dem Zeiger");

    key_press(s, key::BracketRight);
    check(lp.bar_x() == 480 && lp.play_x() == 0, "]: Leiste rechts");

    // Die Knöpfe neben der Überschrift; der Klick darauf ist kein Befehl ins Spielfeld.
    const size_t c = commands(lp);
    check(c > n, "bis hier gab es Befehle");
    click(s, "BARLEFT");
    check(lp.play_x() == 160, "Pfeil links");
    run(s, 100);
    click(s, "BARRIGHT");
    check(lp.play_x() == 0 && lp.bar_x() == 480, "Pfeil rechts");
    run(s, 100);
    check(commands(lp) == c, "die Pfeile geben keinen Befehl");

    key_press(s, key::BracketLeft);
    s.start_level("AREA1/WORLDZ/LEVEL2.WWD");
    run(s, 100);
    check(s.level()->bar_x() == 0 && s.level()->play_x() == 160, "nächstes Level: Leiste weiter links");
}

// Interface | Status bar minimize and restore: - und +, der Knopf unter den Pfeilen und der Doppelklick auf das
// eingeklappte Bild; eingeklappt reicht das Spielfeld über das ganze Bild, ohne Karte und Side Tabz.
GRUNTZ_TEST_DATA(ui_status_bar_minimize) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.start_level(kLevel1);
    run(s, 3000);
    LevelPlay& lp = *s.level();
    SideBar& bar = *lp.side_bar();
    click(s, "TAB:STATZTAB");
    click(s, "ARROW:0");
    lp.set_camera(300, 200);

    key_press(s, key::Plus);
    check(lp.play_w() == 480, "+ ohne eingeklappte Leiste tut nichts");
    key_press(s, key::Minus);
    check(lp.play_w() == 640 && lp.play_x() == 0 && bar.pos() == SideBar::Pos::Hidden, "-: Spielfeld über das Bild");
    LevelPlay::MinimapRect m;
    check(!lp.minimap_rect(m) && bar.side_tab_at(466, 209) < 0, "ohne Karte und Side Tabz");
    const Surface hidden = shot(s);

    // Wo vorher die Leiste war, geht der Rechtsklick jetzt ins Spielfeld.
    lp.game().select(bar.statz_grunt(0));
    const size_t n = commands(lp);
    press_at(s, 560, 200, true);
    check(commands(lp) == n + 1 && lp.game().commands().back().kind == GameCommand::Kind::Move,
          "Laufbefehl am rechten Rand");

    // Eingeklapptes Bild um (571, 432): ein Klick tut nichts, ein Doppelklick holt die Leiste zurück.
    run(s, 600);
    const size_t c = commands(lp);
    click(s, "RESTORE");
    check(bar.pos() == SideBar::Pos::Hidden, "ein Klick reicht nicht");
    click(s, "RESTORE");
    check(bar.pos() == SideBar::Pos::Right && lp.play_w() == 480, "Doppelklick: Leiste wieder rechts");
    check(commands(lp) == c, "beide Klicks sind kein Befehl");
    check(bar.side_tab_at(466, 209) == 0, "der offene Side Tab ist wieder da");
    check(differing(hidden, shot(s), 480, 200, 160, 200) > 10000, "eingeklappt war dort das Spielfeld");

    // Zurück auf die alte Seite: von links eingeklappt kommt sie links wieder.
    key_press(s, key::BracketLeft);
    key_press(s, key::NumSubtract);
    check(bar.pos() == SideBar::Pos::Hidden, "Ziffernblock -");
    key_press(s, key::NumAdd);
    check(bar.pos() == SideBar::Pos::Left && lp.play_x() == 160, "+: wieder links");
    click(s, "BARMIN");
    check(bar.pos() == SideBar::Pos::Hidden && lp.play_w() == 640, "Knopf unter den Pfeilen klappt ein");
    key_press(s, key::BracketRight);
    check(bar.pos() == SideBar::Pos::Right, "] holt sie auch zurück");
}
