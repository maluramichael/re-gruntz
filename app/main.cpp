// gruntz.exe: eigenständige Engine für Gruntz (Monolith, 1999).
// Liegt im Spielverzeichnis (neben GRUNTZ.REZ) oder bekommt es per -data <pfad>.
//   gruntz.exe [-data <spielverzeichnis>] [-level 1 | -level AREA1/WORLDZ/LEVEL1] [-res 640x480] [-scale 1]
//              [-cam <x> <y>] [-quit <sekunden>] [-shot <datei.bmp> [-shot-at <sekunden>]] [-grunts | -grunt-gallery]
//              [-music <xmi, z. B. AREA1/MIDIZ/AMBIENT1>] [-sound <wav, z. B. GAME/SOUNDZ/FLAGRISE>]
//              [-menu [ziel[:KNOPF]]]
// -grunts: Vorschau ohne Spiellogik, an jedem GruntStartingPoint ein Grunt im Leerlauf (Paket anim).
// -grunt-gallery: Prüfbild mit Werkzeugen, Teamfarben und allen 8 Richtungen am Levelstart (Paket anim).
// -music und -sound sind zum Ausprobieren des Tonmoduls (engine/audio), Musik und Ton in Schleife.
// Steuerung: Pfeiltasten/WASD oder Maus am Bildrand scrollen, Esc beendet.
// -menu zeigt das Menü (engine/frontend) statt eines Levels, optional gleich an einem Ziel (Frontend::jump_to,
// z. B. "main", "area3", "booty"); mit ":KNOPF" steht die Maus bei Bildaufnahmen auf diesem Knopf.
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <string>
#include <vector>

#include "anim/grunt_anim.h"
#include "assets/rez_archive.h"
#include "assets/world.h"
#include "audio/audio_device.h"
#include "audio/music_player.h"
#include "core/file.h"
#include "core/log.h"
#include "frontend/frontend.h"
#include "gfx/surface.h"
#include "platform/window.h"
#include "scene/level_view.h"
#include "scene/sprite_cache.h"

using namespace gruntz;

