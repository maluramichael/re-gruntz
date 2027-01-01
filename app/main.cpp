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
// gruntz.ini neben der Exe hält alle Einstellungen; die Kommandozeile geht vor, Alt+Enter speichert.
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
#include <utility>

#include <re/timeline.h>

#include "app.h"
#include "assets/rez_archive.h"
#include "audio_sink.h"
#include "core/background.h"
#include "core/file.h"
#include "core/log.h"
#include "core/player_files.h"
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
#include "re/os.h"
#include "scripting/level_mods.h"

namespace gruntz {

// Schritt je Bild bei Skript und Bildaufnahme (feste Zeitbasis statt Uhr).
constexpr int kAutomatedStepMs = 20;

// The names in gruntz.ini and behind -mode.
static re::WindowMode window_mode(const std::string& name) {
    if (name == "window" || name == "windowed") return re::WindowMode::Windowed;
    if (name == "borderless") return re::WindowMode::Borderless;
    if (name == "fullscreen") return re::WindowMode::Exclusive;
    throw std::runtime_error("unbekannte Darstellung: -mode " + name);
}

static const char* mode_name(re::WindowMode mode) {
    if (mode == re::WindowMode::Borderless) return "borderless";
    return mode == re::WindowMode::Exclusive ? "fullscreen" : "window";
}

static void set_up_window(Window& window, const Options& opt) {
    window.set_escape_closes(false);  // Esc: in the level the question to leave, in the menu a page back
    window.set_exclusive_size(opt.width, opt.height);
    window.set_fullscreen_mode(opt.fullscreen_mode == "fullscreen" ? re::WindowMode::Exclusive
                                                                   : re::WindowMode::Borderless);
    window.set_fullscreen_mode(window_mode(opt.mode));
    window.set_mode(window_mode(opt.mode));
}

static void set_up_session(Session& session, Window& window, const Options& opt) {
    // The F10 menu never opens in background mode or under the autopilot. A test may ask for it (GRUNTZ_MENU_TEST),
    // and gets the teleporter with it, as such a run reads no settings.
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
    // Progress, menu options and save game (core/player_files.h). Unattended runs have everything unlocked and store
    // nothing.
    if (!background_mode()) {
        const PlayerFiles files = player_files();
        session.set_progress_file(files.progress.path, files.progress.seed);
        session.set_options_file(files.settings.path, files.settings.seed);
        session.set_save_file(files.save.path, files.save.seed);
    }
    // A hidden run reads no settings and asks no lobby server, unless it is told to ask one on this computer.
    const std::string& lobby = session.frontend().options().lobby_server;
    session.set_lobby(!opt.lobby.empty() ? opt.lobby : background_mode() ? kNoLobby : lobby);
}

// Where the session begins: intro movies, a network game, a recording, a level or a menu page. Returns the button the
// mouse stands on for pictures of the menu (-menu target:BUTTON), else empty.
static std::string start_session(Session& session, const Options& opt, const GameData& data) {
    std::string hover_button;
    // A normal start shows logo and intro first (as the original; there "Skip Logo Movies" turns them off), not in
    // background mode and not with -level or -menu. Since card 3424 only when "Skip Intro Movies" is off (gruntz.ini,
    // options page, launcher) or -intro is given; -skipintro always skips them. Esc or a click skips a running movie.
    const bool net_start = opt.host || !opt.join.empty();
    if (!background_mode() && !net_start && opt.level.empty() && opt.replay.empty() &&
        (!opt.menu || opt.menu_target.empty()) && play_startup_movies(session.frontend().options(), opt.skip_intro))
        session.play_movies({"LOGO", "INTRO"});
    session.set_record_file(opt.record);
    // If the network start fails (port taken, address unknown), the menu shows the reason.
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
    return hover_button;
}

namespace {

// The main loop of a session: picture size, input, logic steps, pictures and changes of the display.
class SessionLoop {
public:
    SessionLoop(const Options& opt, Window& window, Session& session, Surface& screen, ScriptPlayer* script,
                std::string hover_button)
        : opt_(opt),
          window_(window),
          session_(session),
          screen_(screen),
          script_(script),
          hover_button_(std::move(hover_button)),
          automated_(script || !opt.shot_path.empty() || opt.headless),
          integer_scale_(opt.integer_scale),
          blur_borders_(opt.blur_borders) {}

