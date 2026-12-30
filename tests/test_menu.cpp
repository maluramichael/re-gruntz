// Ein Testfall je Menüseite (progress/features.txt, Bereich Menu), gegen die echten Spieldaten.
// Verhalten nach docs/module-frontend.md; Seiten und Knöpfe sind die Bildersätze unter STATEZ in GRUNTZ.REZ.
#include <algorithm>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "frontend/frontend.h"
#include "gfx/dissolve.h"
#include "gfx/surface.h"
#include "scene/sprite_cache.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

std::string num(long long v) {
    return std::to_string(v);
}

FrontendResult click(Frontend& f, const std::string& id, bool* found = nullptr) {
    int x = -1, y = -1;
    const bool ok = f.button_center(id, x, y);
    if (found) *found = ok;
    FrontendInput in;
    in.mouse_x = x;
    in.mouse_y = y;
    FrontendResult r = f.update(16, in);
    if (r.action != FrontendResult::Action::None) return r;
    in.mouse_left = true;
    r = f.update(16, in);
    if (r.action != FrontendResult::Action::None) return r;
    in.mouse_left = false;
    return f.update(16, in);
}

FrontendResult click_at(Frontend& f, int x, int y) {
    FrontendInput in;
    in.mouse_x = x;
    in.mouse_y = y;
    f.update(16, in);
    in.mouse_left = true;
    FrontendResult r = f.update(16, in);
    in.mouse_left = false;
    if (r.action == FrontendResult::Action::None) r = f.update(16, in);
    return r;
}

bool has_button(const Frontend& f, const std::string& id) {
    for (const Frontend::ButtonInfo& b : f.buttons())
        if (b.id == id && b.enabled) return true;
    return false;
}

struct Area {
    int x, y, w, h;
};

long long diff_in(const Surface& a, const Surface& b, const Area& area) {
    long long d = 0;
    for (int y = area.y; y < area.y + area.h; ++y)
        for (int x = area.x; x < area.x + area.w; ++x) {
            const size_t i = size_t(y) * size_t(a.width()) + size_t(x);
            d += a.pixels()[i] != b.pixels()[i];
        }
    return d;
}

long long diff(const Surface& a, const Surface& b) {
    long long d = 0;
    for (size_t i = 0; i < size_t(a.width()) * size_t(a.height()); ++i) d += a.pixels()[i] != b.pixels()[i];
    return d;
}

long long lit(const Surface& s) {
    long long d = 0;
    for (size_t i = 0; i < size_t(s.width()) * size_t(s.height()); ++i) d += s.pixels()[i] != 0;
    return d;
}

struct Menu {
    GameData data;
    SpriteCache sprites;
    Frontend f;
    explicit Menu(const std::string& dir) : data(dir), sprites(data), f(data, sprites) {}
    Surface draw() {
        Surface s(640, 480);
        s.clear(0);
        f.draw(s);
        return s;
    }
};

BootyStats won_level(int level) {
    BootyStats s;
    s.level_path = "AREA" + num((level - 1) / 4 + 1) + "/WORLDZ/LEVEL" + num(level) + ".WWD";
    s.stage = (level - 1) % 4 + 1;
    s.won = true;
    return s;
}

}  // namespace

// Menu | Title screens: Titelbilder wechseln alle 5000 ms, ein Klick führt ins Hauptmenü.
GRUNTZ_TEST_DATA(feature_menu_title) {
    Menu m(game_dir);
    check(m.f.state() == Frontend::State::Attract, "Start mit Titelbildern");
    const Surface a = m.draw();
    for (int t = 0; t < 5000; t += 100) m.f.update(100, FrontendInput());
    const Surface b = m.draw();
    check(lit(a) > 100000 && diff(a, b) > 50000,
          "nach 5000 ms das nächste Titelbild (" + num(diff(a, b)) + " Pixel anders)");
    click_at(m.f, 320, 240);
    check(m.f.state() == Frontend::State::Menu && m.f.page() == Frontend::Page::Main, "Klick: Hauptmenü");
}

