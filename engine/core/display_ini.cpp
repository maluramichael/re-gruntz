#include "core/display_ini.h"

#include "core/file.h"
#include "core/ini_rules.h"

namespace gruntz {
namespace {

std::string text_of(const re::IniFile& ini, const char* key) {
    return ini.get("", key).value_or("");
}

}  // namespace

void read_display_ini(const std::string& path, DisplaySettings& s) {
    re::IniFile ini(ini_rules());
    ini.load(path);
    const std::string window = text_of(ini, "window"), fullscreen = text_of(ini, "fullscreen");
    const std::string integer_scale = text_of(ini, "integer_scale"), borders = text_of(ini, "borders");
    if (window == "windowed") s.mode = "window";
    if (window == "borderless" || window == "fullscreen") s.mode = window;
    if (fullscreen == "borderless") s.fullscreen_mode = "borderless";
    if (fullscreen == "exclusive") s.fullscreen_mode = "fullscreen";
    if (integer_scale == "0" || integer_scale == "1") s.integer_scale = integer_scale == "1";
    if (borders == "blur" || borders == "black") s.blur_borders = borders == "blur";
}

bool write_display_ini(const std::string& path, const DisplaySettings& s) {
    re::IniFile ini(ini_rules());
    if (!ini.load(path))
        ini.parse(native_line_ends("# re-gruntz, Anzeige (Alt+Enter und der Launcher speichern hier)\n"));
    ini.set("", "window", s.mode == "window" ? "windowed" : s.mode);
    ini.set("", "fullscreen", s.fullscreen_mode == "fullscreen" ? "exclusive" : "borderless");
    ini.set_bool("", "integer_scale", s.integer_scale);
    ini.set("", "borders", s.blur_borders ? "blur" : "black");
    return ini.save(path);
}

}  // namespace gruntz