    // Unattended (script, picture, headless): no real mouse, so pictures do not depend on the mouse pointer.
    bool automated() const { return automated_; }
    void run();

private:
    void save_display();
    ViewFit fit_frame();
    SessionInput read_input(const ViewFit& fit);
    bool run_steps(int ms, SessionInput& in);  // true: stop
    ScriptFrame play_script(SessionInput& in);
    void apply_display_change();
    bool take_shots(const ScriptFrame& sf);  // true: the picture of -shot is taken and the run ends

    const Options& opt_;
    Window& window_;
    Session& session_;
    Surface& screen_;
    ScriptPlayer* script_ = nullptr;
    const std::string hover_button_;
    const bool automated_ = false;
    // The display the menu (Graphics tab) can change; the command line gives the start.
    bool integer_scale_ = true, blur_borders_ = true;
    int32_t run_ms_ = 0;  // run time: sum of the steps given to the session (time base of the script)
    bool shot_done_ = false;
};

void SessionLoop::save_display() {
    Options o = opt_;
    o.integer_scale = integer_scale_;
    o.blur_borders = blur_borders_;
    o.mode = mode_name(window_.mode());
    o.fullscreen_mode = mode_name(window_.fullscreen_mode());
    save_display_settings(o);
}

// The picture size follows the window, -res is the smallest area. Unattended it stays fixed, so pictures and script
// coordinates do not depend on the window size.
ViewFit SessionLoop::fit_frame() {
    ViewFit fit;
    if (automated_) {
        fit.view_w = screen_.width();
        fit.view_h = screen_.height();
        fit.dest_w = window_.width();
        fit.dest_h = window_.height();
        return fit;
    }
    fit = fit_view(window_.width(), window_.height(), opt_.width, opt_.height, integer_scale_);
    if (fit.view_w != screen_.width() || fit.view_h != screen_.height()) {
        screen_ = Surface(fit.view_w, fit.view_h);
        session_.set_size(fit.view_w, fit.view_h);
    }
    // Alt+Enter: remember the new display.
    if (window_.take_mode_changed()) save_display();
    // Capture the mouse only in the level, free in the menu.
    window_.set_mouse_capture(session_.mode() == Session::Mode::Level);
    // In the level the engine draws the mouse pointer itself (side bar, card 3263).
    window_.set_cursor_hidden(session_.game_cursor());
    session_.set_display({int(window_.mode()), integer_scale_, blur_borders_});
    return fit;
}

// Input of this picture. A script gives its input per logic step instead (play_script).
SessionInput SessionLoop::read_input(const ViewFit& fit) {
    SessionInput in;
    if (script_) return in;
    if (automated_) {
        int x = 0, y = 0;
        if (!hover_button_.empty() && session_.mode() == Session::Mode::Frontend &&
            session_.frontend().button_center(hover_button_, x, y)) {
            in.pointer.x = x;
            in.pointer.y = y;
        }
    } else if (window_.mouse_seen()) {
        window_to_surface(window_.mouse_x(), window_.mouse_y(), fit, in.pointer.x, in.pointer.y);
        in.pointer.left = window_.mouse_left();
        in.pointer.right = window_.mouse_right();
        in.edge_scroll = window_.has_focus();
    }
    in.pointer.shift = window_.key_down(VK_SHIFT);
    in.pointer.ctrl = in.ctrl = window_.ctrl_down();
    in.escape = in.escape || window_.key_down(VK_ESCAPE);
    in.pause = window_.key_down('P');
    in.restart = window_.key_down('R');
    in.checkpoint = window_.key_down(VK_F9);  // the original uses C for "centre on Gruntz" (card 3442)
    in.tool_key = window_.key_down('T');
    in.toy_key = window_.key_down('Y');
    // Arrow keys scroll; A, S, D, F, G choose the pages of the bar (help "Hot Keyz").
    in.scroll_left = window_.key_down(VK_LEFT);
    in.scroll_right = window_.key_down(VK_RIGHT);
    in.scroll_up = window_.key_down(VK_UP);
    in.scroll_down = window_.key_down(VK_DOWN);
    // Keys newly pressed in this picture, for the key bindings in the level.
    in.keys = window_.take_keys();
    window_.set_text_input(session_.chat().is_open());
    in.text = window_.take_text();
    return in;
}

ScriptFrame SessionLoop::play_script(SessionInput& in) {
    ScriptFrame sf =
        script_->frame(run_ms_, [&](const ScriptStep& s, int& x, int& y) { return session_.locate(s, x, y); });
    in.pointer = sf.pointer;
    in.escape = sf.escape;
    in.keys = sf.keys;
    in.text = typed_text(sf.keys, sf.pointer.shift);
    in.pointer.ctrl = in.ctrl = sf.ctrl;
    for (const std::string& m : sf.messages) log_line("%s", m.c_str());
    if (sf.camera && session_.level()) session_.level()->set_camera(sf.cam_x, sf.cam_y);
    for (const ScriptStep& a : sf.actions)
        if (!session_.script_action(a))
            log_line(a.kind == ScriptStep::Kind::Teleport
                         ? "Skript: teleport nicht möglich (Grunt läuft oder Kachel belegt)"
                         : "Skript: give nicht möglich (kein Grunt oder unbekanntes Werkzeug)");
    return sf;
}

// Graphics tab of the menu (F10): apply the display and remember it in gruntz.ini.
void SessionLoop::apply_display_change() {
    DisplayChoice choice;
    if (!session_.take_display_change(choice)) return;
    integer_scale_ = choice.integer_scale;
    blur_borders_ = choice.blur_borders;
    session_.set_blur_borders(blur_borders_);
    const auto target = re::WindowMode(choice.mode);
    window_.set_fullscreen_mode(target);  // only remembers fullscreen kinds
    window_.set_mode(target);
    save_display();
}

bool SessionLoop::take_shots(const ScriptFrame& sf) {
    const bool shot_due = !opt_.shot_path.empty() && !shot_done_ && run_ms_ / 1000.0 >= opt_.shot_at;
    if (sf.shots.empty() && !shot_due) return false;
    session_.draw(screen_);
    for (const std::string& path : sf.shots) {
        screen_.save_bmp(path);
        log_line("Bild gespeichert: %s (Ablaufzeit %d ms, %s)", path.c_str(), run_ms_,
                 session_.level() ? "Level" : "Menü");
    }
    if (!shot_due) return false;
    screen_.save_bmp(opt_.shot_path);
    log_line("Bild gespeichert: %s (%s)", opt_.shot_path.c_str(), session_.level() ? "Level" : "Menü");
    shot_done_ = true;
    return opt_.quit_after <= 0 && !script_;
}

// Speed mode: -speed logic steps per picture. Script and pictures hang on the step, not on the picture, so the same
// scene gives the same picture at every speed.
bool SessionLoop::run_steps(int ms, SessionInput& in) {
    bool stop = false;
    const int steps = session_.match() ? 1 : opt_.speed;  // in a network game the host sets the speed
    for (int i = 0; i < steps && !stop; ++i) {
        run_ms_ += ms;
        ScriptFrame sf;
        if (script_) sf = play_script(in);
        session_.update(ms, in);
        apply_display_change();
        // Key presses count once, scrolling not N times.
        in.keys.clear();
        in.text.clear();
        in.scroll_left = in.scroll_right = in.scroll_up = in.scroll_down = in.edge_scroll = false;
        stop = take_shots(sf) || sf.quit || session_.quit() ||
               ((opt_.headless || opt_.speed > 1) && opt_.quit_after > 0 && run_ms_ / 1000.0 > opt_.quit_after);
    }
    return stop;
}

void SessionLoop::run() {
    const Clock clock;
    double last = clock.seconds();
    // The one time source (HANDBUCH.md section 28): whole milliseconds with remainder, at most 100 per picture.
    re::Timeline timeline(1000.0, 100);
    Dissolve dissolve;  // screen changes in the menu dot by dot, only in an attended window
    while (window_.pump_messages()) {
        const double now = clock.seconds();
        const int due = timeline.due(now - last);
        last = now;
        // Unattended fixed steps (HANDBUCH.md section 21): the same scene gives the same picture, whatever the load
        // of the computer. -shot-at counts in this run time then.
        const int ms = automated_ ? kAutomatedStepMs : due;
        if (opt_.quit_after > 0 && !opt_.headless && opt_.speed == 1 && now > opt_.quit_after) break;
        const ViewFit fit = fit_frame();
        SessionInput in = read_input(fit);
        if (run_steps(ms, in)) break;
        // With a network an unattended run is no faster than the clock either: deadlines and moves would not match
        // the other side otherwise, and the list of open games would give up before the lobby server answers.
        if (automated_ && session_.on_network()) re::sleep_ms(kAutomatedStepMs);
        if (opt_.headless) continue;
        session_.draw(screen_);
        if (!automated_) dissolve.apply(screen_, session_.screen_id(), ms);
        window_.present(screen_, fit.scale > 0);
        // An unattended run steps by kAutomatedStepMs whatever the clock says, so a pause only delays it: with the
        // default Windows timer Sleep(10) lasts 15.6 ms, and a -shot at 9 s waited 7 s.
        if (!automated_) re::sleep_ms(10);
    }
}

}  // namespace

int run_session(const Options& opt, const GameData& data, const ModSet& active_mods) {
    // Read the script first: a typing error should show before the window.
    std::unique_ptr<ScriptPlayer> script;
    if (!opt.script.empty()) script = std::make_unique<ScriptPlayer>(parse_script(load_script_text(opt.script)));
    if (opt.headless && !script && opt.shot_path.empty() && opt.quit_after <= 0 && !opt.solve)
        throw std::runtime_error("-headless braucht -script, -shot, -quit oder -solve, sonst endet der Lauf nie");

    Surface screen(opt.width, opt.height);
    log_step("window");
    Window window("Gruntz (re-gruntz)", opt.width * opt.scale, opt.height * opt.scale);
    set_up_window(window, opt);
    // Background mode: no sound (core/background.h).
    std::unique_ptr<DeviceSink> sink;
    log_step("sound");
    if (!background_mode() && opt.speed == 1) sink = std::make_unique<DeviceSink>(data);  // fast motion is silent
    scripting::LevelMods level_mods(active_mods, data.folder());
    log_step("menu");
    Session session(data, opt.width, opt.height, sink.get());
    if (!active_mods.empty()) session.set_mods(active_mods, &level_mods);
    set_up_session(session, window, opt);
    std::string hover_button = start_session(session, opt, data);

    int exit_code = 0;
    if (opt.solve) {
        if (!session.level()) throw std::runtime_error("-solve braucht -level oder -replay");
        const SolveResult r = solve_level(*session.level());
        log_line("Autopilot: %s nach %u ms Spielzeit %s", r.won ? "gewonnen" : "NICHT gewonnen", r.game_ms,
                 r.detail.c_str());
        exit_code = r.won ? 0 : 2;
        if (opt.headless && !script && opt.shot_path.empty() && opt.quit_after <= 0) return exit_code;
    }

    SessionLoop loop(opt, window, session, screen, script.get(), std::move(hover_button));
    // Nobody clicks: the loading screen must not stand still.
    if (loop.automated() || background_mode()) session.frontend().set_loading_auto_ms(2000);
    loop.run();
    return exit_code;
}

namespace {

int run() {
    const Options opt = parse_options();
    log_open(player_files().log.path);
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
    re::set_command_line(argc, argv);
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
