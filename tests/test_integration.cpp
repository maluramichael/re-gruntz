// Integration (engine/flow): Mausumrechnung, Klick und Rahmen, Testskript, Tonlage, Kachel- und Objektwechsel in der
// Levelansicht und der ganze Ablauf Menü -> Level -> Booty ohne Fenster und ohne Tongerät gegen die echten Spieldaten.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "audio/sound_table.h"
#include "check.h"
#include "flow/campaign_player.h"
#include "flow/keys.h"
#include "flow/level_play.h"
#include "flow/pointer.h"
#include "flow/script.h"
#include "flow/session.h"
#include "flow/sound_sink.h"
#include "gfx/surface.h"
#include "scene/sprite_cache.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

std::string num(long long v) {
    return std::to_string(v);
}

bool starts_with(const std::string& s, const std::string& p) {
    return s.compare(0, p.size(), p) == 0;
}

// Zeichnet alle Aufrufe auf, statt Ton auszugeben.
class RecordingSink : public SoundSink {
public:
    struct Play {
        std::string path;
        float volume = 0, pan = 0;
        bool loop = false;
    };
    std::vector<Play> plays;
    std::vector<std::pair<std::string, std::string>> musics;
    int stops = 0, stop_alls = 0;

    Handle play(const std::string& path, float volume, float pan, bool loop) override {
        plays.push_back({path, volume, pan, loop});
        return Handle(plays.size());
    }
    void stop(Handle) override { ++stops; }
    void set_volume(Handle, float) override {}
    void stop_all() override { ++stop_alls; }
    void music(const std::string& intro, const std::string& theme) override { musics.emplace_back(intro, theme); }

    bool played(const std::string& prefix) const {
        for (const Play& p : plays)
            if (starts_with(p.path, prefix)) return true;
        return false;
    }
};

size_t diff_pixels(const Surface& a, const Surface& b) {
    size_t d = 0;
    for (size_t i = 0; i < size_t(a.width()) * size_t(a.height()); ++i)
        if (a.pixels()[i] != b.pixels()[i]) ++d;
    return d;
}

size_t lit_pixels(const Surface& s) {
    size_t n = 0;
    for (size_t i = 0; i < size_t(s.width()) * size_t(s.height()); ++i)
        if (s.pixels()[i] != 0) ++n;
    return n;
}

// Bilder zu 16 ms mit Skript, bis cond() gilt oder max_ms vergangen sind. Liefert die Ablaufzeit danach.
template <class F>
int32_t run_frames(Session& s, ScriptPlayer* script, int32_t& clock, int32_t max_ms, F cond) {
    const int32_t end = clock + max_ms;
    while (clock < end && !cond()) {
        clock += 16;
        SessionInput in;
        if (script) {
            const ScriptFrame f =
                script->frame(clock, [&](const ScriptStep& st, int& x, int& y) { return s.locate(st, x, y); });
            in.pointer = f.pointer;
            in.escape = f.escape;
        }
        s.update(16, in);
    }
    return clock;
}

}  // namespace

GRUNTZ_TEST(integration_backdrop) {
    // Rand ums Menü: unscharfe, halb so helle Kopie des Inhalts, der Inhalt selbst bleibt.
    Surface s(200, 100);
    s.clear(rgb(0, 0, 0));
    s.fill_rect(50, 20, 100, 60, rgb(200, 100, 40));
    s.fill_backdrop(50, 20, 100, 60);
    const uint32_t edge = s.pixels()[0], inside = s.pixels()[size_t(50) * 200 + 100];
    check(edge == rgb(100, 50, 20) && inside == rgb(200, 100, 40),
          "Randfüllung: Ecke halb so hell wie der Inhalt, Inhalt unverändert");
    // Two colours side by side, odd target size: exact samples of the stretched picture.
    Surface two(97, 71);
    two.fill_rect(20, 10, 30, 40, rgb(250, 130, 10));
    two.fill_rect(50, 10, 30, 40, rgb(10, 60, 230));
    two.fill_backdrop(20, 10, 60, 40);
    const auto sample = [&](int x, int y) { return two.pixels()[size_t(y) * 97 + size_t(x)]; };
    check(sample(0, 0) == 0x7d4105 && sample(96, 0) == 0x051e73 && sample(5, 35) == 0x7d4105 &&
              sample(48, 60) == 0x412f3c && sample(96, 70) == 0x051e73,
          "Randfüllung: gestrecktes Bild pixelgenau, links und rechts in ihrer Farbe, dazwischen gemischt");
    Surface full(64, 48);
    full.clear(rgb(9, 9, 9));
    full.fill_backdrop(0, 0, 64, 48);
    check(full.pixels()[0] == rgb(9, 9, 9), "Randfüllung ohne Rand: nichts zu tun");
}

