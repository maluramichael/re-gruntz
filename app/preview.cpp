// Vorschau ohne Spiellogik und Menü: Prüfoptionen der Pakete anim (-grunts, -grunt-gallery) und audio
// (-music, -sound). Verhält sich wie gruntz.exe vor der Integration: Level zeigen, scrollen, Esc beendet.
#include <algorithm>
#include <memory>
#include <vector>

#include "anim/grunt_anim.h"
#include "app.h"
#include "assets/rez_archive.h"
#include "assets/world.h"
#include "audio/audio_device.h"
#include "audio/music_player.h"
#include "core/log.h"
#include "flow/session.h"
#include "gfx/surface.h"
#include "platform/window.h"
#include "re/clock.h"
#include "scene/level_view.h"
#include "scene/sprite_cache.h"

namespace gruntz {

namespace {

// Top left corner of the view in level pixels.
struct Camera {
    double x = 0, y = 0;
};

void start_audio(const Options& opt, const GameData& data, std::unique_ptr<AudioDevice>& audio,
                 std::unique_ptr<MusicPlayer>& music) {
    if (!opt.sound.empty()) {
        audio = std::make_unique<AudioDevice>(data);
        if (!audio->play(opt.sound, 1.0f, true)) log_line("Ton %s nicht spielbar", opt.sound.c_str());
    }
    if (!opt.music.empty()) {
        music = std::make_unique<MusicPlayer>(data);
        if (!music->play(opt.music, true)) log_line("Musik %s nicht spielbar", opt.music.c_str());
    }
}

// Scrolling: keys or the mouse at the edge (like the original, 400 pixels a second, assumed). Never by mouse when
// taking pictures (-shot), so the picture does not depend on the mouse pointer.
void scroll(const Options& opt, const Window& window, double speed, Camera& cam) {
    const int edge = 8 * opt.scale;
    const bool mouse = opt.shot_path.empty() && window.mouse_seen() && window.has_focus();
    const int mx = window.mouse_x(), my = window.mouse_y();
    if (window.key_down(VK_LEFT) || window.key_down('A') || (mouse && mx < edge)) cam.x -= speed;
    if (window.key_down(VK_RIGHT) || window.key_down('D') || (mouse && mx >= window.width() - edge)) cam.x += speed;
    if (window.key_down(VK_UP) || window.key_down('W') || (mouse && my < edge)) cam.y -= speed;
    if (window.key_down(VK_DOWN) || window.key_down('S') || (mouse && my >= window.height() - edge)) cam.y += speed;
}

}  // namespace

int run_preview(const Options& opt, const GameData& data) {
    const std::string path = find_level_path(data, opt.level.empty() ? std::string("1") : opt.level);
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
    start_audio(opt, data, audio, music);

    Camera cam;
    cam.x = opt.cam_set ? opt.cam_x : level.start_x - opt.width / 2;
    cam.y = opt.cam_set ? opt.cam_y : level.start_y - opt.height / 2;
    const Clock clock;
    double last = clock.seconds();
    bool shot_done = false;
    while (window.pump_messages()) {
        const double now = clock.seconds();
        const double dt = (std::min)(now - last, 0.1);
        last = now;
        if (opt.quit_after > 0 && now > opt.quit_after) break;

        scroll(opt, window, 400.0 * dt, cam);
        cam.x = (std::max)(0.0, (std::min)(cam.x, double((std::max)(0, view.width() - opt.width))));
        cam.y = (std::max)(0.0, (std::min)(cam.y, double((std::max)(0, view.height() - opt.height))));

        screen.clear(rgb(0, 0, 0));
        const int32_t now_ms = int32_t(now * 1000.0);
        for (size_t i = 0; i < grunts.size(); ++i)
            grunts[i].action_time_ms = now_ms + int32_t(i) * 350;  // Vorschau: versetzt
        view.scroll_back(int(cam.x), int(cam.y), screen.width(), screen.height(), screen.width(), now_ms);
        view.draw(screen, int(cam.x), int(cam.y), now_ms, grunts);
        window.present(screen);

        if (!opt.shot_path.empty() && !shot_done && now >= opt.shot_at) {
            screen.save_bmp(opt.shot_path);
            log_line("Bild gespeichert: %s (Kamera %d/%d)", opt.shot_path.c_str(), int(cam.x), int(cam.y));
            shot_done = true;
            if (opt.quit_after <= 0) break;
        }
        re::sleep_ms(10);
    }
    return 0;
}

}  // namespace gruntz
