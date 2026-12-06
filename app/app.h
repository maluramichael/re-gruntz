#pragma once
// gruntz.exe, gemeinsame Teile: Optionen, Uhr, die beiden Abläufe (Spiel mit Menü, Vorschau der Pakete).
#include <windows.h>

#include <string>

namespace gruntz {

class GameData;

struct Options {
    std::string data_dir;
    std::string level;  // leer: Menü; sonst "-level N" oder Archivpfad
    int width = 640, height = 480, scale = 1;
    std::string mode = "window";  // -mode window|borderless|fullscreen
    std::string fullscreen_mode = "borderless";  // Ziel von Alt+Enter: borderless oder fullscreen (ini: fullscreen)
    bool integer_scale = true;    // -integer 0|1: ganzzahlige Skalierung (flow/pointer.h fit_view)
    bool blur_borders = true;     // -borders blur|black: Ränder ums 640x480-Menü
    std::string ini_path;         // gruntz.ini neben der Exe, Werte daraus gelten, wo die Kommandozeile nichts sagt
    bool cam_set = false;
    int cam_x = 0, cam_y = 0;
    double quit_after = 0;  // 0 = nie
    std::string shot_path;
    double shot_at = 3;
    std::string script;  // -script, siehe flow/script.h
    bool preview_grunts = false;
    bool grunt_gallery = false;
    std::string music, sound;
    bool menu = false;
    std::string menu_target;  // leer = Titelbilder
    int skip_intro = -1;      // -skipintro = 1, -intro = 0 (Original-Modus), sonst -1: Einstellung aus options.ini

    // Vorschau ohne Spiellogik und Menü (Prüfoptionen der Pakete anim und audio).
    bool preview() const { return preview_grunts || grunt_gallery || !music.empty() || !sound.empty(); }
};

Options parse_options();
// Anzeige-Einstellungen nach gruntz.ini schreiben (nach Alt+Enter). Fehler werden nur geloggt.
void save_display_settings(const Options& o);

class Clock {
public:
    Clock() {
        QueryPerformanceFrequency(&freq_);
        QueryPerformanceCounter(&start_);
    }
    double seconds() const {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return double(now.QuadPart - start_.QuadPart) / double(freq_.QuadPart);
    }

private:
    LARGE_INTEGER freq_, start_;
};

// Spiel: Menü, Level, Bootybildschirm (engine/flow/session.h).
int run_session(const Options& opt, const GameData& data);
// Level ohne Spiellogik mit Vorschau-Grunts (-grunts, -grunt-gallery) und Tonproben (-music, -sound).
int run_preview(const Options& opt, const GameData& data);

}  // namespace gruntz