GRUNTZ_TEST(integration_pointer) {
    int x = 0, y = 0;
    // Gebrochen (-integer 0): eine Achse genau 640x480, die andere zeigt mehr.
    ViewFit f = fit_view(1280, 960, 640, 480, kFractionalScale);
    check(f.view_w == 640 && f.view_h == 480 && f.dest_w == 1280 && f.scale == 0, "gebrochen: 1280x960 zeigt 640x480");
    f = fit_view(1920, 1080, 640, 480, kFractionalScale);
    check(f.view_w == 853 && f.view_h == 480, "gebrochen: 1920x1080 zeigt 853x480 (mehr links und rechts)");
    f = fit_view(1124, 1310, 640, 480, kFractionalScale);
    check(f.view_w == 640 && f.view_h == 745, "gebrochen: hohes Fenster 1124x1310 zeigt 640x745 (mehr oben und unten)");
    // Ganzzahlig: Faktor nach der 10-%-Regel, Bild = Fenster / Faktor aufgerundet, füllt das Fenster.
    f = fit_view(1280, 960, 640, 480, kIntegerScale);
    check(f.scale == 2 && f.view_w == 640 && f.view_h == 480 && f.dest_x == 0 && f.dest_w == 1280,
          "ganzzahlig: 1280x960 ist Faktor 2, 640x480");
    f = fit_view(1920, 1080, 640, 480, kIntegerScale);
    check(f.scale == 2 && f.view_w == 960 && f.view_h == 540,
          "ganzzahlig: 1920x1080 ist Faktor 2 (2,25 abgerundet), 960x540");
    f = fit_view(3840, 2160, 640, 480, kIntegerScale);
    check(f.scale == 4 && f.view_w == 960 && f.view_h == 540,
          "ganzzahlig: 3840x2160 (4,5) bleibt Faktor 4, weil 5 die Höhe um mehr als 10 % überschreitet");
    f = fit_view(1200, 900, 640, 480, kIntegerScale);
    check(f.scale == 2 && f.view_w == 600 && f.view_h == 450,
          "ganzzahlig: 1200x900 (1,875) rundet auf 2, 640x480 nur um 6 % beschnitten (600x450)");
    f = fit_view(1201, 901, 640, 480, kIntegerScale);
    check(f.view_w == 601 && f.dest_w == 1202 && f.dest_x == 0,
          "ganzzahlig: ungerades Fenster, überstehende Pixel am Rand");
    f = fit_view(2000, 855, 640, 480, kIntegerScale);
    check(f.scale == 0 && f.view_h == 480,
          "ganzzahlig: 2000x855 (1,78) wäre Faktor 1 und viel zu klein, darum gebrochen (Höhe genau 480)");
    f = fit_view(500, 400, 640, 480, kIntegerScale);
    check(f.scale == 0 && f.view_w == 640 && f.view_h == 512,
          "Fenster kleiner als 640x480: gebrochen, trotzdem 640 breit");
    // Maus: Fensterpixel über dest auf Bildpixel.
    f = fit_view(1280, 960, 640, 480, kIntegerScale);
    window_to_surface(641, 481, f, x, y);
    check(x == 320 && y == 240, "Maus: Fenster (641, 481) bei Faktor 2 ist Bildpunkt (320, 240)");
    window_to_surface(1279, 959, f, x, y);
    check(x == 639 && y == 479, "Maus: rechte untere Fensterecke bleibt im Bild");
    window_to_surface(-1, 5, f, x, y);
    check(x == -1 && y == -1, "unbekannte Maus bleibt unbekannt");
    surface_to_world(100, 50, 300, 200, x, y);
    check(x == 400 && y == 250, "Bildpunkt + Kamera = Weltpixel");

    PointerTracker t;
    PointerInput in;
    in.x = 10;
    in.y = 10;
    in.left = true;
    check(t.update(in).empty(), "beim Start gedrückte Taste zählt nicht");
    in.left = false;
    t.update(in);
    in.left = true;
    t.update(in);
    in.x = 12;  // kleine Bewegung bleibt ein Klick
    t.update(in);
    in.left = false;
    std::vector<PointerAction> a = t.update(in);
    check(a.size() == 1 && a[0].kind == PointerAction::Kind::Click && a[0].x0 == 10 && a[0].y0 == 10,
          "Drücken und Loslassen mit 2 Pixeln Bewegung: Klick an der Druckstelle");
    in.left = true;
    t.update(in);
    in.x = 60;
    in.y = 80;
    t.update(in);
    check(t.dragging(), "Ziehen über 4 Pixel: Rahmen läuft");
    in.left = false;
    in.shift = true;
    a = t.update(in);
    check(a.size() == 1 && a[0].kind == PointerAction::Kind::Box && a[0].x0 == 12 && a[0].y0 == 10 && a[0].x1 == 60 &&
              a[0].y1 == 80 && a[0].shift,
          "Loslassen nach Ziehen: Rahmen (12,10)-(60,80) mit Umschalt");
    in.right = true;
    a = t.update(in);
    check(a.size() == 1 && a[0].kind == PointerAction::Kind::RightClick && a[0].x0 == 60,
          "Rechtsklick löst beim Drücken aus");
    check(t.update(in).empty(), "gehaltene rechte Taste löst nicht erneut aus");
}

