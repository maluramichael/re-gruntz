#pragma once
// The display settings in gruntz.ini, for gruntz.exe (app/options.cpp, Alt+Enter saves) and the launcher
// (launcher/gruntz.cpp). Lines "key = value", comments with # or ;. Unknown keys and values are skipped and stay when
// the file is written:
//   window = windowed|borderless|fullscreen, fullscreen = borderless|exclusive, integer_scale = 0|1,
//   borders = blur|black, width and height (picture size), window_scale (how often the picture is enlarged)
// The callers look after the background mode, which neither reads nor writes the file.
#include <string>

namespace gruntz {

struct DisplaySettings {
    std::string mode = "window";                 // window|borderless|fullscreen (as -mode)
    std::string fullscreen_mode = "borderless";  // where Alt+Enter goes: borderless or fullscreen
    bool integer_scale = true;
    bool blur_borders = true;
    int width = 640, height = 480;
    int window_scale = 1;
};

// 320x240 to 8192x8192.
bool is_picture_size(int width, int height);

// Reads what the file holds over the defaults in s. Without the file s stays as it is.
void read_display_ini(const std::string& path, DisplaySettings& s);
// Writes what the game itself changes: window mode, target of Alt+Enter, scaling and borders. Picture size and window
// scale may come from -res and -scale, only the launcher stores them. false if the file cannot be written.
// seed: see open_for_change.
bool write_display_ini(const std::string& path, const DisplaySettings& s, const std::string& seed = {});

}  // namespace gruntz
