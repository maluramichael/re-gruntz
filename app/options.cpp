#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "app.h"
#include "core/background.h"
#include "core/display_ini.h"
#include "core/file.h"
#include "core/game_options.h"
#include "core/log.h"
#include "core/old_settings.h"
#include "core/player_files.h"
#include "flow/showcase.h"
#include "mods/mod_set.h"
#include "re/ini.h"
#include "re/os.h"

#ifdef _WIN32
#include "core/wide_win32.h"
#endif

namespace gruntz {
namespace {

DisplaySettings display_of(const Options& o) {
    DisplaySettings d;
    d.mode = o.mode;
    d.fullscreen_mode = o.fullscreen_mode;
    d.integer_scale = o.integer_scale;
    d.blur_borders = o.blur_borders;
    d.width = o.width;
    d.height = o.height;
    d.window_scale = o.scale;
    return d;
}

// gruntz.ini (core/display_ini.h): gilt, wo die Kommandozeile nichts sagt.
void load_ini(Options& o) {
    DisplaySettings d = display_of(o);
    read_display_ini(read_path(o.ini_path, o.ini_seed), d);
    o.mode = d.mode;
    o.fullscreen_mode = d.fullscreen_mode;
    o.integer_scale = d.integer_scale;
    o.blur_borders = d.blur_borders;
    o.width = d.width;
    o.height = d.height;
    o.scale = d.window_scale;
}

// Ohne -data und ohne Spieldaten neben der Exe (installierte Fassung): der Ordner, den der Launcher in launcher.ini
// gemerkt hat, sonst der Eintrag GruntzDir, den das Setup in den Apps-Eintrag schreibt (wie der Launcher,
// launcher/gruntz.cpp).
std::string remembered_game_dir() {
    re::IniFile ini;
    const StoredFile own = player_files().launcher;
    ini.load(read_path(own.path, own.seed));
    std::string remembered = utf8_or_ansi(ini.get("launcher", "game").value_or(""));
    if (!remembered.empty() && file_exists(path_join(remembered, "GRUNTZ.REZ"))) return remembered;
#ifdef _WIN32
    HKEY key = nullptr;
    const wchar_t* const uninstall = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\re-gruntz";
    if (RegOpenKeyExW(HKEY_CURRENT_USER, uninstall, 0, KEY_READ, &key) != ERROR_SUCCESS) return "";
    wchar_t value[MAX_PATH] = {};
    DWORD size = sizeof(value) - sizeof(wchar_t), type = 0;
    const LONG r = RegQueryValueExW(key, L"GruntzDir", nullptr, &type, reinterpret_cast<BYTE*>(value), &size);
    RegCloseKey(key);
    const std::string dir = narrow(value);
    return r == ERROR_SUCCESS && type == REG_SZ && file_exists(path_join(dir, "GRUNTZ.REZ")) ? dir : "";
#else
    return "";
#endif
}

}  // namespace

bool performance_display_allowed(const Options& o, bool background) {
    return !background && !o.solve;
}

std::string mods_folder(const Options& o, bool background) {
    if (o.mods_dir == "none" || o.showcase || o.preview()) return {};
    if (!o.mods_dir.empty()) return o.mods_dir;
    if (background || o.solve || !o.record.empty() || !o.replay.empty()) return {};
    GameOptions options;
    const StoredFile stored = player_files().settings;
    read_game_options(read_path(stored.path, stored.seed), options);
    return options.load_mods ? default_mods_dir() : std::string();
}

void save_display_settings(const Options& o) {
    if (background_mode()) return;
    if (!write_display_ini(o.ini_path, display_of(o), o.ini_seed))
        log_line("Einstellungen nicht schreibbar: %s", o.ini_path.c_str());
}

Options parse_options() {
    std::vector<std::string> args = re::command_line();
    std::vector<char*> argv = {nullptr};  // the place of the program name, never read
    for (std::string& arg : args) argv.push_back(&arg[0]);
    return parse_options(int(argv.size()), argv.data());
}

Options parse_options(int argc, char** argv) {
    Options o;
    o.data_dir = program_directory();
    const PlayerFiles files = player_files();
    o.ini_path = files.settings.path;
    o.ini_seed = files.settings.seed;
    // Unbeaufsichtigte Läufe (Bilder, Skripte, Tests) laufen im Hintergrundmodus und hängen nicht von gespeicherten
    // Einstellungen ab (core/background.h).
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-shot" || a == "-script" || a == "-quit" || a == "-background" || a == "-headless")
            set_background_mode();
    }
    // Schaufenster: ini weder lesen noch schreiben, der Lauf soll nicht von Einstellungen abhängen.
    bool showcase = false;
    for (int i = 1; i < argc; ++i)
        showcase = showcase || std::string(argv[i]) == "-showcase" || std::string(argv[i]) == "-showcase-record";
    if (!background_mode() && !showcase) {
        move_in_options(files);
        load_ini(o);
    }
    bool data_given = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        const bool has1 = i + 1 < argc, has2 = i + 2 < argc;
        if (a == "-data" && has1) {
            o.data_dir = argv[++i];
            data_given = true;
        } else if (a == "-level" && has1)
            o.level = argv[++i];
        else if (a == "-res" && has1)
            std::sscanf(argv[++i], "%dx%d", &o.width, &o.height);
        else if (a == "-mode" && has1)
            o.mode = argv[++i];
        else if (a == "-integer" && has1)
            o.integer_scale = std::atoi(argv[++i]) != 0;
        else if (a == "-borders" && has1)
            o.blur_borders = std::string(argv[++i]) != "black";
        else if (a == "-scale" && has1)
            o.scale = (std::max)(1, std::atoi(argv[++i]));
        else if (a == "-cam" && has2) {
            o.cam_set = true;
            o.cam_x = std::atoi(argv[++i]);
            o.cam_y = std::atoi(argv[++i]);
        } else if (a == "-quit" && has1)
            o.quit_after = std::atof(argv[++i]);
        else if (a == "-shot" && has1)
            o.shot_path = argv[++i];
        else if (a == "-shot-at" && has1)
            o.shot_at = std::atof(argv[++i]);
        else if (a == "-script" && has1)
            o.script = argv[++i];
        else if (a == "-speed" && has1)
            o.speed = (std::max)(1, (std::min)(1000, std::atoi(argv[++i])));
        else if (a == "-headless")
            o.headless = true;
        else if (a == "-solve")
            o.solve = true;
        else if (a == "-record" && has1)
            o.record = argv[++i];
        else if (a == "-replay" && has1)
            o.replay = argv[++i];
        else if (a == "-host")
            o.host = true;
        else if (a == "-join" && has1)
            o.join = argv[++i];
        else if (a == "-port" && has1)
            o.port = std::atoi(argv[++i]);
        else if (a == "-name" && has1)
            o.name = argv[++i];
        else if (a == "-lobby" && has1)
            o.lobby = argv[++i];
        else if (a == "-matchreport")
            o.match_report = true;
        else if (a == "-showcase")
            o.showcase = true;
        else if (a == "-showcase-window" && has1)
            o.showcase_window = argv[++i];
        else if (a == "-showcase-speed" && has1) {
            // Ein Tempo für Fenster und Video (HANDBUCH.md Abschnitt 42): das Video nimmt auch Zahlen wie 6,5.
            std::string v = argv[++i];
            std::replace(v.begin(), v.end(), ',', '.');
            o.showcase_speed = parse_showcase_speed(v);
            o.record_speed = (std::max)(1.0, std::atof(v.c_str()));
        } else if (a == "-showcase-sound")
            o.showcase_sound = true;
        else if (a == "-showcase-hold")
            o.showcase_hold = true;
        else if (a == "-showcase-nomusic")
            o.showcase_nomusic = true;
        else if (a == "-showcase-record" && has1) {
            o.showcase = true;
            o.record_path = argv[++i];
        } else if (a == "-autopilot-from" && has1)
            o.autopilot_from = argv[++i];
        else if (a == "-autopilot-to" && has1)
            o.autopilot_to = argv[++i];
        else if (a == "-mods" && has1)
            o.mods_dir = argv[++i];
        else if (a == "-editor") {
            o.editor = true;
            if (has1 && argv[i + 1][0] != '-') o.editor_mod = argv[++i];
        } else if (a == "-skipintro")
            o.skip_intro = 1;
        else if (a == "-intro")
            o.skip_intro = 0;
        else if (a == "-grunts")
            o.preview_grunts = true;
        else if (a == "-grunt-gallery")
            o.grunt_gallery = true;
        else if (a == "-music" && has1)
            o.music = argv[++i];
        else if (a == "-sound" && has1)
            o.sound = argv[++i];
        else if (a == "-menu") {
            o.menu = true;
            if (has1 && argv[i + 1][0] != '-') o.menu_target = argv[++i];
        }
    }
    if (!data_given && !file_exists(path_join(o.data_dir, "GRUNTZ.REZ"))) {
        const std::string remembered = remembered_game_dir();
        if (!remembered.empty()) o.data_dir = remembered;
    }
    o.width = (std::max)(320, o.width);
    o.height = (std::max)(240, o.height);
    return o;
}

}  // namespace gruntz