// Menu | Single player menu: Schnellstart, Questz, zurück.
GRUNTZ_TEST_DATA(feature_menu_single) {
    Menu m(game_dir);
    m.f.jump_to("single");
    check(has_button(m.f, "QUICKSTART") && has_button(m.f, "QUESTZ") && has_button(m.f, "BACK"),
          "Einzelspieler: Schnellstart, Questz, Zurück");
    click(m.f, "QUESTZ");
    check(m.f.page() == Frontend::Page::Questz, "Questz öffnet die Gebietswahl");
    m.f.jump_to("single");
    click(m.f, "BACK");
    check(m.f.page() == Frontend::Page::Main, "Zurück ins Hauptmenü");
    m.f.jump_to("single");
    const FrontendResult r = click(m.f, "QUICKSTART");
    check(m.f.state() == Frontend::State::Loading, "Schnellstart: Ladebildschirm");
    (void)r;
}

// Menu | Questz: area selection: Training und acht Gebiete, jedes öffnet seine Levelwahl.
GRUNTZ_TEST_DATA(feature_menu_questz) {
    Menu m(game_dir);
    int ok = 0;
    for (int area = 1; area <= 8; ++area) {
        m.f.jump_to("questz");
        bool found = false;
        click(m.f, "AREA" + num(area), &found);
        ok += found && m.f.page() == Frontend::Page::Area && m.f.area() == area;
    }
    m.f.jump_to("questz");
    click(m.f, "TRAINING");
    check(ok == 8, "alle acht Gebiete wählbar (" + num(ok) + ")");
    check(m.f.page() == Frontend::Page::Area && m.f.area() == 0, "Training öffnet die Trainingslevel");
}

// Menu | Level selection with level names: vier Level je Gebiet, Name beim Zeigen, Klick lädt das Level.
GRUNTZ_TEST_DATA(feature_menu_levels) {
    Menu m(game_dir);
    m.f.jump_to("area1");
    int stages = 0;
    for (const Frontend::ButtonInfo& b : m.f.buttons()) stages += b.enabled && b.id.compare(0, 5, "STAGE") == 0;
    check(stages == 4, "Gebiet 1: 4 Level wählbar (" + num(stages) + ")");
    m.f.update(16, FrontendInput());
    const Surface plain = m.draw();
    int x = 0, y = 0;
    m.f.button_center("STAGE2", x, y);
    FrontendInput hover;
    hover.mouse_x = x;
    hover.mouse_y = y;
    m.f.update(16, hover);
    const Surface named = m.draw();
    long long name_px = 0;
    for (int yy = 400; yy < 480; ++yy)
        for (int xx = 0; xx < 640; ++xx)
            name_px += plain.pixels()[size_t(yy * 640 + xx)] != named.pixels()[size_t(yy * 640 + xx)];
    check(name_px > 300, "Zeigen auf Level 2: Levelname unten eingeblendet (" + num(name_px) + " Pixel)");
    click(m.f, "STAGE2");
    check(m.f.state() == Frontend::State::Loading, "Klick: Ladebildschirm");
    FrontendResult r;
    for (int t = 0; t < 3000 && r.action == FrontendResult::Action::None; t += 16) r = m.f.update(16, FrontendInput());
    r = click_at(m.f, 320, 240);
    check(r.action == FrontendResult::Action::StartLevel && r.level_path == "AREA1/WORLDZ/LEVEL2.WWD",
          "startet AREA1/WORLDZ/LEVEL2.WWD (" + r.level_path + ")");
}

