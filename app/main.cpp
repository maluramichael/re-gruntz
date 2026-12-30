// gruntz.exe: eigenständige Engine für Gruntz (Monolith, 1999).
// Liegt im Spielverzeichnis (neben GRUNTZ.REZ) oder bekommt es per -data <pfad>.
//   gruntz.exe [-data <spielverzeichnis>] [-level 1 | -level AREA1/WORLDZ/LEVEL1] [-menu [ziel[:KNOPF]]]
//              [-res 640x480] [-scale 1] [-mode window|borderless|fullscreen] [-integer 0|1] [-borders blur|black]
//              [-cam <x> <y>] [-quit <sekunden>] [-shot <datei.bmp> [-shot-at <sekunden>]]
//              [-script "<schritte>"] [-grunts | -grunt-gallery] [-music <xmi>] [-sound <wav>]
//              [-host | -join <adresse[:port]>] [-port 28800] [-name <spieler>]
//              [-lobby <host[:port]>|none] [-mods <folder>|none] [-editor [mod]]
// -editor opens the level of -level in the editor and saves the changes as a mod (docs/editor.md, engine/editor). -mods
// names another folder than mods beside the program (docs/modding.md): hidden runs and -solve only use mods with it,
// network games and the showcase never.
// Mehrspieler (docs/module-netz.md): -host öffnet gleich die Lobby (-level wählt die Karte, z. B.
// GAME/MULTI/RUMBLE_IN_THE_ROCKZ), -join tritt einem Spiel bei, -port und -name gelten auch für HOST und JOIN im Menü.
// Im Hintergrundmodus lauscht der Host nur auf 127.0.0.1. Im Netzspiel gilt -speed nicht.
// -res ist die Mindestfläche in Bildpixeln: ein größeres oder anders geformtes Fenster zeigt mehr Welt, gleichmäßig
// skaliert (flow/pointer.h fit_view), ganzzahlig (-integer 1, Vorgabe) oder gebrochen (-integer 0). Ränder ums
// 640x480-Menü: -borders blur|black. Mit -shot oder -script bleibt das Bild genau -res groß.
// gruntz.ini neben der Exe hält window, integer_scale und borders; die Kommandozeile geht vor, Alt+Enter speichert.
// -mode: Fenster (Vorgabe), randlos (Fenster in Bildschirmgröße) oder Vollbild (Bildschirm auf -res umgestellt);
// Alt+Enter schaltet zwischen Fenster und dem Vollbildmodus aus gruntz.ini (fullscreen = borderless|exclusive).
// -background (und -shot, -quit, -script): Hintergrundmodus, siehe core/background.h. Ein Klick fängt die Maus im Bild
// ein, Alt+Tab gibt sie frei (platform/window.h). Ohne Optionen: Titelbilder -> Hauptmenü -> Levelwahl ->
// Ladebildschirm -> Level -> Bootybildschirm -> Levelwahl (engine/flow/session.h). -level springt gleich ins Level,
// -menu an ein Ziel des Menüs (Frontend::jump_to, z. B. "main", "area3", "booty"); mit ":KNOPF" steht die Maus bei
// Bildaufnahmen (-shot) auf diesem Knopf. -script spielt Eingaben und Bildaufnahmen nach Zeit ab (Schreibweise in
// engine/flow/script.h), z. B.
//   -level 1 -script "t=7000:grunt 1; +300:rtile 20 13; +2500:shot lauf.bmp; +100:quit"
// Prüfoptionen ohne Spiellogik (app/preview.cpp): -grunts (Vorschau-Grunts, Paket anim), -grunt-gallery (Prüfbild),
// -music und -sound (Tonmodul, in Schleife).
// Speed-Modus zum Prüfen (Karte 3447): -speed N rechnet N Logikschritte je Bild (Aufnahmen bleiben auf ihrem Tick),
// -headless läuft unsichtbar ohne Bildbremse (braucht -script, -shot, -quit oder -solve), -solve treibt das Startlevel
// per Autopilot zum Sieg (Exitcode 2, wenn nicht), -record/-replay schreibt bzw. spielt den Befehlsstand eines Levels.
// Mit -headless oder -speed zählt -quit in Ablaufzeit statt in Uhrzeit.
// Schaufenster (HANDBUCH.md Abschnitt 31, app/showcase.cpp): -showcase spielt die Kampagne vom Hauptmenü an sichtbar in
// einer Kachel (-showcase-window x,y,b,h in echten Pixeln, ohne Fokus, nie Vollbild, ini weder gelesen noch
// geschrieben), -showcase-speed 1..128 oder max (+ und - im Fenster), -showcase-sound (Ton, nur Originaltempo),
// -showcase-hold (am Ende offen), -showcase-nomusic (ohne Musik). Die Routen liest er aus <exe>/routes
// (flow/campaign_player.h).
// Steuerung im Level: Linksklick wählt einen eigenen Grunt oder benutzt das Werkzeug, Ziehen wählt im Rahmen,
// Umschalt fügt hinzu, Rechtsklick läuft. Pfeiltasten oder Maus am Bildrand scrollen, Esc fragt nach und führt mit
// "Yes" zurück ins Menü. Nach dem Laden wartet der Ladebildschirm auf Klick oder Taste; unbeaufsichtigt (-script,
// -shot, -headless, Hintergrundmodus) geht er nach 2 s von selbst weiter.
#include <algorithm>
#include <cstdlib>
#include <exception>
#include <memory>
#include <string>