GRUNTZ_TEST(integration_script) {
    const std::vector<ScriptStep> s =
        parse_script("t=500:rclick 600 400; +250:shot a.bmp ;t=1000:drag 1 2 3 4; button QUICKSTART; quit");
    check(s.size() == 5, "5 Schritte gelesen");
    check(s[0].kind == ScriptStep::Kind::RightClick && s[0].time_ms == 500 && s[0].v[0] == 600 && s[0].v[1] == 400,
          "t=500:rclick 600 400");
    check(s[1].kind == ScriptStep::Kind::Shot && s[1].time_ms == 750 && s[1].text == "a.bmp",
          "+250:shot a.bmp nach 750 ms");
    check(s[2].kind == ScriptStep::Kind::Drag && s[2].v[3] == 4 && s[3].time_ms == 1000 && s[3].text == "QUICKSTART" &&
              s[4].kind == ScriptStep::Kind::Quit,
          "drag mit 4 Werten, Schritte ohne Zeit erben die vorige");
    int errors = 0;
    for (const char* bad :
         {"t=5:fly 1 2", "t=5:click 1", "t=x:quit", "t=500:quit; t=100:quit", "grunt 0", "click 1 zwei"}) {
        try {
            parse_script(bad);
        } catch (const std::runtime_error&) {
            ++errors;
        }
    }
    check(errors == 6, "6 fehlerhafte Skripte abgelehnt (" + num(errors) + ")");
    const std::vector<ScriptStep> c = parse_script("t=7500:grunt,1;+300:rtile,19,15;+600:shot,a.bmp");
    check(c.size() == 3 && c[0].v[0] == 1 && c[1].time_ms == 7800 && c[1].v[1] == 15 && c[2].text == "a.bmp",
          "Komma statt Leerzeichen (Befehlszeile ohne Anführungszeichen)");

    // Abspielen: Rechtsklick = hinfahren, drücken, loslassen in drei Bildern; danach die Bildaufnahme.
    ScriptPlayer p(parse_script("t=100:rclick 600 400; t=100:shot a.bmp; t=200:tile 3 4; t=300:esc"));
    ScriptPlayer::Locator loc = [](const ScriptStep& st, int& x, int& y) {
        x = st.v[0] * 32 + 16;
        y = st.v[1] * 32 + 16;
        return st.kind == ScriptStep::Kind::Tile;
    };
    std::vector<ScriptFrame> f;
    for (int32_t t = 0; t <= 400; t += 20) f.push_back(p.frame(t, loc));
    check(f[4].pointer.x == -1 && !f[4].pointer.right, "vor 100 ms keine Maus");
    check(f[5].pointer.x == 600 && !f[5].pointer.right && f[6].pointer.right && !f[7].pointer.right,
          "100 ms: hinfahren, drücken, loslassen in drei Bildern");
    check(f[8].shots.size() == 1 && f[8].shots[0] == "a.bmp", "danach die Bildaufnahme");
    check(f[10].pointer.x == 3 * 32 + 16 && f[11].pointer.left && !f[12].pointer.left,
          "tile 3 4: Klick auf die Kachelmitte");
    check(f[15].escape && !f[16].escape && f[16].pointer.x == 3 * 32 + 16, "esc: ein Bild gedrückt, Maus bleibt");
    check(p.done(), "Skript abgearbeitet");
}

GRUNTZ_TEST(integration_sound_position) {
    float v = 0, pan = 0;
    sound_position(320, 240, 0, 0, 640, 480, v, pan);
    check(v == 1.0f && pan > -0.01f && pan < 0.01f, "Bildmitte: volle Lautstärke, Mitte");
    sound_position(10, 240, 0, 0, 640, 480, v, pan);
    check(v == 1.0f && pan < -0.6f, "linker Rand: voll, links");
    sound_position(640 + 160, 240, 0, 0, 640, 480, v, pan);
    check(v > 0.45f && v < 0.55f && pan == 0.7f, "eine Viertelbildbreite rechts außerhalb: halbe Lautstärke, rechts");
    sound_position(2000, 240, 0, 0, 640, 480, v, pan);
    check(v == 0.0f, "weit außerhalb: still");
    const WwdRect r{0, 0, 1000, 1000};
    check(ambient_rect_volume(0.2f, r, 500, 500) > 0.199f, "Ambient in der Rechteckmitte: volle Stärke");
    check(ambient_rect_volume(0.2f, r, 1500, 500) == 0.0f, "Ambient außerhalb des Rechtecks: still");
    check(ambient_rect_volume(0.2f, WwdRect{}, 1500, 500) > 0.199f, "Ambient ohne Rechteck: überall gleich");
}

GRUNTZ_TEST_DATA(integration_view_size_change) {
    const GameData data(game_dir);
    LevelPlay play(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr);  // Level 1: 1024x1024 Pixel
    play.set_camera(200, 300);
    play.set_view_size(800, 480);
    check(play.cam_x() == 120 && play.cam_y() == 300,
          "Bild breiter: Bildmitte bleibt (Kamera " + num(play.cam_x()) + ", " + num(play.cam_y()) + ")");
    play.set_view_size(1400, 600);
    check(play.cam_x() == -188 && play.cam_y() == 300 - 60,
          "Bild breiter als das Level: Level waagerecht mittig (Kamera " + num(play.cam_x()) + ", " +
              num(play.cam_y()) + ")");
    play.update(500, LevelInput());
    check(play.cam_x() == -188, "Level mittig bleibt beim Aktualisieren stehen");
}

GRUNTZ_TEST_DATA(integration_target_marker) {
    const GameData data(game_dir);
    // Lichtbild: Farbe vom Code, Farbindex als Deckkraft (Dizgruntled rez/getImageRez.ts).
    SpriteCache cache(data);
    const SpriteClip* clip = cache.clip("GAME/IMAGEZ/LIGHTING/TARGETCURSOR", "GAME/ANIZ/TARGETCURSOR.ANI", "#00AA00");
    const Sprite* s = clip ? clip->first() : nullptr;
    size_t soft = 0, other_color = 0;
    if (s)
        for (size_t i = 0; i < s->pixels.size(); ++i) {
            soft += s->alpha[i] > 0 && s->alpha[i] < 255;
            other_color += s->opaque[i] && s->pixels[i] != rgb(0, 0xaa, 0);
        }
    check(s && s->alpha.size() == s->pixels.size() && soft > 0 && other_color == 0,
          "TARGETCURSOR als Lichtbild: grün, " + num(soft) + " halbdurchsichtige Pixel");

    LevelPlay play(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr);
    play.update(7000, LevelInput());  // Eintritt der eigenen Grunts abwarten
    int x = 0, y = 0;
    play.tile_screen(19, 15, x, y);
    LevelInput in;
    in.pointer.x = x;
    in.pointer.y = y;
    play.update(16, in);
    const size_t before = play.view().effect_count();
    in.pointer.right = true;
    play.update(16, in);
    check(play.view().effect_count() == before, "Rechtsklick ohne Auswahl: keine Zielmarke");
    in.pointer.right = false;
    play.update(16, in);
    for (const GruntInfo& g : play.game().grunts())
        if (g.team == 0 && g.alive) {
            play.game().select(g.id);
            break;
        }
    play.tile_screen(19, 15, in.pointer.x, in.pointer.y);
    in.pointer.right = true;
    play.update(16, in);
    check(play.view().effect_count() == before + 1, "Rechtsklick mit Auswahl: Zielmarke auf der Kachel");
    Surface shot(640, 480);  // Zeichnen mit Lichtbild (Mischung je Pixel) einmal durchlaufen
    play.draw(shot);
}

