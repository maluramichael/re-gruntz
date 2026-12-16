// Intro-Filme überspringen (Karte 3424): Einstellung in options.ini, Optionsseite, Startschalter und die Regel, wann
// Logo und Intro beim Start laufen. Der Launcher setzt dieselbe Einstellung (Haken "Skip the logo and intro movies").
#include <cstdio>
#include <cstdlib>
#include <string>

#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "core/game_options.h"
#include "flow/session.h"
#include "frontend/frontend.h"
#include "gfx/surface.h"
#include "os_compat.h"

using namespace gruntz;
using gruntz::test::check;

namespace {
bool press_id(Session& s, const std::string& id) {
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
}  // namespace

// Flow | Cutscenes: Vorgabe an (Filme übersprungen); aus = Original-Modus, Filme laufen; die Startschalter -skipintro
// und -intro gehen vor der Einstellung.
GRUNTZ_TEST(rules_skip_intro_decision) {
    const GameOptions on;  // Vorgabe
    check(on.skip_intro, "Vorgabe: Intro-Filme überspringen an");
    GameOptions off;
    off.skip_intro = false;
    check(!play_startup_movies(on, -1), "Einstellung an, kein Schalter: keine Filme");
    check(play_startup_movies(off, -1), "Einstellung aus (Original-Modus), kein Schalter: Filme laufen");
    check(!play_startup_movies(off, 1), "-skipintro übergeht die Einstellung: keine Filme");
    check(play_startup_movies(on, 0), "-intro übergeht die Einstellung: Filme laufen");
}

// Flow | Cutscenes: options.ini hält die Einstellung (auch die des Launchers), ohne die anderen Werte zu ändern.
GRUNTZ_TEST(feature_skip_intro_ini) {
    const char* t = std::getenv("TEMP");
    const std::string dir = path_join(t ? t : ".", "re-gruntz-test-skipintro");
    _mkdir(dir.c_str());
    const std::string ini = path_join(dir, "options.ini");
    std::remove(ini.c_str());
    GameOptions o;
    read_game_options(ini, o);
    check(o.skip_intro, "ohne Datei: an");
    o.skip_intro = false;
    o.sound = 4;
    check(write_game_options(ini, o), "geschrieben");
    GameOptions back;
    read_game_options(ini, back);
    check(!back.skip_intro && back.sound == 4, "aus und die Lautstärke kommen zurück");
    // Launcher-Weg: lesen, nur skip_intro ändern, schreiben.
    GameOptions l;
    read_game_options(ini, l);
    l.skip_intro = true;
    write_game_options(ini, l);
    GameOptions after;
    read_game_options(ini, after);
    check(after.skip_intro && after.sound == 4, "an gesetzt, Lautstärke bleibt");
    std::remove(ini.c_str());
}

// Menu | Options: vierte Zeile "Skip Intro Movies" mit Knopf ON/OFF.
GRUNTZ_TEST_DATA(feature_menu_skip_intro) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.jump_to("options");
    const SessionInput idle;
    s.update(16, idle);
    check(s.frontend().options().skip_intro, "Vorgabe: ON");
    check(press_id(s, "SKIPINTRO") && !s.frontend().options().skip_intro, "Klick schaltet auf OFF");
    check(press_id(s, "SKIPINTRO") && s.frontend().options().skip_intro, "noch ein Klick: ON");
    bool back = false;
    for (const Frontend::ButtonInfo& b : s.frontend().buttons()) back |= b.id == "BACK" && b.y + b.h <= 480;
    check(back, "BACK liegt noch im Bild");
}

// Menu | Options: auch bei größerer Ansicht (Breitbild) liegt der Klickpunkt auf dem Knopf, der Versatz zählt einmal.
GRUNTZ_TEST_DATA(rules_menu_click_widescreen) {
    const GameData data(game_dir);
    Session s(data, 960, 540, nullptr);
    s.jump_to("options");
    const SessionInput idle;
    s.update(16, idle);
    Surface screen(960, 540);
    s.draw(screen);  // erst das Zeichnen legt den Ursprung der 640x480-Fläche fest
    check(press_id(s, "SKIPINTRO") && !s.frontend().options().skip_intro, "Klick bei 960x540 schaltet um");
}
