#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

#include "app.h"
#include "core/background.h"
#include "core/file.h"
#include "core/log.h"

namespace gruntz {
namespace {

// gruntz.ini: Zeilen "schlüssel = wert", Kommentar mit # oder ;, unbekannte Schlüssel und Werte werden übergangen
// (Schreibweise wie sacred.ini in re-sacredgold). window = windowed|borderless|fullscreen, integer_scale = 0|1,
// borders = blur|black.
void load_ini(Options& o) {
    std::ifstream in(o.ini_path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        auto trim = [](std::string s) {
            const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
            return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
        };
        const std::string key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
        if (key == "window" && (value == "windowed" || value == "borderless" || value == "fullscreen"))
            o.mode = value == "windowed" ? "window" : value;
        else if (key == "fullscreen" && (value == "borderless" || value == "exclusive"))
            o.fullscreen_mode = value == "exclusive" ? "fullscreen" : "borderless";
        else if (key == "integer_scale" && (value == "0" || value == "1")) o.integer_scale = value == "1";
        else if (key == "borders" && (value == "blur" || value == "black")) o.blur_borders = value == "blur";
    }
}

}  // namespace

void save_display_settings(const Options& o) {
    if (background_mode()) return;
    std::ofstream out(o.ini_path, std::ios::trunc);
    out << "# re-gruntz, Anzeige (Alt+Enter speichert window)\n"
        << "window = " << (o.mode == "window" ? "windowed" : o.mode) << "\n"
        << "fullscreen = " << (o.fullscreen_mode == "fullscreen" ? "exclusive" : "borderless") << "\n"
        << "integer_scale = " << (o.integer_scale ? 1 : 0) << "\n"
        << "borders = " << (o.blur_borders ? "blur" : "black") << "\n";
    if (!out) log_line("Einstellungen nicht schreibbar: %s", o.ini_path.c_str());
}

Options parse_options() {
    Options o;
    o.data_dir = exe_directory();
    o.ini_path = path_join(exe_directory(), "gruntz.ini");
    // Unbeaufsichtigte Läufe (Bilder, Skripte, Tests) laufen im Hintergrundmodus und hängen nicht von gespeicherten
    // Einstellungen ab (core/background.h).
    for (int i = 1; i < __argc; ++i) {
        const std::string a = __argv[i];
        if (a == "-shot" || a == "-script" || a == "-quit" || a == "-background") set_background_mode();
    }
    if (!background_mode()) load_ini(o);
    for (int i = 1; i < __argc; ++i) {
        const std::string a = __argv[i];
        const bool has1 = i + 1 < __argc, has2 = i + 2 < __argc;
        if (a == "-data" && has1) o.data_dir = __argv[++i];
        else if (a == "-level" && has1) o.level = __argv[++i];
        else if (a == "-res" && has1) std::sscanf(__argv[++i], "%dx%d", &o.width, &o.height);
        else if (a == "-mode" && has1) o.mode = __argv[++i];
        else if (a == "-integer" && has1) o.integer_scale = std::atoi(__argv[++i]) != 0;
        else if (a == "-borders" && has1) o.blur_borders = std::string(__argv[++i]) != "black";
        else if (a == "-scale" && has1) o.scale = (std::max)(1, std::atoi(__argv[++i]));
        else if (a == "-cam" && has2) {
            o.cam_set = true;
            o.cam_x = std::atoi(__argv[++i]);
            o.cam_y = std::atoi(__argv[++i]);
        } else if (a == "-quit" && has1) o.quit_after = std::atof(__argv[++i]);
        else if (a == "-shot" && has1) o.shot_path = __argv[++i];
        else if (a == "-shot-at" && has1) o.shot_at = std::atof(__argv[++i]);
        else if (a == "-script" && has1) o.script = __argv[++i];
        else if (a == "-grunts") o.preview_grunts = true;
        else if (a == "-grunt-gallery") o.grunt_gallery = true;
        else if (a == "-music" && has1) o.music = __argv[++i];
        else if (a == "-sound" && has1) o.sound = __argv[++i];
        else if (a == "-menu") {
            o.menu = true;
            if (has1 && __argv[i + 1][0] != '-') o.menu_target = __argv[++i];
        }
    }
    o.width = (std::max)(320, o.width);
    o.height = (std::max)(240, o.height);
    return o;
}

}  // namespace gruntz