GRUNTZ_TEST_DATA(integration_level_view_changes) {
    const GameData data(game_dir);
    LevelPlay play(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, nullptr);
    LevelView& view = play.view();
    Game& game = play.game();
    play.update(7000, LevelInput());  // Eintritt der eigenen Grunts abwarten

    // Kachelwechsel der Logik kommt in der Ansicht an.
    const int32_t before = view.tile(18, 15);
    game.set_tile(TilePos{18, 15}, 1);
    play.update(16, LevelInput());
    check(view.tile(18, 15) == 1 && game.tile(TilePos{18, 15}) == 1,
          "set_tile (18,15) von " + num(before) + " auf 1: Logik und Ansicht gleich");

    // Effekt: einmal abspielen, nach seiner Dauer weg.
    Surface s(640, 480);
    check(view.add_effect("AREA1/ANIZ/ROCKBREAK", "AREA1/IMAGEZ/ROCKBREAK", 500, 400, int32_t(game.time_ms())),
          "Effekt AREA1/ANIZ/ROCKBREAK ladbar");
    play.draw(s);
    check(view.effect_count() == 1, "Effekt läuft");
    play.update(10000, LevelInput());
    play.draw(s);
    check(view.effect_count() == 0, "Effekt nach seiner Dauer entfernt");

    // Münze aufheben: Objekt verschwindet, Pose zeigt GRUNTZ/ANIZ/PICKUPS/COIN.
    int32_t id = 0;
    for (const GruntInfo& g : game.grunts())
        if (g.team == 0 && g.tile == (TilePos{15, 14})) id = g.id;
    Game::Item coin;
    for (const Game::Item& it : game.items())
        if (it.item == "COIN") coin = it;
    check(id != 0 && coin.id != 0, "Startgrunt und sichtbare Münze in LEVEL1 gefunden");
    const uint64_t bad = kTraitNogo | kTraitSolid | kTraitWater | kTraitDeath | kTraitHole | kTraitPain | kTraitArrow;
    bool placed = false;
    for (int dy = -1; dy <= 1 && !placed; ++dy)
        for (int dx = -1; dx <= 1 && !placed; ++dx) {
            const TilePos n{coin.tile.x + dx, coin.tile.y + dy};
            if ((dx || dy) && !(game.traits(n) & bad) && game.grunt_at(n) == 0) placed = game.place_grunt(id, n);
        }
    check(placed, "Grunt neben die Münze gestellt");
    game.select(id);
    check(game.command_move(tile_center(coin.tile.x), tile_center(coin.tile.y)), "Laufbefehl auf die Münze");
    bool item_pose = false, coin_anim = false;
    for (int t = 0; t < 2000 && !item_pose; t += 16) {
        play.update(16, LevelInput());
        for (const GruntPose& p : play.poses()) {
            if (p.id != id || p.action != GruntAction::Item) continue;
            item_pose = true;
            const GruntRenderer::Resolved& r = view.grunts().resolve(p);
            coin_anim = p.tool == "COIN" && r.clip && r.ani == "GRUNTZ/ANIZ/PICKUPS/COIN.ANI" && !r.fallback;
        }
    }
    check(item_pose && coin_anim, "Aufheben: Pose Item mit GRUNTZ/ANIZ/PICKUPS/COIN.ANI ohne Rückfall");
    check(view.object_hidden(coin.wwd_index), "aufgehobene Münze ist in der Ansicht ausgeblendet");
    play.update(2000, LevelInput());
    bool normal = false;
    for (const GruntPose& p : play.poses())
        if (p.id == id) normal = p.tool == "NORMAL" && p.action != GruntAction::Item;
    check(normal, "nach dem Aufheben wieder NORMAL");
    check(play.booty().coins == 1 && play.booty().coins_total == 3 && play.booty().letters_total == 1,
          "Booty: 1 von 3 Münzen (1 sichtbar, 2 verdeckt), 1 Geheimbuchstabe im Level");
}