// Menu | Loading screen: Ladebalken wächst, danach abgedunkelt mit Aufforderung; ein Klick, die rechte Taste oder eine
// Taste startet das Level genau einmal, unbeaufsichtigt (set_loading_auto_ms) geht es von selbst weiter.
GRUNTZ_TEST_DATA(feature_menu_loading) {
    Menu m(game_dir);
    m.f.jump_to("loading");
    m.f.update(100, FrontendInput());
    const Surface early = m.draw();
    m.f.update(1000, FrontendInput());
    const Surface late = m.draw();
    check(m.f.state() == Frontend::State::Loading && diff(early, late) > 200,
          "Ladebalken wächst (" + num(diff(early, late)) + " Pixel)");
    int starts = 0;
    std::string path;
    auto step = [&](const FrontendInput& in) {
        const FrontendResult r = m.f.update(16, in);
        if (r.action == FrontendResult::Action::StartLevel) {
            ++starts;
            path = r.level_path;
        }
    };
    for (int t = 0; t < 10000; t += 16) step(FrontendInput());
    check(starts == 0 && m.f.loading_waits(), "wartet ohne Eingabe auch nach 11 s");
    const Surface waiting = m.draw();
    // Weißer Rand auf halbe Helligkeit, die Aufforderung gelb darüber.
    int yellow = 0;
    for (int y = 190; y < 290; ++y)
        for (int x = 0; x < 640; ++x) yellow += waiting.pixels()[size_t(y * 640 + x)] == rgb(255, 255, 0);
    check(waiting.pixels()[size_t(60 * 640 + 40)] == 0x7F7F7F && late.pixels()[size_t(60 * 640 + 40)] == 0xFFFFFF &&
              yellow > 1500,
          "abgedunkelt mit gelber Aufforderung (" + num(yellow) + " Pixel)");
    FrontendInput key;
    key.key = true;
    step(key);
    for (int t = 0; t < 500; t += 16) step(FrontendInput());
    check(starts == 1 && path == "AREA1/WORLDZ/LEVEL1.WWD",
          "Taste: StartLevel genau einmal mit Level 1 (" + num(starts) + ")");

    FrontendInput right;
    right.mouse_right = true;
    m.f.jump_to("loading");
    for (int t = 0; t < 1600; t += 16) step(FrontendInput());
    step(right);
    check(starts == 2, "rechte Maustaste startet ebenso");
    m.f.set_loading_auto_ms(0);
    m.f.jump_to("loading");
    for (int t = 0; t < 1600; t += 16) step(FrontendInput());
    check(starts == 3, "unbeaufsichtigt: weiter ohne Eingabe");
}

// Display | Bildschirmwechsel punktweise: beim Wechsel der Kennung mischen sich alte und neue Pixel und sind nach
// Dissolve::kMs ganz neu; ohne Wechsel und bei Kennung -1 bleibt das Bild, wie es ist.
GRUNTZ_TEST(display_menu_dissolve) {
    Dissolve d;
    Surface s(64, 48);
    auto count_new = [&] {
        int n = 0;
        for (int i = 0; i < 64 * 48; ++i) n += s.pixels()[i] == 0x00FF00;
        return n;
    };
    s.clear(0xFF0000);
    d.apply(s, 1, 20);
    s.clear(0x00FF00);
    d.apply(s, 2, Dissolve::kMs / 2);
    const int half = count_new();
    check(d.running() && half > 64 * 48 / 4 && half < 64 * 48 * 3 / 4, "halbe Zeit: etwa halb neu (" + num(half) + ")");
    s.clear(0x00FF00);
    d.apply(s, 2, Dissolve::kMs);
    check(!d.running() && count_new() == 64 * 48, "danach ganz neu");
    s.clear(0xFF0000);
    d.apply(s, -1, 20);
    check(!d.running() && count_new() == 0, "Kennung -1 (Level): ohne Übergang");
}

