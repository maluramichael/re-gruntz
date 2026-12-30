#pragma once
// gruntz.exe, gemeinsame Teile: Optionen, Uhr, die beiden Abläufe (Spiel mit Menü, Vorschau der Pakete).
#include <chrono>
#include <cstdint>
#include <string>

#include "platform/win_types.h"

namespace gruntz {

class GameData;
class ModSet;

struct Options {
    std::string data_dir;
    std::string level;  // leer: Menü; sonst "-level N" oder Archivpfad
    int width = 640, height = 480, scale = 1;
    std::string mode = "window";                 // -mode window|borderless|fullscreen
    std::string fullscreen_mode = "borderless";  // Ziel von Alt+Enter: borderless oder fullscreen (ini: fullscreen)
    bool integer_scale = true;                   // -integer 0|1: ganzzahlige Skalierung (flow/pointer.h fit_view)
    bool blur_borders = true;                    // -borders blur|black: Ränder ums 640x480-Menü
    std::string ini_path;  // gruntz.ini neben der Exe, Werte daraus gelten, wo die Kommandozeile nichts sagt
    bool cam_set = false;
    int cam_x = 0, cam_y = 0;
    double quit_after = 0;  // 0 = nie
    std::string shot_path;
    double shot_at = 3;
    double record_speed = 1.0;  // -showcase-speed: Spielzeit je Videozeit, 1 = Originaltempo
    std::string script;         // -script, siehe flow/script.h
    // Speed-Modus zum Prüfen (Karte 3447), im normalen Spiel alles aus.
    int speed = 1;               // -speed N: N Logikschritte je Bild
    bool headless = false;       // -headless: ohne Bildbremse, gezeichnet wird nur für Aufnahmen
    bool solve = false;          // -solve: Autopilot treibt das Startlevel bis zum Sieg (flow/autopilot.h)
    std::string record, replay;  // -record/-replay <datei>: Befehlsstand schreiben bzw. nachspielen
    // Schaufenster (HANDBUCH.md Abschnitt 31, flow/showcase.h): sichtbarer Lauf der Kampagne in einer Kachel.
    bool showcase = false;        // -showcase: Fahrer spielt die Kampagne, ini wird weder gelesen noch geschrieben
    std::string showcase_window;  // -showcase-window x,y,b,h: Außenmaß in echten Pixeln, leer: Startgröße
    int showcase_speed = 1;       // -showcase-speed 1..128 oder max (kShowcaseUnlocked)
    bool showcase_sound = false;  // -showcase-sound: Ton an, dann nur Originaltempo
    bool showcase_hold = false;   // -showcase-hold: Fenster am Ende offen lassen
    // -showcase-nomusic: no music, films silent (flow/no_music_sink.h)
    bool showcase_nomusic = false;
    std::string record_path;     // -showcase-record <datei.mp4>: Lauf ohne Fenster als Video (Abschnitt 42)
    std::string autopilot_from;  // -autopilot-from T1..T4|1..32: Teilstrecke des Schaufensters, leer: ab Anfang
    std::string autopilot_to;    // -autopilot-to T1..T4|1..32: leer: bis Level 32 und Abspann
    bool preview_grunts = false;
    bool grunt_gallery = false;
    std::string music, sound;
    bool menu = false;
    std::string menu_target;  // leer = Titelbilder
    int skip_intro = -1;      // -skipintro = 1, -intro = 0 (Original-Modus), sonst -1: Einstellung aus options.ini
    // Netzspiel (Karte 3440): -host öffnet gleich die Lobby, -join <adresse[:port]> tritt bei, -port und -name gelten
    // auch für HOST und JOIN im Menü.
    bool host = false;
    std::string join;
    int port = 0;  // 0: Vorgabe der Engine
    std::string name;
    bool match_report = false;  // -matchreport: anonymous report after a hosted network game
    std::string lobby;          // -lobby <host[:port]>|none, empty: lobby_server of options.ini

    // -mods <folder>|none: the mods of this folder (with its load_order.txt), also in a hidden run; empty: mods/ beside
    // the program, if load_mods of options.ini says so
    std::string mods_dir;
    bool editor = false;     // -editor [mod]: level editor (docs/editor.md) instead of the game
    std::string editor_mod;  // the folder below mods it saves to

    // Vorschau ohne Spiellogik und Menü (Prüfoptionen der Pakete anim und audio).
    bool preview() const { return preview_grunts || grunt_gallery || !music.empty() || !sound.empty(); }
};

// Ohne Argumente die Kommandozeile des Prozesses (__argc, __argv); mit Argumenten für tests/test_launcher.cpp.
// Jeder Schalter hier braucht ein Bedienelement im Launcher (launcher/gruntz.cpp), der Test prüft das; Ausnahmen stehen
// dort in command_line_only.
Options parse_options();
Options parse_options(int argc, char** argv);
// May this run show the performance display (re/perf.h)? Not in test screenshots, comparison pictures (both run in the
// background) or under the autopilot. The showcase and its recording never set it up at all.
bool performance_display_allowed(const Options& o, bool background);
// The folder whose mods this run loads, empty for none. Hidden, solved, recorded and played back runs only have the
// mods they ask for with -mods: they are compared with others. The showcase has none.
std::string mods_folder(const Options& o, bool background);
// Anzeige-Einstellungen nach gruntz.ini schreiben (nach Alt+Enter). Fehler werden nur geloggt.
void save_display_settings(const Options& o);

// Milliseconds between two readings of a counter with `frequency` steps per second. The readings are subtracted as
// whole numbers first, so it does not matter how long the system has been running.
inline double elapsed_ms(int64_t now, int64_t before, int64_t frequency) {
    return double(now - before) * 1000.0 / double(frequency);
}

// Time since the clock was made. QueryPerformanceCounter on Windows: std::chrono of v141 is not reliable on XP.
class Clock {
public:
    double seconds() const { return elapsed_ms(counter(), start_, frequency()) / 1000.0; }

private:
#ifdef _WIN32
    static int64_t counter() {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return now.QuadPart;
    }
    static int64_t frequency() {
        LARGE_INTEGER steps;
        QueryPerformanceFrequency(&steps);
        return steps.QuadPart;
    }
#else
    static int64_t counter() { return std::chrono::steady_clock::now().time_since_epoch().count(); }
    static int64_t frequency() {
        using Step = std::chrono::steady_clock::period;
        return Step::den / Step::num;
    }
#endif
    const int64_t start_ = counter();
};

#ifndef _WIN32
// Kommandozeile des Prozesses für parse_options() ohne Argumente (unter Windows kommt sie aus __argc, __argv).
void set_command_line(int argc, char** argv);
#endif

// Spiel: Menü, Level, Bootybildschirm (engine/flow/session.h).
int run_session(const Options& opt, const GameData& data, const ModSet& active_mods);
// Schaufenster: die Kampagne mit Spielerbefehlen (flow/campaign_player.h), Routen aus <exe>/routes.
int run_showcase(const Options& opt, const GameData& data);
// Level editor (engine/editor, docs/editor.md).
int run_editor(const Options& opt, const GameData& data);
// Level ohne Spiellogik mit Vorschau-Grunts (-grunts, -grunt-gallery) und Tonproben (-music, -sound).
int run_preview(const Options& opt, const GameData& data);

}  // namespace gruntz