GRUNTZ_TEST_DATA(integration_session_flow) {
    const GameData data(game_dir);
    RecordingSink sink;
    Session s(data, 640, 480, &sink);
    Surface screen(640, 480);
    int32_t clock = 0;
    check(s.mode() == Session::Mode::Frontend && s.frontend().state() == Frontend::State::Attract,
          "Start: Titelbilder");

    ScriptPlayer menu(parse_script("t=100:click 320 240; t=400:button SINGLEPLAYER; t=700:button QUICKSTART"));
    run_frames(s, &menu, clock, 5000, [&] { return s.mode() == Session::Mode::Level; });
    check(s.mode() == Session::Mode::Frontend && s.frontend().loading_waits() && s.levels_started() == 0,
          "Quick Start: Ladebildschirm wartet auf Klick oder Taste");
    ScriptPlayer go(parse_script("t=" + num(clock + 50) + ":click 320 240"));
    run_frames(s, &go, clock, 1000, [&] { return s.mode() == Session::Mode::Level; });
    check(s.mode() == Session::Mode::Level && s.levels_started() == 1 && s.level()->path() == "AREA1/WORLDZ/LEVEL1.WWD",
          "Titel -> Hauptmenü -> Single Player -> Quick Start -> Laden -> Klick -> Level 1 nach " + num(clock) + " ms");
    if (!s.level()) return;
    bool menu_music = false, level_music = false;
    for (const auto& m : sink.musics) {
        if (m.second == "STATEZ/MENU/SOUNDZ/MENU.WAV") menu_music = true;
        if (m.first == "AREA1/MIDIZ/INTRO0.XMI" && m.second == "AREA1/MIDIZ/AMBIENT0.XMI") level_music = true;
    }
    check(menu_music && level_music, "Musik: Menü als WAV, im Level AREA1 INTRO0 dann AMBIENT0 (XMI)");
    check(sink.played("STATEZ/MENU/SOUNDZ/ACTIVATE"), "Menütöne aus Frontend::take_sounds");

    // Eintritt (6370 ms) abwarten, dann Grunt 1 wählen und per Rechtsklick laufen lassen.
    run_frames(s, nullptr, clock, 7000, [] { return false; });
    LevelPlay& lp = *s.level();
    int32_t id = 0;
    for (const GruntInfo& g : lp.game().grunts())
        if (g.team == 0 && g.tile == (TilePos{15, 14})) id = g.id;
    GruntPose start;
    for (const GruntPose& p : lp.poses())
        if (p.id == id) start = p;
    s.draw(screen);
    const Surface before = screen;
    check(lit_pixels(screen) > 200000, "Level 1 gezeichnet (" + num(lit_pixels(screen)) + " Pixel nicht schwarz)");
    // ANI-Ereignistöne: im Leerlauf blinzeln die Grunts (GRUNTZ_NORMALGRUNT_EYEBLINK in IDLE-ANIs, belegt am Archiv).
    check(lp.animation_sounds() > 0 && sink.played("GRUNTZ/SOUNDZ/NORMALGRUNT/"),
          "ANI-Ereignistöne der Grunts im Leerlauf (" + num(lp.animation_sounds()) + ")");
    sink.plays.clear();
    ScriptPlayer cmd(parse_script("t=" + num(clock + 50) + ":grunt 1; +200:rtile 19 15"));
    bool walked = false;
    run_frames(s, &cmd, clock, 400, [] { return false; });
    const std::vector<int32_t> sel = lp.game().selection();
    check(sel.size() == 1 && sel[0] == id, "Skript \"grunt 1\": Startgrunt ausgewählt");
    check(sink.played("VOICES/ACKNOWLEDGE/SELECTGRUNT"), "Stimme bei Auswahl (Game::take_events -> SoundSink)");
    run_frames(s, nullptr, clock, 4000, [&] {
        for (const GruntPose& p : lp.poses())
            if (p.id == id && p.action == GruntAction::Walk) walked = true;
        GruntInfo i;
        return walked && lp.game().grunt(id, i) && !i.busy;
    });
    GruntInfo info;
    lp.game().grunt(id, info);
    check(walked && info.tile == (TilePos{19, 15}), "Rechtsklick auf (19,15): Grunt läuft (Pose Walk) und kommt an");
    check(sink.played("VOICES/ACKNOWLEDGE/GOODCOMMAND"), "Stimme beim Laufbefehl");
    s.draw(screen);
    check(diff_pixels(before, screen) > 1000,
          "Bild nach dem Laufen anders (" + num(diff_pixels(before, screen)) + " Pixel)");
    GruntPose end;
    for (const GruntPose& p : lp.poses())
        if (p.id == id) end = p;
    check(end.x == start.x + 4 * 32 && end.y == start.y + 32 && end.color == "ORANGE",
          "Pose am Ziel, Spielerfarbe ORANGE");

    // Esc fragt nach; "No" und ein zweites Esc lassen das Level weiterlaufen.
    ScriptPlayer esc(parse_script("t=" + num(clock + 50) + ":esc"));
    run_frames(s, &esc, clock, 200, [] { return false; });
    check(s.mode() == Session::Mode::Level && lp.quit_dialog(), "Esc im Level: Rückfrage \"Quit, are you sure?\"");
    const uint32_t asked = lp.game().time_ms();
    // Gesperrt ist solange alles andere: ein Klick auf einen Reiter tut nichts.
    int tx = 0, ty = 0;
    lp.side_bar()->button_center("TAB:STATZTAB", lp.play_w(), tx, ty);
    ScriptPlayer tab(parse_script("t=" + num(clock + 50) + ":click " + num(tx) + " " + num(ty)));
    run_frames(s, &tab, clock, 500, [] { return false; });
    check(lp.side_bar()->tab() == SideBar::Tab::Game && lp.quit_dialog() && lp.game().time_ms() == asked,
          "Rückfrage offen: Spiel steht, Reiter gesperrt");
    ScriptPlayer no(parse_script("t=" + num(clock + 50) + ":button NO"));
    run_frames(s, &no, clock, 500, [] { return false; });
    check(s.mode() == Session::Mode::Level && !lp.quit_dialog() && lp.game().time_ms() > asked, "No: weiter im Level");
    ScriptPlayer twice(parse_script("t=" + num(clock + 50) + ":esc; +300:esc"));
    run_frames(s, &twice, clock, 600, [] { return false; });
    check(s.mode() == Session::Mode::Level && !lp.quit_dialog(), "Esc, Esc: Rückfrage wieder zu");
    // Yes: zurück zur Levelwahl von Gebiet 1, Tasten danach erst nach dem Loslassen.
    ScriptPlayer yes(parse_script("t=" + num(clock + 50) + ":esc; +300:button YES"));
    run_frames(s, &yes, clock, 800, [] { return false; });
    check(s.mode() == Session::Mode::Frontend && s.frontend().state() == Frontend::State::Menu &&
              s.frontend().page() == Frontend::Page::Area && s.frontend().area() == 1,
          "Yes: zurück zur Levelwahl Gebiet 1");
    check(sink.stop_alls > 0, "Leveltöne beim Verlassen gestoppt");
    s.draw(screen);
    check(lit_pixels(screen) > 10000, "Menü gezeichnet");
}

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
        run_frames(s, nullptr, clock, ms, [] { return false; });
    }
    bool to_dialog() {
        run_frames(s, nullptr, clock, 15000, [&] { return s.level()->lost_dialog(); });
        return s.level() && s.level()->lost_dialog();
    }
    void script(const std::string& steps) {
        ScriptPlayer player(parse_script("t=" + num(clock + 50) + ":" + steps));
        run_frames(s, &player, clock, 600, [] { return false; });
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
    run_frames(t.s, nullptr, t.clock, 10000, [&] { return level.state() == GameState::Lost; });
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
        run_frames(t.s, nullptr, t.clock, 20000, [&] { return t.s.level()->state() == GameState::Lost; });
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
    run_frames(t.s, nullptr, t.clock, 10000, [&] { return level.state() == GameState::Lost; });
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
    run_frames(s, nullptr, clock, 200, [] { return false; });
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
    run_frames(s, nullptr, clock, 15000, [&] { return s.level()->lost_dialog(); });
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
    run_frames(s, &statz, clock, 600, [] { return false; });
    check(s.frontend().state() == Frontend::State::Booty && s.last_booty().battle, "Statz: the statistics");
}