// Menu | Booty screen with level statistics: Werte erscheinen, Klicks erst nach 500 ms, dann zurück zur Levelwahl.
GRUNTZ_TEST_DATA(feature_menu_booty) {
    BootyStats a;
    a.level_path = "AREA2/WORLDZ/LEVEL5.WWD";
    a.time_ms = 61000;
    a.coins = 1;
    a.coins_total = 3;
    a.deaths = 0;
    BootyStats b = a;
    b.coins = 3;
    b.deaths = 7;
    b.time_ms = 245000;
    Menu m(game_dir);
    m.f.show_booty(a);
    m.f.update(16, FrontendInput());
    const Surface sa = m.draw();
    Menu m2(game_dir);
    m2.f.show_booty(b);
    m2.f.update(16, FrontendInput());
    const Surface sb = m2.draw();
    check(m.f.state() == Frontend::State::Booty && diff(sa, sb) > 200,
          "andere Werte, anderes Bild (" + num(diff(sa, sb)) + " Pixel)");
    click_at(m.f, 320, 240);
    check(m.f.state() == Frontend::State::Booty, "Klick in den ersten 500 ms zählt nicht");
    m.f.update(500, FrontendInput());
    click_at(m.f, 320, 240);
    check(m.f.state() == Frontend::State::Menu && m.f.page() == Frontend::Page::Area && m.f.area() == 2,
          "danach zurück zur Levelwahl von Gebiet 2");
}

// The letters of the area: one held up by a grunt looks different from a missed one, and a level still to come shows
// the dim letter, which turns.
GRUNTZ_TEST_DATA(feature_booty_letters) {
    auto shot = [&](const std::string& letters, int stage, int wait) {
        BootyStats s;
        s.level_path = "AREA1/WORLDZ/LEVEL1.WWD";
        s.stage = stage;
        s.warp_letters = letters;
        Menu m(game_dir);
        m.f.show_booty(s);
        m.f.update(16 + wait, FrontendInput());
        return m.draw();
    };
    const Surface none = shot("", 4, 2000), two = shot("WA", 4, 2000);
    check(diff_in(none, two, {390, 170, 110, 90}) > 200 && diff_in(none, two, {505, 170, 110, 90}) == 0,
          "W and A look different when found, R and P do not");
    const Surface dim = shot("", 1, 0), dim_later = shot("", 1, 250);
    check(diff_in(dim, dim_later, {450, 190, 160, 60}) > 50, "the letters still to come turn");
}

// The piece of the warpstone flies in a spiral into the hole of the plate and carries the golden glitter, which stays
// there and goes on moving (Gruntz.exe 1.01, 0x00419550 and 0x004196d0).
GRUNTZ_TEST_DATA(feature_booty_glitter) {
    Menu m(game_dir);
    check(m.data.list("GAME/IMAGEZ/GLITTERGOLD").size() > 1, "glitter pictures in the archive");
    for (const char* sound : {"STATEZ/BOOTY/SOUNDZ/WARP.WAV", "STATEZ/BOOTY/SOUNDZ/BOOM.WAV",
                              "STATEZ/BOOTY/SOUNDZ/PERFECT.WAV", "GRUNTZ/SOUNDZ/WANDGRUNT/WANDZGRUNTI3A.WAV"})
        check(m.data.find(sound) != nullptr, std::string("in the archive: ") + sound);
    m.f.show_booty(won_level(1));
    m.f.update(33, FrontendInput());
    const Surface flying = m.draw();
    m.f.update(3300, FrontendInput());
    const Surface landed = m.draw();
    m.f.update(100, FrontendInput());
    const Surface later = m.draw();
    check(diff_in(flying, landed, {445, 75, 54, 54}) > 100, "nothing at the place of piece 1 before it lands");
    check(diff_in(landed, later, {445, 75, 54, 54}) > 10, "the glitter moves on the landed piece");
    check(diff_in(landed, later, {500, 75, 54, 100}) == 0, "and nowhere else in the hole");
    const std::vector<std::string> sounds = m.f.take_sounds();
    check(std::count(sounds.begin(), sounds.end(), "STATEZ/BOOTY/SOUNDZ/BOOM.WAV") == 1, "one bang on landing");

    Menu skipped(game_dir);
    skipped.f.show_booty(won_level(1));
    skipped.f.update(600, FrontendInput());
    const Surface before = skipped.draw();
    click_at(skipped.f, 320, 240);
    check(skipped.f.state() == Frontend::State::Booty && diff(before, skipped.draw()) > 5000,
          "a click during the flight shows the numbers at once");
    click_at(skipped.f, 320, 240);
    check(skipped.f.state() == Frontend::State::Menu, "the next one leaves");
}