namespace {

struct Options {
    std::string data_dir;
    std::string level = "1";
    int width = 640, height = 480, scale = 1;
    bool cam_set = false;
    int cam_x = 0, cam_y = 0;
    double quit_after = 0;  // 0 = nie
    std::string shot_path;
    double shot_at = 3;
    bool preview_grunts = false;
    bool grunt_gallery = false;
    std::string music, sound;
    bool menu = false;
    std::string menu_target;  // leer = Titelbilder
};

Options parse_options() {
    Options o;
    o.data_dir = exe_directory();
    for (int i = 1; i < __argc; ++i) {
        const std::string a = __argv[i];
        const bool has1 = i + 1 < __argc, has2 = i + 2 < __argc;
        if (a == "-data" && has1) o.data_dir = __argv[++i];
        else if (a == "-level" && has1) o.level = __argv[++i];
        else if (a == "-res" && has1) std::sscanf(__argv[++i], "%dx%d", &o.width, &o.height);
        else if (a == "-scale" && has1) o.scale = (std::max)(1, std::atoi(__argv[++i]));
        else if (a == "-cam" && has2) {
            o.cam_set = true;
            o.cam_x = std::atoi(__argv[++i]);
            o.cam_y = std::atoi(__argv[++i]);
        } else if (a == "-quit" && has1) o.quit_after = std::atof(__argv[++i]);
        else if (a == "-shot" && has1) o.shot_path = __argv[++i];
        else if (a == "-shot-at" && has1) o.shot_at = std::atof(__argv[++i]);
        else if (a == "-grunts") o.preview_grunts = true;
        else if (a == "-grunt-gallery") o.grunt_gallery = true;
        else if (a == "-music" && has1) o.music = __argv[++i];
        else if (a == "-sound" && has1) o.sound = __argv[++i];
        else if (a == "-menu") {
            o.menu = true;
            if (has1 && __argv[i + 1][0] != '-') o.menu_target = __argv[++i];
        }
    }
    return o;
}

// "-level 5" sucht LEVEL5.WWD in allen Gebieten (Patch zuerst), sonst gilt der Wert als Archivpfad.
std::string level_path(const GameData& data, const std::string& level) {
    const bool numeric = !level.empty() && level.find_first_not_of("0123456789") == std::string::npos;
    if (!numeric) {
        std::string p = normalize_rez_path(level);
        if (p.size() < 4 || p.compare(p.size() - 4, 4, ".WWD") != 0) p += ".WWD";
        return p;
    }
    const std::string name = "LEVEL" + level + ".WWD";
    for (int area = 1; area <= 8; ++area) {
        const std::string p = "AREA" + std::to_string(area) + "/WORLDZ/" + name;
        if (data.find(p)) return p;
    }
    throw std::runtime_error("Level nicht gefunden: " + name);
}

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

// Menü allein (Meilenstein 6, bis zur Integration): "Level starten" wird nur geloggt, danach zurück ins Menü.
int run_menu(const Options& opt, const GameData& data) {
    SpriteCache sprites(data);
    Frontend frontend(data, sprites);
    std::string hover_button;
    if (!opt.menu_target.empty()) {
        const size_t colon = opt.menu_target.find(':');
        const std::string target = opt.menu_target.substr(0, colon);
        if (colon != std::string::npos) hover_button = opt.menu_target.substr(colon + 1);
        if (!frontend.jump_to(target)) throw std::runtime_error("unbekanntes Menüziel: " + target);
    }
    Surface screen(opt.width, opt.height);
    Window window("Gruntz (re-gruntz)", opt.width * opt.scale, opt.height * opt.scale);
    window.set_escape_closes(false);
    Clock clock;
    double last = clock.seconds();
    bool shot_done = false;
    while (window.pump_messages()) {
        const double now = clock.seconds();
        // Ganze Millisekunden weitergeben, den Rest im nächsten Schritt; lange Pausen höchstens 100 ms.
        int ms = int((now - last) * 1000.0);
        if (ms > 100) {
            ms = 100;
            last = now;
        } else {
            last += ms / 1000.0;
        }
        if (opt.quit_after > 0 && now > opt.quit_after) break;

        FrontendInput in;
        if (!opt.shot_path.empty()) {
            // Bildaufnahme: Maus nur auf dem gewünschten Knopf, nie die echte.
            int x = 0, y = 0;
            if (!hover_button.empty() && frontend.button_center(hover_button, x, y)) {
                in.mouse_x = x;
                in.mouse_y = y;
            }
        } else if (window.mouse_seen()) {
            in.mouse_x = window.mouse_x() * opt.width / (std::max)(1, window.width());
            in.mouse_y = window.mouse_y() * opt.height / (std::max)(1, window.height());
            in.mouse_left = window.mouse_left();
            in.escape = window.key_down(VK_ESCAPE);
        }
        const FrontendResult r = frontend.update(ms, in);
        for (const std::string& s : frontend.take_sounds()) log_line("Ton: %s", s.c_str());
        if (r.action == FrontendResult::Action::Quit) break;
        if (r.action == FrontendResult::Action::StartLevel) {
            log_line("Menü: Level starten %s (noch ohne Spiel, zurück ins Menü)", r.level_path.c_str());
            frontend.show_menu();
        }
        frontend.draw(screen);
        window.present(screen);

        if (!opt.shot_path.empty() && !shot_done && now >= opt.shot_at) {
            screen.save_bmp(opt.shot_path);
            log_line("Bild gespeichert: %s (Menü)", opt.shot_path.c_str());
            shot_done = true;
            if (opt.quit_after <= 0) break;
        }
        Sleep(10);
    }
    return 0;
}

int run() {
    const Options opt = parse_options();
    log_open(path_join(exe_directory(), "gruntz.log"));
    log_line("gruntz: Spielverzeichnis %s", opt.data_dir.c_str());

    const GameData data(opt.data_dir);
    if (opt.menu) return run_menu(opt, data);
    const std::string path = level_path(data, opt.level);
    const WwdLevel level = WwdLevel::decode(data.load(path));
    log_line("Level %s: \"%s\", %zu Ebenen, Start %d/%d", path.c_str(), level.name.c_str(), level.planes.size(),
             level.start_x, level.start_y);

    SpriteCache sprites(data);
    LevelView view(sprites, level);
    std::vector<GruntPose> grunts;
    if (opt.preview_grunts) grunts = starting_grunt_poses(level);
    if (opt.grunt_gallery) grunts = gallery_grunt_poses(level.start_x - opt.width / 2, level.start_y - opt.height / 2);
    log_line("Levelansicht: %dx%d Pixel, %zu Objekte sichtbar, %zu verborgen, %zu ohne Bild, %zu Kacheln fehlen",
             view.width(), view.height(), view.object_count(), view.hidden_objects(), view.unresolved_objects(),
             view.missing_tiles());
    log_line("Animationen: %zu Objekte animiert, %zu als Standbild, %zu Vorschau-Grunts", view.animated_objects(),
             view.animation_fallbacks(), grunts.size());

    Surface screen(opt.width, opt.height);
    Window window("Gruntz (re-gruntz)", opt.width * opt.scale, opt.height * opt.scale);

    // Tonmodul zum Ausprobieren; ohne Soundkarte oder MIDI-Gerät läuft beides still weiter.
    std::unique_ptr<AudioDevice> audio;
    std::unique_ptr<MusicPlayer> music;
    if (!opt.sound.empty()) {
        audio = std::make_unique<AudioDevice>(window.handle(), data);
        if (!audio->play(opt.sound, 1.0f, true)) log_line("Ton %s nicht spielbar", opt.sound.c_str());
    }
    if (!opt.music.empty()) {
        music = std::make_unique<MusicPlayer>(data);
        if (!music->play(opt.music, true)) log_line("Musik %s nicht spielbar", opt.music.c_str());
    }

    double cam_x = opt.cam_set ? opt.cam_x : level.start_x - opt.width / 2;
    double cam_y = opt.cam_set ? opt.cam_y : level.start_y - opt.height / 2;
    Clock clock;
    double last = clock.seconds();
    bool shot_done = false;
    while (window.pump_messages()) {
        const double now = clock.seconds();
        const double dt = (std::min)(now - last, 0.1);
        last = now;
        if (opt.quit_after > 0 && now > opt.quit_after) break;

        // Scrollen: Tasten oder Maus am Rand (wie im Original, 400 Pixel je Sekunde, vermutet).
        // Bei Bildaufnahmen (-shot) nie per Maus, damit das Bild nicht vom Mauszeiger abhängt.
        const double speed = 400.0 * dt;
        const int edge = 8 * opt.scale;
        const bool mouse = opt.shot_path.empty() && window.mouse_seen() && GetForegroundWindow() == window.handle();
        const int mx = window.mouse_x(), my = window.mouse_y();
        if (window.key_down(VK_LEFT) || window.key_down('A') || (mouse && mx < edge)) cam_x -= speed;
        if (window.key_down(VK_RIGHT) || window.key_down('D') || (mouse && mx >= window.width() - edge)) cam_x += speed;
        if (window.key_down(VK_UP) || window.key_down('W') || (mouse && my < edge)) cam_y -= speed;
        if (window.key_down(VK_DOWN) || window.key_down('S') || (mouse && my >= window.height() - edge)) cam_y += speed;
        cam_x = (std::max)(0.0, (std::min)(cam_x, double((std::max)(0, view.width() - opt.width))));
        cam_y = (std::max)(0.0, (std::min)(cam_y, double((std::max)(0, view.height() - opt.height))));

        screen.clear(rgb(0, 0, 0));
        const int32_t now_ms = int32_t(now * 1000.0);
        for (size_t i = 0; i < grunts.size(); ++i) grunts[i].action_time_ms = now_ms + int32_t(i) * 350;  // Vorschau: versetzt
        view.draw(screen, int(cam_x), int(cam_y), now_ms, grunts);
        window.present(screen);

        if (!opt.shot_path.empty() && !shot_done && now >= opt.shot_at) {
            screen.save_bmp(opt.shot_path);
            log_line("Bild gespeichert: %s (Kamera %d/%d)", opt.shot_path.c_str(), int(cam_x), int(cam_y));
            shot_done = true;
            if (opt.quit_after <= 0) break;
        }
        Sleep(10);
    }
    return 0;
}

}  // namespace

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    try {
        return run();
    } catch (const std::exception& ex) {
        log_line("Abbruch: %s", ex.what());
        // Unbeaufsichtigte Läufe (-shot, -quit auf XP-Testrechner) dürfen nicht an einem Dialog hängen bleiben.
        bool unattended = false;
        for (int i = 1; i < __argc; ++i) unattended |= std::string(__argv[i]) == "-shot" || std::string(__argv[i]) == "-quit";
        if (!unattended) MessageBoxA(nullptr, ex.what(), "gruntz", MB_ICONERROR | MB_OK);
        return 1;
    }
}