GRUNTZ_TEST_DATA(integration_lost_booty) {
    LostLevel t(game_dir);
    const GameData& data = t.data;
    RecordingSink& sink = t.sink;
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
    run_frames(s, &click, clock, 3500, [&] { return s.frontend().state() == Frontend::State::Menu; });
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

GRUNTZ_TEST_DATA(integration_tool_use) {
    // Gauntletz auf einen Fels: Werkzeugpose ITEM.ANI, Schwungton nur einmal (Logik und ANI-Ereignis nennen ihn beide),
    // danach Felsbruch als Effekt in der Ansicht und neue Kachel.
    const GameData data(game_dir);
    RecordingSink sink;
    LevelPlay play(data, "AREA1/WORLDZ/LEVEL1.WWD", 640, 480, &sink);
    Game& game = play.game();
    play.update(7000, LevelInput());
    int32_t id = 0;
    for (const GruntInfo& g : game.grunts())
        if (g.team == 0 && g.tile == (TilePos{15, 14})) id = g.id;
    const uint64_t bad =
        kTraitNogo | kTraitSolid | kTraitWater | kTraitDeath | kTraitHole | kTraitPain | kTraitArrow | kTraitBreak;
    TilePos rock{-1, -1}, stand{-1, -1};
    for (int32_t y = 1; y + 1 < game.tiles_y() && rock.x < 0; ++y)
        for (int32_t x = 1; x + 1 < game.tiles_x() && rock.x < 0; ++x) {
            if (!(game.traits(TilePos{x, y}) & kTraitBreak) || (game.traits(TilePos{x, y}) & kTraitGiantRock)) continue;
            for (const TilePos n : {TilePos{x + 1, y}, TilePos{x - 1, y}, TilePos{x, y + 1}, TilePos{x, y - 1}})
                if (rock.x < 0 && !(game.traits(n) & bad) && game.grunt_at(n) == 0) {
                    rock = TilePos{x, y};
                    stand = n;
                }
        }
    check(rock.x >= 0 && game.give_tool(id, "GAUNTLETZ") && game.place_grunt(id, stand),
          "Fels (" + num(rock.x) + "," + num(rock.y) + ") gefunden, Grunt mit Gauntletz daneben");
    const int32_t before = play.view().tile(rock.x, rock.y);
    game.select(id);
    sink.plays.clear();
    check(game.command_use(tile_center(rock.x), tile_center(rock.y)), "Werkzeugbefehl auf den Fels");
    bool use_pose = false, effect = false;
    std::string swing_times;
    for (int t = 0; t < 3000; t += 16) {
        const size_t n = sink.plays.size();
        play.update(16, LevelInput());
        for (size_t k = n; k < sink.plays.size(); ++k)
            if (sink.plays[k].path.find("USEGAUNTLETSWING") != std::string::npos) swing_times += " " + num(t);
        for (const GruntPose& p : play.poses())
            if (p.id == id && p.action == GruntAction::UseItem)
                use_pose = use_pose || play.view().grunts().resolve(p).ani == "GRUNTZ/ANIZ/GAUNTLETZGRUNT/ITEM.ANI";
        effect = effect || play.view().effect_count() > 0;
    }
    check(use_pose, "Pose UseItem zeigt GAUNTLETZGRUNT/ITEM.ANI (USE-ITEM gibt es dort nicht)");
    // ITEM.ANI läuft während der 1800 ms in Schleife, der Schwung liegt auf Bild 1 (belegt im Log): je Durchlauf ein
    // Ton, keiner doppelt aus Logik und ANI.
    check(swing_times == " 144 1184", "Schwungton je Durchlauf von ITEM.ANI einmal, bei" + swing_times + " ms");
    check(effect && sink.played("AREA1/SOUNDZ/ROCKBREAK"), "Felsbruch: Effekt in der Ansicht und Ton");
    check(play.view().tile(rock.x, rock.y) != before && play.view().tile(rock.x, rock.y) == game.tile(rock),
          "Kachel des Felses gewechselt (" + num(before) + " -> " + num(play.view().tile(rock.x, rock.y)) + ")");

    // Schaufel auf einen Erdhügel (wie game_shovel_digs): Grabton aus dem ANI-Ereignis, Erde als Effekt.
    const TilePos hole{stand.x + (rock.x - stand.x), stand.y + (rock.y - stand.y)};
    game.give_tool(id, "SHOVEL");
    game.set_tile(hole, 195);         // Erdhügel (FHOLE)
    play.update(8000, LevelInput());  // Ausdauer nach den Gauntletz erholt sich
    sink.plays.clear();
    check(game.command_use(tile_center(hole.x), tile_center(hole.y)), "Schaufel auf Erdhügel");
    int digs = 0;
    bool dirt = false;
    std::string shovel_ani;
    for (int t = 0; t < 4500; t += 16) {
        play.update(16, LevelInput());
        dirt = dirt || play.view().effect_count() > 0;
        for (const GruntPose& p : play.poses())
            if (p.id == id && p.action == GruntAction::UseItem) shovel_ani = play.view().grunts().resolve(p).ani;
    }
    for (const RecordingSink::Play& p : sink.plays)
        if (p.path.find("SHOVELGRUNTUI1") != std::string::npos) ++digs;
    check(
        digs >= 1 && dirt && play.view().tile(hole.x, hole.y) == 196,
        "Schaufel (" + shovel_ani + "): " + num(digs) + " Grabtöne aus dem ANI-Ereignis, Erde als Effekt, Loch (196)");
}

namespace {
bool enabled(const Frontend& f, const std::string& id) {
    for (const Frontend::ButtonInfo& b : f.buttons())
        if (b.id == id) return b.enabled;
    return false;
}
}  // namespace

// Flow | Unlock levels and areas (Karte 3262): ohne Spielstand nur Level 1 (Training immer), ein Sieg schaltet das
// nächste frei, mit Level 4 das nächste Gebiet; progress.ini wird gelesen, Schnellstart nimmt das höchste freie Level.
GRUNTZ_TEST_DATA(flow_unlock_levels) {
    const GameData data(game_dir);
    const char* tmp = std::getenv("TEMP");
    const std::string file = std::string(tmp ? tmp : ".") + "/re-gruntz-progress-test.ini";
    std::remove(file.c_str());
    Session s(data, 640, 480, nullptr);
    s.set_progress_file(file);
    Frontend& f = s.frontend();
    f.jump_to("questz");
    check(enabled(f, "TRAINING") && enabled(f, "AREA1") && !enabled(f, "AREA2"),
          "ohne Spielstand: Training und Gebiet 1");
    f.jump_to("area1");
    check(enabled(f, "STAGE1") && !enabled(f, "STAGE2"), "Gebiet 1: nur Level 1");
    check(f.level_won("AREA1/WORLDZ/LEVEL1.WWD") && f.unlocked() == 2, "Sieg in Level 1 schaltet Level 2 frei");
    f.level_won("AREA1/WORLDZ/LEVEL4.WWD");
    f.jump_to("questz");
    check(enabled(f, "AREA2") && !enabled(f, "AREA3"), "Sieg in Level 4: Gebiet 2 frei");
    FILE* out = std::fopen(file.c_str(), "wb");
    check(out != nullptr, "progress.ini schreibbar");
    if (!out) return;
    std::fputs("unlocked = 6\n", out);
    std::fclose(out);
    Session t(data, 640, 480, nullptr);
    t.set_progress_file(file);
    std::remove(file.c_str());
    check(t.frontend().unlocked() == 6, "progress.ini: Level 1 bis 6 frei");
    t.frontend().set_loading_auto_ms(0);  // der Ladebildschirm selbst ist anderswo geprüft
    ScriptPlayer quick(parse_script("t=100:click 320 240; t=400:button SINGLEPLAYER; t=700:button QUICKSTART"));
    int32_t clock = 0;
    run_frames(t, &quick, clock, 5000, [&] { return t.mode() == Session::Mode::Level; });
    check(t.level() && t.level()->path() == "AREA2/WORLDZ/LEVEL6.WWD", "Schnellstart: Level 6");
}

// Flow | Pause: P hält das Level an (Spielzeit steht), noch einmal P läuft weiter.
GRUNTZ_TEST_DATA(flow_pause) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    SessionInput in;
    for (int t = 0; t < 2000; t += 20) s.update(20, in);
    const uint32_t before = s.level()->game().time_ms();
    in.pause = true;
    s.update(20, in);
    in.pause = false;
    for (int t = 0; t < 2000; t += 20) s.update(20, in);
    const uint32_t paused = s.level()->game().time_ms();
    check(s.paused() && paused - before <= 20, "angehalten: Spielzeit steht (" + num(paused - before) + " ms)");
    in.pause = true;
    s.update(20, in);
    in.pause = false;
    for (int t = 0; t < 1000; t += 20) s.update(20, in);
    check(!s.paused() && s.level()->game().time_ms() - paused >= 980, "weiter: Spielzeit läuft wieder");
}

