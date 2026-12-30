// gruntz -editor [mod]: window, input and hidden runs (-script, -shot) around engine/editor/level_editor.h.
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>

#include "app.h"
#include "core/background.h"
#include "core/log.h"
#include "editor/level_editor.h"
#include "flow/pointer.h"
#include "flow/script.h"
#include "flow/session.h"
#include "gfx/surface.h"
#include "mods/level_files.h"
#include "mods/mod_set.h"
#include "platform/window.h"
#include "re/clock.h"

namespace gruntz {
namespace {

constexpr int kScriptStepMs = 20;  // like app/main.cpp: a fixed step, so that pictures do not depend on the load
constexpr char kDefaultMod[] = "my-mod";

EditorInput window_input(Window& window, const ViewFit& fit) {
    EditorInput in;
    if (window.mouse_seen()) {
        window_to_surface(window.mouse_x(), window.mouse_y(), fit, in.pointer.x, in.pointer.y);
        in.pointer.left = window.mouse_left();
        in.pointer.right = window.mouse_right();
    }
    in.pointer.shift = window.key_down(VK_SHIFT);
    in.ctrl = window.ctrl_down();
    in.escape = window.key_down(VK_ESCAPE);
    in.keys = window.take_keys();
    in.wheel = window.take_wheel();
    in.scroll_x = int(window.key_down(VK_RIGHT)) - int(window.key_down(VK_LEFT));
    in.scroll_y = int(window.key_down(VK_DOWN)) - int(window.key_down(VK_UP));
    return in;
}

// One frame of a hidden run. false: the run is over.
bool script_frame(ScriptPlayer& script, int run_ms, LevelEditor& editor, Surface& screen) {
    const ScriptFrame f = script.frame(run_ms, nullptr);
    for (const std::string& m : f.messages) log_line("%s", m.c_str());
    if (f.camera) editor.set_camera(f.cam_x, f.cam_y);
    EditorInput in;
    in.pointer = f.pointer;
    in.keys = f.keys;
    in.ctrl = f.ctrl;
    in.escape = f.escape;
    editor.update(kScriptStepMs, in);
    for (const std::string& path : f.shots) {
        editor.draw(screen);
        screen.save_bmp(path);
        log_line("Editor: picture %s", path.c_str());
    }
    return !f.quit && !script.done();
}

void run_script(const Options& opt, LevelEditor& editor, Surface& screen) {
    std::string text = opt.script.empty() ? std::string() : load_script_text(opt.script) + ";";
    if (!opt.shot_path.empty()) text += "+" + std::to_string(int(opt.shot_at * 1000)) + ":shot " + opt.shot_path;
    ScriptPlayer script(parse_script(text));
    int run_ms = 0;
    while (!editor.quit() && script_frame(script, run_ms, editor, screen)) run_ms += kScriptStepMs;
}

// Also with mods switched off: this is where the work of the player is saved. A hidden run has to name a folder.
std::string mods_to_edit(const Options& opt) {
    if (!opt.mods_dir.empty()) return opt.mods_dir;
    return background_mode() ? std::string() : default_mods_dir();
}

}  // namespace

int run_editor(const Options& opt, const GameData& data) {
    const std::string mod = opt.editor_mod.empty() ? kDefaultMod : opt.editor_mod;
    if (!valid_mod_folder(mod))
        throw std::runtime_error("-editor: a mod name has only letters, digits, - and _: " + mod);
    const std::string path = find_level_path(data, opt.level.empty() ? std::string("1") : opt.level);
    LevelEditor editor(data, path, {mods_to_edit(opt), mod}, {opt.width, opt.height});
    if (opt.cam_set) editor.set_camera(opt.cam_x, opt.cam_y);

    Surface screen(opt.width, opt.height);
    if (!opt.script.empty() || !opt.shot_path.empty()) {
        run_script(opt, editor, screen);
        return 0;
    }
    Window window("Gruntz (re-gruntz), editor: " + mod, opt.width * opt.scale, opt.height * opt.scale);
    window.set_escape_closes(false);
    const Clock clock;
    double last = clock.seconds();
    while (window.pump_messages() && !editor.quit()) {
        const double now = clock.seconds();
        if (opt.quit_after > 0 && now > opt.quit_after) break;
        const ViewFit fit = fit_view(window.width(), window.height(), opt.width, opt.height, opt.integer_scale);
        if (fit.view_w != screen.width() || fit.view_h != screen.height()) {
            screen = Surface(fit.view_w, fit.view_h);
            editor.set_size(fit.view_w, fit.view_h);
        }
        editor.update(int((std::min)(now - last, 0.1) * 1000), window_input(window, fit));
        last = now;
        editor.draw(screen);
        window.present(screen, fit.dest_x, fit.dest_y, fit.dest_w, fit.dest_h);
        re::sleep_ms(10);
    }
    return 0;
}

}  // namespace gruntz
