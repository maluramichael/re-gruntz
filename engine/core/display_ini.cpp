#include "core/display_ini.h"

#include <sstream>

#include "core/file.h"

namespace gruntz {
namespace {

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

}  // namespace

void read_display_ini(const std::string& path, DisplaySettings& s) {
    std::string text;
    read_text_file(path, text);
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
        if (key == "window" && (value == "windowed" || value == "borderless" || value == "fullscreen"))
            s.mode = value == "windowed" ? "window" : value;
        else if (key == "fullscreen" && (value == "borderless" || value == "exclusive"))
            s.fullscreen_mode = value == "exclusive" ? "fullscreen" : "borderless";
        else if (key == "integer_scale" && (value == "0" || value == "1"))
            s.integer_scale = value == "1";
        else if (key == "borders" && (value == "blur" || value == "black"))
            s.blur_borders = value == "blur";
    }
}

bool write_display_ini(const std::string& path, const DisplaySettings& s) {
    std::ostringstream out;
    out << "# re-gruntz, Anzeige (Alt+Enter und der Launcher speichern hier)\n"
        << "window = " << (s.mode == "window" ? "windowed" : s.mode) << "\n"
        << "fullscreen = " << (s.fullscreen_mode == "fullscreen" ? "exclusive" : "borderless") << "\n"
        << "integer_scale = " << (s.integer_scale ? 1 : 0) << "\n"
        << "borders = " << (s.blur_borders ? "blur" : "black") << "\n";
    return write_text_file(path, out.str());
}

}  // namespace gruntz