// Flow | Restart from checkpoint: Game::snapshot sichert den ganzen Spielzustand, restore setzt Grunt, Kachel und
// Zeit zurück; LevelPlay sichert so beim Ereignis Checkpoint (mit Ansicht und Kamera).
GRUNTZ_TEST_DATA(flow_restart_from_checkpoint) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    const SessionInput in;
    for (int t = 0; t < 7000; t += 20) s.update(20, in);
    Game& g = s.level()->game();
    int32_t id = 0;
    TilePos start;
    for (const GruntInfo& i : g.grunts())
        if (i.team == 0 && !id) id = i.id, start = i.tile;
    const auto saved = g.snapshot();
    const uint32_t saved_time = g.time_ms();
    const TilePos distant{start.x + 3, start.y};
    const int32_t old_tile = g.tile(distant);
    g.select(id);
    g.command_move(tile_center(start.x + 2), tile_center(start.y));
    g.set_tile(distant, g.rules().first_tile_of("ROCK"));
    for (int t = 0; t < 3000; t += 20) s.update(20, in);
    GruntInfo moved;
    g.grunt(id, moved);
    check(moved.tile != start, "Grunt ist gelaufen");
    s.level()->game().restore(saved);
    GruntInfo back;
    s.level()->game().grunt(id, back);
    check(
        back.tile == start && s.level()->game().tile(distant) == old_tile && s.level()->game().time_ms() == saved_time,
        "zurück: Grunt am Start, Kachel wie vorher, Zeit " + num(s.level()->game().time_ms()));
    check(!s.restart_from_checkpoint(), "ohne erreichten Kontrollpunkt: kein Zurück über die Session");
}