#include <re/timeline.h>

#include "app.h"
#include "assets/rez_archive.h"
#include "audio_sink.h"
#include "core/background.h"
#include "core/file.h"
#include "core/log.h"
#include "flow/autopilot.h"
#include "flow/pointer.h"
#include "flow/script.h"
#include "flow/session.h"
#include "flow/start_log.h"
#include "flow/typed_text.h"
#include "gfx/dissolve.h"
#include "gfx/surface.h"
#include "mods/mod_set.h"
#include "platform/win_types.h"
#include "platform/window.h"
#include "re/clock.h"
#include "re/file.h"
#include "scripting/level_mods.h"

namespace gruntz {

// Schritt je Bild bei Skript und Bildaufnahme (feste Zeitbasis statt Uhr).
constexpr int kAutomatedStepMs = 20;

int run_session(const Options& opt, const GameData& data, const ModSet& active_mods) {
    // Skript zuerst lesen: ein Schreibfehler soll vor dem Fenster auffallen.
    std::unique_ptr<ScriptPlayer> script;
    if (!opt.script.empty()) script = std::make_unique<ScriptPlayer>(parse_script(load_script_text(opt.script)));
    if (opt.headless && !script && opt.shot_path.empty() && opt.quit_after <= 0 && !opt.solve)
        throw std::runtime_error("-headless braucht -script, -shot, -quit oder -solve, sonst endet der Lauf nie");

    Surface screen(opt.width, opt.height);
    log_step("window");
    Window window("Gruntz (re-gruntz)", opt.width * opt.scale, opt.height * opt.scale);
    window.set_escape_closes(false);  // Esc: im Level Rückfrage zum Verlassen, im Menü eine Seite zurück
    window.set_fullscreen_size(opt.width, opt.height);
    window.set_fullscreen_mode(opt.fullscreen_mode == "fullscreen" ? Window::Mode::Fullscreen
                                                                   : Window::Mode::Borderless);
    if (opt.mode == "borderless" || opt.mode == "fullscreen")
        window.set_fullscreen_mode(opt.mode == "fullscreen" ? Window::Mode::Fullscreen : Window::Mode::Borderless);
    if (opt.mode == "window" || opt.mode == "windowed") {
    } else if (opt.mode == "borderless")
        window.set_mode(Window::Mode::Borderless);
    else if (opt.mode == "fullscreen")
        window.set_mode(Window::Mode::Fullscreen);
    else
        throw std::runtime_error("unbekannte Darstellung: -mode " + opt.mode);
    Window::Mode saved_mode = window.mode();
    // Darstellung, die das Menü (Reiter Graphics) ändern kann; die Kommandozeile gibt den Anfang vor.
    bool integer_scale = opt.integer_scale, blur_borders = opt.blur_borders;
    const auto mode_index = [](Window::Mode m) {
        return m == Window::Mode::Borderless ? 1 : m == Window::Mode::Fullscreen ? 2 : 0;
    };
    // Hintergrundmodus: kein Ton (core/background.h).
    std::unique_ptr<DeviceSink> sink;
    log_step("sound");
    if (!background_mode() && opt.speed == 1)
        sink = std::make_unique<DeviceSink>(window.handle(), data);  // Zeitraffer stumm
    scripting::LevelMods level_mods(active_mods, data.folder());
    log_step("menu");
    Session session(data, opt.width, opt.height, sink.get());
    if (!active_mods.empty()) session.set_mods(active_mods, &level_mods);
    // The F10 menu never opens in background mode or under the autopilot. A test may ask for it (GRUNTZ_MENU_TEST),
    // and gets the teleporter with it, as such a run reads no options.ini.
    const bool menu_test = background_mode() && std::getenv("GRUNTZ_MENU_TEST");
    session.set_menu_allowed((!background_mode() || menu_test) && !opt.solve);
    session.performance().set_allowed(performance_display_allowed(opt, background_mode()));
    window.set_overlay(&session.performance());
    if (menu_test) {
        GameOptions o = session.frontend().options();
        o.cheats = true;
        session.frontend().set_options(o);
    }
    session.set_blur_borders(opt.blur_borders);
    session.set_net(opt.name, opt.port, background_mode());
    session.set_match_report(opt.match_report);
    // Freigeschaltete Level in progress.ini neben der Exe; Prüfläufe (Hintergrundmodus) haben alles frei.
    if (!background_mode()) session.set_progress_file(path_join(program_directory(), "progress.ini"));
    // Optionen aus dem Menü (Lautstärke, Scrollgeschwindigkeit) in options.ini neben der Exe, ebenso nicht im Prüflauf.
    if (!background_mode()) session.set_options_file(path_join(program_directory(), "options.ini"));
    // Spielstand (Seitenleiste Save/Load, Einzelspieler LOADGAME) in savegame.txt neben der Exe.
    if (!background_mode()) session.set_save_file(path_join(program_directory(), "savegame.txt"));

    // A hidden run reads no options.ini and asks no lobby server, unless it is told to ask one on this computer.
    const std::string& lobby = session.frontend().options().lobby_server;
    session.set_lobby(!opt.lobby.empty() ? opt.lobby : background_mode() ? kNoLobby : lobby);

    std::string hover_button;
    // Beim normalen Start erst Logo und Intro (wie das Original; dort abschaltbar mit "Skip Logo Movies"), nicht im
    // Hintergrundmodus und nicht mit -level oder -menu.
    // Seit Karte 3424 nur, wenn "Skip Intro Movies" aus ist (options.ini, Optionsseite, Launcher) oder -intro dasteht;
    // -skipintro überspringt sie immer. Esc oder Klick überspringt einen laufenden Film.
    const bool net_start = opt.host || !opt.join.empty();
    if (!background_mode() && !net_start && opt.level.empty() && opt.replay.empty() &&
        (!opt.menu || opt.menu_target.empty()) && play_startup_movies(session.frontend().options(), opt.skip_intro))
        session.play_movies({"LOGO", "INTRO"});
    session.set_record_file(opt.record);
    // Scheitert der Netzstart (Port belegt, Adresse unbekannt), zeigt das Menü den Grund.
    if (opt.host) {
        session.host_game(opt.level.empty() ? std::string() : find_level_path(data, opt.level));
    } else if (!opt.join.empty()) {
        session.join_game(opt.join);
    } else if (!opt.replay.empty()) {
        if (!session.load_game_from(opt.replay)) throw std::runtime_error("Aufnahme nicht lesbar: " + opt.replay);
    } else if (!opt.level.empty()) {
        session.start_level(find_level_path(data, opt.level));
        if (opt.cam_set && session.level()) session.level()->set_camera(opt.cam_x, opt.cam_y);
    } else if (opt.menu && !opt.menu_target.empty()) {
        const size_t colon = opt.menu_target.find(':');
        const std::string target = opt.menu_target.substr(0, colon);
        if (colon != std::string::npos) hover_button = opt.menu_target.substr(colon + 1);
        if (!session.jump_to(target)) throw std::runtime_error("unbekanntes Menüziel: " + target);
    }

    int exit_code = 0;
    if (opt.solve) {
        if (!session.level()) throw std::runtime_error("-solve braucht -level oder -replay");
        const SolveResult r = solve_level(*session.level());
        log_line("Autopilot: %s nach %u ms Spielzeit %s", r.won ? "gewonnen" : "NICHT gewonnen", r.game_ms,
                 r.detail.c_str());
        exit_code = r.won ? 0 : 2;
        if (opt.headless && !script && opt.shot_path.empty() && opt.quit_after <= 0) return exit_code;
    }

    // Unbeaufsichtigt (Skript, Bildaufnahme, kopflos): keine echte Maus, damit Bilder nicht vom Mauszeiger abhängen.
    const bool automated = script || !opt.shot_path.empty() || opt.headless;
    // Niemand klickt: der Ladebildschirm darf nicht stehen bleiben.
    if (automated || background_mode()) session.frontend().set_loading_auto_ms(2000);
    const Clock clock;
    double last = clock.seconds();
    // Die eine Zeitquelle (HANDBUCH.md Abschnitt 28): ganze Millisekunden mit Rest, höchstens 100 je Bild nachholen.
    re::Timeline timeline(1000.0, 100);
    int32_t run_ms = 0;  // Ablaufzeit: Summe der Schritte an die Session (Zeitbasis des Skripts)
    bool shot_done = false;
    Dissolve dissolve;  // Bildschirmwechsel im Menü punktweise, nur im bedienten Fenster
    while (window.pump_messages()) {
        const double now = clock.seconds();
        const int due = timeline.due(now - last);
        last = now;
        // Unbeaufsichtigt feste Schritte (HANDBUCH.md Abschnitt 21): dieselbe Szene ergibt dasselbe Bild,
        // unabhängig von der Rechnerlast. -shot-at zählt dann in dieser Ablaufzeit.
        const int ms = automated ? kAutomatedStepMs : due;
        if (opt.quit_after > 0 && !opt.headless && opt.speed == 1 && now > opt.quit_after) break;

        // Bildgröße folgt dem Fenster, -res ist die Mindestfläche. Unbeaufsichtigt bleibt sie fest, damit Bilder und
        // Skriptkoordinaten nicht von der Fenstergröße abhängen.
        ViewFit fit;
        if (automated) {
            fit.view_w = screen.width();
            fit.view_h = screen.height();
            fit.dest_w = window.width();
            fit.dest_h = window.height();
        } else {
            fit = fit_view(window.width(), window.height(), opt.width, opt.height, integer_scale);
            if (fit.view_w != screen.width() || fit.view_h != screen.height()) {
                screen = Surface(fit.view_w, fit.view_h);
                session.set_size(fit.view_w, fit.view_h);
            }
            // Alt+Enter: neue Darstellung merken.
            if (window.mode() != saved_mode) {
                saved_mode = window.mode();
                Options o = opt;
                o.integer_scale = integer_scale;
                o.blur_borders = blur_borders;
                o.mode = saved_mode == Window::Mode::Borderless   ? "borderless"
                         : saved_mode == Window::Mode::Fullscreen ? "fullscreen"
                                                                  : "window";
                o.fullscreen_mode = window.fullscreen_mode() == Window::Mode::Fullscreen ? "fullscreen" : "borderless";
                save_display_settings(o);
            }
            // Maus nur im Level einfangen, im Menü frei.
            window.set_mouse_capture(session.mode() == Session::Mode::Level);
            // Im Level zeichnet die Engine den Mauszeiger selbst (Seitenleiste, Karte 3263).
            window.set_system_cursor(!session.game_cursor());
            session.set_display({mode_index(window.mode()), integer_scale, blur_borders});
        }
        SessionInput in;
        if (script) {
            // Skripteingaben kommen je Logikschritt weiter unten.
        } else if (automated) {
            int x = 0, y = 0;
            if (!hover_button.empty() && session.mode() == Session::Mode::Frontend &&
                session.frontend().button_center(hover_button, x, y)) {
                in.pointer.x = x;
                in.pointer.y = y;
            }
        } else if (window.mouse_seen()) {
            window_to_surface(window.mouse_x(), window.mouse_y(), fit, in.pointer.x, in.pointer.y);
            in.pointer.left = window.mouse_left();
            in.pointer.right = window.mouse_right();
            in.edge_scroll = window.has_focus();
        }
        if (!script) {
            in.pointer.shift = window.key_down(VK_SHIFT);
            in.pointer.ctrl = in.ctrl = window.ctrl_down();
            in.escape = in.escape || window.key_down(VK_ESCAPE);
            in.pause = window.key_down('P');
            in.restart = window.key_down('R');
            in.checkpoint = window.key_down(VK_F9);  // das Original belegt C mit "Auf Gruntz zentrieren" (Karte 3442)
            in.tool_key = window.key_down('T');
            in.toy_key = window.key_down('Y');
            // Pfeiltasten scrollen; A, S, D, F, G wählen die Seiten der Leiste (Hilfe "Hot Keyz").
            in.scroll_left = window.key_down(VK_LEFT);
            in.scroll_right = window.key_down(VK_RIGHT);
            in.scroll_up = window.key_down(VK_UP);
            in.scroll_down = window.key_down(VK_DOWN);
            // Neu gedrückte Tasten dieses Bilds für die Tastenbelegung im Level.
            in.keys = window.take_keys();
            window.set_text_input(session.chat().is_open());
            in.text = window.take_text();
        }

        // Speed-Modus: -speed Logikschritte je Bild. Skript und Aufnahmen hängen am Schritt, nicht am Bild, damit
        // dieselbe Szene bei jedem Tempo dasselbe Bild ergibt.
        bool stop = false;
        const int steps = session.match() ? 1 : opt.speed;  // im Netzspiel bestimmt der Host das Tempo
        for (int i = 0; i < steps && !stop; ++i) {
            run_ms += ms;
            ScriptFrame sf;
            if (script) {
                sf =
                    script->frame(run_ms, [&](const ScriptStep& s, int& x, int& y) { return session.locate(s, x, y); });
                in.pointer = sf.pointer;
                in.escape = sf.escape;
                in.keys = sf.keys;
                in.text = typed_text(sf.keys, sf.pointer.shift);
                in.pointer.ctrl = in.ctrl = sf.ctrl;
                for (const std::string& m : sf.messages) log_line("%s", m.c_str());
                if (sf.camera && session.level()) session.level()->set_camera(sf.cam_x, sf.cam_y);
                for (const ScriptStep& a : sf.actions)
                    if (!session.script_action(a))
                        log_line(a.kind == ScriptStep::Kind::Teleport
                                     ? "Skript: teleport nicht möglich (Grunt läuft oder Kachel belegt)"
                                     : "Skript: give nicht möglich (kein Grunt oder unbekanntes Werkzeug)");
            }
            session.update(ms, in);
            // Reiter Graphics im Menü (F10): Darstellung anwenden und in gruntz.ini merken.
            DisplayChoice choice;
            if (session.take_display_change(choice)) {
                integer_scale = choice.integer_scale;
                blur_borders = choice.blur_borders;
                session.set_blur_borders(blur_borders);
                if (choice.mode != mode_index(window.mode())) {
                    const Window::Mode target = choice.mode == 1   ? Window::Mode::Borderless
                                                : choice.mode == 2 ? Window::Mode::Fullscreen
                                                                   : Window::Mode::Windowed;
                    window.set_fullscreen_mode(target);  // merkt sich nur Vollbildarten
                    window.set_mode(target);
                }
                Options o = opt;
                o.integer_scale = integer_scale;
                o.blur_borders = blur_borders;
                o.mode = choice.mode == 1 ? "borderless" : choice.mode == 2 ? "fullscreen" : "window";
                o.fullscreen_mode = window.fullscreen_mode() == Window::Mode::Fullscreen ? "fullscreen" : "borderless";
                saved_mode = window.mode();
                save_display_settings(o);
            }
            // Tastendrücke gelten einmal, Scrollen nicht N-fach.
            in.keys.clear();
            in.text.clear();
            in.scroll_left = in.scroll_right = in.scroll_up = in.scroll_down = in.edge_scroll = false;

            const bool shot_due = !opt.shot_path.empty() && !shot_done && run_ms / 1000.0 >= opt.shot_at;
            if (!sf.shots.empty() || shot_due) {
                session.draw(screen);
                for (const std::string& path : sf.shots) {
                    screen.save_bmp(path);
                    log_line("Bild gespeichert: %s (Ablaufzeit %d ms, %s)", path.c_str(), run_ms,
                             session.level() ? "Level" : "Menü");
                }
                if (shot_due) {
                    screen.save_bmp(opt.shot_path);
                    log_line("Bild gespeichert: %s (%s)", opt.shot_path.c_str(), session.level() ? "Level" : "Menü");
                    shot_done = true;
                    stop = opt.quit_after <= 0 && !script;
                }
            }
            stop = stop || sf.quit || session.quit() ||
                   ((opt.headless || opt.speed > 1) && opt.quit_after > 0 && run_ms / 1000.0 > opt.quit_after);
        }
        if (stop) break;
        // Mit Netz läuft auch ein unbeaufsichtigter Lauf nicht schneller als die Uhr: Fristen und Züge stimmen sonst
        // nicht mit dem Gegenüber überein.
        if (automated && session.match()) re::sleep_ms(kAutomatedStepMs);
        if (opt.headless) continue;
        session.draw(screen);
        if (!automated) dissolve.apply(screen, session.screen_id(), ms);
        window.present(screen, fit.dest_x, fit.dest_y, fit.dest_w, fit.dest_h);
        re::sleep_ms(10);
    }
    return exit_code;
}

namespace {

int run() {
    const Options opt = parse_options();
    log_open(re::from_ansi(path_join(program_directory(), "gruntz.log")));  // the log takes UTF-8, our paths are ANSI
    log_start(opt.data_dir);
    const std::string mods_dir = mods_folder(opt, background_mode());
    const ModSet active_mods = mods_dir.empty() ? ModSet() : ModSet::load(mods_dir);
    active_mods.log_summary();
    const GameData data = open_archives(opt.data_dir, active_mods.overlay());
    if (opt.preview()) return run_preview(opt, data);
    if (opt.editor) return run_editor(opt, data.without_mods());
    if (opt.showcase) return run_showcase(opt, data);
    return run_session(opt, data, active_mods);
}

}  // namespace
}  // namespace gruntz

#ifdef _WIN32
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
#else
int main(int argc, char** argv) {
    gruntz::set_command_line(argc, argv);
#endif
    try {
        return gruntz::run();
    } catch (const std::exception& ex) {
        gruntz::log_line("Abbruch: %s", ex.what());
        // Unbeaufsichtigte Läufe (-shot, -quit, -script auf dem XP-Testrechner) dürfen nicht an einem Dialog hängen
        // bleiben.
        if (!gruntz::background_mode()) gruntz::show_error_box("gruntz", ex.what());
        return 1;
    }
}
