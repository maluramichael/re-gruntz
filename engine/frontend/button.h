#pragma once
// What the pages of the menu are made of, for the .cpp files of the frontend only.
#include <string>

#include "frontend/frontend.h"

namespace gruntz {

constexpr int kScreenW = 640;
constexpr int kScreenH = 480;

struct Frontend::Button {
    std::string id;
    std::string dir;   // Bildersatz im Archiv
    std::string text;  // statt Bild: Schrift MEDIUM (Optionen, eigene Level)
    bool enabled = false;
    Rect r;
    bool small = false;  // text in SMALL (list of open games)
};

}  // namespace gruntz