// Flow | Restart level: Level von vorn, gleicher Pfad, Spielzeit wieder bei 0.
GRUNTZ_TEST_DATA(flow_restart_level) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    SessionInput in;
    for (int t = 0; t < 3000; t += 20) s.update(20, in);
    in.restart = true;
    s.update(20, in);
    in.restart = false;
    check(s.levels_started() == 2 && s.level() && s.level()->path() == "AREA1/WORLDZ/LEVEL1.WWD" &&
              s.level()->game().time_ms() < 100,
          "R: Level 1 neu, Spielzeit " + num(s.level() ? s.level()->game().time_ms() : 9999));
}

// Objects | Ambient sounds (GlobalAmbientSound, Dizgruntled SoundController/SoundView): Dauerschleifen ohne Rechteck
// laufen ab dem Laden, solche mit Rechteck nur, solange die Mitte des Spielfelds darin liegt (am Original gemessen,
// Karte 3521); Geräusche mit Pause spielen nach der Pause einmal, wenn die Bildmitte in ihrem Rechteck liegt.
GRUNTZ_TEST_DATA(feature_ambient_sounds) {
    const GameData data(game_dir);
    size_t loops = 0, timed = 0, levels = 0;
    std::string missing;
    for (int n : {1, 5, 9, 13}) {
        const std::string path = find_level_path(data, std::to_string(n));
        RecordingSink sink;
        LevelPlay lp(data, path, 640, 480, &sink);
        const WwdObject* timed_obj = nullptr;
        std::string loop_path, timed_path;
        for (const WwdObject& o : lp.level().main_plane().objects) {
            if (o.logic != "GlobalAmbientSound") continue;
            const std::string p = ambient_sound_path(lp.area(), o.sound);
            if (o.move_rect.right != 0 && !timed_obj)
                timed_obj = &o, timed_path = p;
            else if (o.move_rect.right == 0 && o.max_x <= o.min_x)
                loop_path = p;
        }
        if (loop_path.empty() && !timed_obj) continue;
        ++levels;
        bool looped = false;
        for (const RecordingSink::Play& p : sink.plays) looped |= p.loop && p.path == loop_path;
        if (!loop_path.empty()) (looped ? ++loops : (missing += " Schleife " + path, 0));
        if (timed_obj) {
            const WwdObject& o = *timed_obj;
            lp.set_camera((o.min_x + o.max_x) / 2 - lp.play_w() / 2, (o.min_y + o.max_y) / 2 - 240);
            for (int t = 0; t < o.move_rect.bottom + 2000; t += 20) lp.update(20, LevelInput());
            bool once = false;
            for (const RecordingSink::Play& p : sink.plays) once |= !p.loop && p.path == timed_path;
            once ? ++timed : (missing += " Pause " + path, 0);
        }
    }
    // Level 3: Wasser-Rechteck (300, 300) bis (1000, 1000), die Startkamera liegt darüber.
    {
        RecordingSink sink;
        LevelPlay lp(data, find_level_path(data, "3"), 640, 480, &sink);
        const auto water = [&sink] {
            size_t n = 0;
            for (const RecordingSink::Play& p : sink.plays) n += p.loop && p.path == "AREA1/SOUNDZ/AMBIENT/WATER";
            return n;
        };
        check(water() == 0, "Schleife mit Rechteck: außerhalb beim Laden nicht angefordert");
        lp.set_camera(300, 300);
        for (int t = 0; t < 200; t += 20) lp.update(20, LevelInput());
        check(water() == 1, "im Rechteck angefordert, und nur einmal");
        const int stops = sink.stops;
        lp.set_camera(300, 0);
        for (int t = 0; t < 200; t += 20) lp.update(20, LevelInput());
        check(water() == 1 && sink.stops > stops, "beim Verlassen gestoppt");
    }
    check(levels >= 2 && missing.empty(), "Umgebungsgeräusche in " + num(levels) + " Leveln: " + num(loops) +
                                              " Schleifen, " + num(timed) + " nach Pause gespielt" + missing);
}

// Sound | Object and tool sounds (Karte 3267): Werkzeugtöne kommen aus den Grunt-ANIs und der Logik (bestehende Fälle
// in test_audio), Levelobjekte und Effekte spielen jetzt auch die Töne ihrer ANI-Ereignisse. Über alle 32 Level an der
// Startkamera, je 6 Sekunden: Objekttöne kommen vor, und jeder gespielte Ton liegt in den Spieldaten.
GRUNTZ_TEST_DATA(feature_object_sounds) {
    const GameData data(game_dir);
    size_t object_sounds = 0, levels_with = 0, missing = 0;
    std::string missing_list;
    for (int n = 1; n <= 32; ++n) {
        RecordingSink sink;
        LevelPlay lp(data, find_level_path(data, std::to_string(n)), 640, 480, &sink);
        for (int t = 0; t < 6000; t += 20) lp.update(20, LevelInput());
        object_sounds += lp.object_sounds();
        levels_with += lp.object_sounds() > 0;
        for (const RecordingSink::Play& p : sink.plays) {
            std::string path = p.path;
            if (path.size() < 4 || path.compare(path.size() - 4, 4, ".WAV") != 0) path += ".WAV";
            if (!data.find(path) && ++missing <= 3) missing_list += " " + path;
        }
    }
    std::printf("     Objekttöne %zu in %zu Leveln\n", object_sounds, levels_with);
    check(object_sounds > 0 && levels_with >= 3,
          "Levelobjekte spielen ANI-Ereignistöne (" + num(object_sounds) + " in " + num(levels_with) + " Leveln)");
    check(missing == 0, "alle gespielten Töne liegen in den Daten (" + num(missing) + " fehlen:" + missing_list + ")");
}
