// Frontend (Meilenstein 6) gegen die echten Spieldaten: PCX, FNT, Menüablauf per simulierter Maus.
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "frontend/font.h"
#include "frontend/frontend.h"
#include "frontend/pcx.h"
#include "gfx/surface.h"
#include "scene/sprite_cache.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

std::string num(long long v) {
    return std::to_string(v);
}

// Ein Klick auf einen Knopf der aktuellen Seite: hinfahren, drücken, loslassen (je 16 ms).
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

}  // namespace

GRUNTZ_TEST_DATA(frontend_pcx_all) {
    const GameData data(game_dir);
    int count = 0, ok = 0, rgb_planes = 0, paletted = 0;
    std::string first_error;
    for (const RezEntry& e : data.rez().entries()) {
        if (e.name.size() < 4 || e.name.compare(e.name.size() - 4, 4, ".PCX") != 0) continue;
        ++count;
        try {
            const PcxImage img = PcxImage::decode(data.rez().data(e));
            // Plausibel: 640x480 und nicht einfarbig.
            bool varied = false;
            for (size_t i = 1; i < img.pixels.size() && !varied; i += 97) varied = img.pixels[i] != img.pixels[0];
            if (img.width == 640 && img.height == 480 && varied)
                ++ok;
            else if (first_error.empty())
                first_error = e.path + ": " + num(img.width) + "x" + num(img.height);
            (img.planes == 3 ? rgb_planes : paletted) += 1;
        } catch (const std::exception& ex) {
            if (first_error.empty()) first_error = e.path + ": " + ex.what();
        }
    }
    check(count == 35, "35 PCX in GRUNTZ.REZ (gefunden " + num(count) + ")");
    check(ok == 35, "alle PCX lesbar, 640x480, nicht einfarbig (" + num(ok) + ")" +
                        (first_error.empty() ? "" : " erster Fehler: " + first_error));
    check(rgb_planes == 34 && paletted == 1, "34 PCX mit 3 Ebenen, 1 mit Palette (CREDITS.PCX)");
    // Stichprobe: TITLE1.PCX oben links schwarzer Rand, Mitte nicht schwarz.
    const PcxImage t1 = PcxImage::decode(data.load("STATEZ/ATTRACT/SCREENZ/TITLE1.PCX"));
    check(t1.pixels[0] == 0 && t1.pixels[240 * 640 + 320] != 0, "TITLE1.PCX: Rand schwarz, Mitte bemalt");
}

GRUNTZ_TEST_DATA(frontend_fonts) {
    struct Expect {
        const char* name;
        int height;
        int present;
    };
    const Expect fonts[] = {
        {"LARGE.FNT", 64, 106}, {"MEDIUM.FNT", 42, 106}, {"SMALL.FNT", 32, 106}, {"TINY.FNT", 16, 256}};
    for (const Expect& e : fonts) {
        const BitmapFont f = BitmapFont::load(path_join(game_dir, e.name));
        check(f.glyph_count() == 256 && f.present_glyphs() == e.present && f.height() == e.height,
              std::string(e.name) + ": 256 Einträge, " + num(f.present_glyphs()) + " Zeichen, Höhe " + num(f.height()));
        check(f.glyph('A') && f.glyph('z') && f.glyph('0') && f.text_width("Gruntz") > 0,
              std::string(e.name) + ": A, z, 0 vorhanden");
    }
    // Text auf einen Surface: es müssen Pixel in der Schriftfarbe entstehen.
    const BitmapFont large = BitmapFont::load(path_join(game_dir, "LARGE.FNT"));
    Surface s(200, 80);
    s.clear(0);
    large.draw(s, 4, 4, "Gruntz", rgb(255, 216, 0));
    int lit = 0;
    for (int i = 0; i < s.width() * s.height(); ++i) lit += s.pixels()[i] == rgb(255, 216, 0);
    check(lit > 300, "LARGE.FNT zeichnet \"Gruntz\" (" + num(lit) + " volle Pixel)");
}

