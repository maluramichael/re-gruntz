#include "core/display_ini.h"

#include <cstdlib>

#include "core/ini_rules.h"
#include "re/settings_keys.h"

namespace gruntz {
namespace {

constexpr int kMaxWindowScale = 16;

std::string text_of(const re::IniFile& ini, const char* key) {
    return ini.get("", key).value_or("");
}

int number_of(const re::IniFile& ini, const char* key) {
    return std::atoi(text_of(ini, key).c_str());
}

}  // namespace

bool is_picture_size(int width, int height) {
    return width >= 320 && width <= 8192 && height >= 240 && height <= 8192;
}

void read_display_ini(const std::string& path, DisplaySettings& s) {
    re::IniFile ini(ini_rules());
    ini.load(path);
    const std::string window = text_of(ini, "window"), fullscreen = text_of(ini, "fullscreen");
    const std::string integer_scale = text_of(ini, "integer_scale"), borders = text_of(ini, "borders");
    if (window == "windowed") s.mode = "window";
    if (window == "borderless" || window == "fullscreen") s.mode = window;
    if (fullscreen == "borderless") s.fullscreen_mode = "borderless";
    if (fullscreen == "exclusive") s.fullscreen_mode = "fullscreen";
    s.integer_scale = re::settings::parse_switch(integer_scale).value_or(s.integer_scale);
    if (borders == "blur" || borders == "black") s.blur_borders = borders == "blur";
    const int width = number_of(ini, "width"), height = number_of(ini, "height");
    if (is_picture_size(width, height)) {
        s.width = width;
        s.height = height;
    }
    const int scale = number_of(ini, "window_scale");
    if (scale >= 1 && scale <= kMaxWindowScale) s.window_scale = scale;
}

bool write_display_ini(const std::string& path, const DisplaySettings& s, const std::string& seed) {
    re::IniFile ini(ini_rules());
    if (!open_for_change(ini, path, seed, "# re-gruntz, settings of the game and the launcher\n")) return false;
    ini.set("", "window", s.mode == "window" ? "windowed" : s.mode);
    ini.set("", "fullscreen", s.fullscreen_mode == "fullscreen" ? "exclusive" : "borderless");
    ini.set_bool("", "integer_scale", s.integer_scale);
    ini.set("", "borders", s.blur_borders ? "blur" : "black");
    return ini.save(path);
}

}  // namespace gruntz