// After the last stage of an area a click changes to the sums of the area (0x0041ce70), the one after that leaves.
GRUNTZ_TEST_DATA(feature_booty_world) {
    BootyStats s = won_level(8);
    s.time_ms = 60000;
    s.world = BootyCounts();
    s.world->time_ms = 600000;
    s.world->tools = 17;
    s.world->tools_total = 23;
    Menu m(game_dir);
    m.f.show_booty(s);
    m.f.update(4000, FrontendInput());
    const Surface level = m.draw();
    click_at(m.f, 320, 240);
    const Surface world = m.draw();
    check(m.f.state() == Frontend::State::Booty, "still the booty screen");
    check(diff_in(level, world, {0, 36, 440, 64}) > 200, "World Completed! instead of Level Completed!");
    check(diff_in(level, world, {245, 92, 172, 70}) > 50 && diff_in(level, world, {245, 240, 172, 40}) > 50,
          "time and tools of the area");
    check(diff_in(level, world, {245, 405, 172, 40}) == 0, "the same Secretz, 0 of 0");
    click_at(m.f, 320, 240);
    check(m.f.state() == Frontend::State::Menu && m.f.page() == Frontend::Page::Area && m.f.area() == 2,
          "then the levels of area 2");
}

// Menu | Help screens: alle Hilfeseiten aus STATEZ/HELP/SCREENZ erreichbar, Klick zurück ins Hauptmenü.
GRUNTZ_TEST_DATA(feature_menu_help) {
    Menu m(game_dir);
    int pages = 0;
    for (const RezEntry* e : m.data.list("STATEZ/HELP/SCREENZ"))
        pages += e->name.size() > 4 && e->name.substr(e->name.size() - 4) == ".PCX";
    m.f.jump_to("main");
    click(m.f, "HELP");
    const Surface s = m.draw();
    check(m.f.state() == Frontend::State::Help && lit(s) > 100000, "Hilfe zeigt eine Seite");
    check(pages == 1, "Hilfeseiten im Archiv: " + num(pages) + " (eine Seite ist vollständig)");
    click_at(m.f, 320, 240);
    check(m.f.state() == Frontend::State::Menu && m.f.page() == Frontend::Page::Main, "Klick: zurück ins Hauptmenü");
}

// Menu | Credits: Abspann aus CREDITZ.TXT rollt, Klick beendet ihn.
GRUNTZ_TEST_DATA(feature_menu_credits) {
    Menu m(game_dir);
    m.f.jump_to("moviez");
    click(m.f, "CREDITZ");
    check(m.f.state() == Frontend::State::Credits, "Moviez -> Creditz startet den Abspann");
    for (int t = 0; t < 3000; t += 100) m.f.update(100, FrontendInput());
    const Surface a = m.draw();
    for (int t = 0; t < 2000; t += 100) m.f.update(100, FrontendInput());
    const Surface b = m.draw();
    check(lit(a) > 1000 && diff(a, b) > 1000, "Text rollt (" + num(diff(a, b)) + " Pixel in 2 s)");
    click_at(m.f, 320, 240);
    check(m.f.state() == Frontend::State::Menu && m.f.page() == Frontend::Page::Moviez, "Klick beendet den Abspann");
}

// Menu | Moviez menu bleibt offen, bis die Filme laufen (INTRO, FINAL, LOGO sind gesperrt, Flow | Cutscenes).