GRUNTZ_TEST_DATA(frontend_menu_flow) {
    const GameData data(game_dir);
    SpriteCache sprites(data);
    Frontend f(data, sprites);
    Surface screen(640, 480);
    check(f.state() == Frontend::State::Attract, "Start mit Titelbildern");
    f.draw(screen);

    const FrontendInput idle;
    f.update(16, idle);
    FrontendInput press;
    press.mouse_x = 320;
    press.mouse_y = 240;
    press.mouse_left = true;
    f.update(16, press);
    check(f.state() == Frontend::State::Menu && f.page() == Frontend::Page::Main,
          "Klick auf Titelbild führt ins Hauptmenü");
    FrontendInput up = press;
    up.mouse_left = false;
    f.update(16, up);
    f.draw(screen);

    const std::vector<Frontend::ButtonInfo> main_buttons = f.buttons();
    check(main_buttons.size() == 6, "Hauptmenü: 6 Knöpfe (" + num(static_cast<long long>(main_buttons.size())) + ")");
    bool found = false;
    click(f, "SINGLEPLAYER", &found);
    check(found && f.page() == Frontend::Page::SinglePlayer, "Single Player öffnet die Einzelspieler-Seite");
    const std::vector<std::string> sounds = f.take_sounds();
    bool activate = false;
    for (const std::string& s : sounds) activate |= s == "STATEZ/MENU/SOUNDZ/ACTIVATE.WAV";
    check(activate, "Klick meldet ACTIVATE.WAV als Tonereignis");

    click(f, "QUESTZ");
    check(f.page() == Frontend::Page::Questz, "Questz öffnet die Gebietswahl");
    click(f, "AREA3");
    check(f.page() == Frontend::Page::Area && f.area() == 3, "AREA3 öffnet die Levelwahl von Gebiet 3");
    f.draw(screen);

    // Esc führt eine Seite zurück, dann wieder hinein.
    FrontendInput esc;
    esc.escape = true;
    f.update(16, esc);
    f.update(16, idle);
    check(f.page() == Frontend::Page::Questz, "Esc führt zur Gebietswahl zurück");
    click(f, "TRAINING");
    check(f.page() == Frontend::Page::Area && f.area() == 0, "Training öffnet die Trainingslevel");
    int enabled = 0;
    for (const Frontend::ButtonInfo& b : f.buttons()) enabled += b.enabled && b.id.compare(0, 5, "STAGE") == 0;
    check(enabled == 4, "Training: 4 Level wählbar");
    click(f, "BACK");
    click(f, "AREA8");
    click(f, "STAGE2");
    check(f.state() == Frontend::State::Loading, "Stage 2 zeigt den Ladebildschirm");
    f.draw(screen);

    FrontendResult r;
    for (int i = 0; i < 200 && r.action == FrontendResult::Action::None; ++i) r = f.update(16, idle);
    check(r.action == FrontendResult::Action::None && f.loading_waits(), "Balken voll: wartet auf Klick oder Taste");
    r = f.update(16, press);
    check(r.action == FrontendResult::Action::StartLevel && r.level_path == "AREA8/WORLDZ/LEVEL30.WWD",
          "Ergebnis: Level starten AREA8/WORLDZ/LEVEL30.WWD (" + r.level_path + ")");
    check(data.find(r.level_path) != nullptr, "gemeldeter Levelpfad liegt im Archiv");
    check(f.update(16, idle).action == FrontendResult::Action::None, "Level starten kommt nur einmal");
    check(f.state() == Frontend::State::Loading, "Ladebildschirm bleibt stehen, bis der Aufrufer weiterschaltet");

    BootyStats stats;
    stats.level_path = r.level_path;
    stats.time_ms = 123456;
    stats.coins = 5;
    stats.coins_total = 10;
    f.show_booty(stats);
    check(f.state() == Frontend::State::Booty && f.music() == "STATEZ/BOOTY/SOUNDZ/LOOP.WAV",
          "Bootybildschirm mit eigener Musik");
    f.draw(screen);
    for (int i = 0; i < 40; ++i) f.update(16, idle);
    click(f, "keiner");
    check(f.state() == Frontend::State::Menu && f.page() == Frontend::Page::Area && f.area() == 8,
          "Klick nach dem Booty führt zur Levelwahl von Gebiet 8");

    // Zurück bis ins Hauptmenü und beenden.
    click(f, "BACK");
    click(f, "BACK");
    click(f, "BACK");
    check(f.page() == Frontend::Page::Main, "dreimal Zurück: Hauptmenü");
    r = click(f, "QUIT");
    check(r.action == FrontendResult::Action::Quit, "Quit meldet Beenden");

    // Alle Sprungziele zeichnen ohne Fehler.
    const char* targets[] = {"attract", "main",  "single",  "questz",  "training", "area1", "area2",
                             "area3",   "area4", "area5",   "area6",   "area7",    "area8", "multi",
                             "moviez",  "help",  "credits", "loading", "booty"};
    int drawn = 0;
    for (const char* t : targets) {
        if (!f.jump_to(t)) continue;
        f.update(16, idle);
        f.draw(screen);
        ++drawn;
    }
    check(drawn == 19, "alle 19 Sprungziele gezeichnet");
    check(!f.jump_to("unsinn"), "unbekanntes Ziel wird abgelehnt");
    check(sprites.failures() == 0, "keine unlesbaren Menübilder");
}
