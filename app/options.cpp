#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "app.h"
#include "core/file.h"

namespace gruntz {

Options parse_options() {
    Options o;
    o.data_dir = exe_directory();
    for (int i = 1; i < __argc; ++i) {
        const std::string a = __argv[i];
        const bool has1 = i + 1 < __argc, has2 = i + 2 < __argc;
        if (a == "-data" && has1) o.data_dir = __argv[++i];
        else if (a == "-level" && has1) o.level = __argv[++i];
        else if (a == "-res" && has1) std::sscanf(__argv[++i], "%dx%d", &o.width, &o.height);
        else if (a == "-mode" && has1) o.mode = __argv[++i];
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
