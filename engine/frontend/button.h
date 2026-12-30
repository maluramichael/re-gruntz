#pragma once
// What the pages of the menu are made of, for the .cpp files of the frontend only.
#include <cstdlib>
#include <string>

#include "assets/rez_archive.h"
#include "frontend/frontend.h"

namespace gruntz {

constexpr int kScreenW = 640;
constexpr int kScreenH = 480;
inline constexpr bool kEnabled = true;  // add_button, add_text_button: Eintrag wählbar
inline constexpr int kTextWidth = 600;  // größte Zeilenbreite für Namen und Abspann
inline constexpr char kMenuImages[] = "STATEZ/MENU/IMAGEZ";

// Levelnummer aus "AREAn/WORLDZ/LEVELk.WWD" -> k, 0 bei Training oder fremden Pfaden.
inline int level_number(const std::string& path) {
    const std::string p = normalize_rez_path(path);
    const size_t at = p.rfind("/LEVEL");
    return at == std::string::npos ? 0 : std::atoi(p.c_str() + at + 6);
}

// Gebiet aus einem Levelpfad: "AREA3/..." -> 3, Trainingslevel -> 0.
inline int area_of(const std::string& path) {
    const std::string p = normalize_rez_path(path);
    if (p.find("/TRAINING") != std::string::npos) return 0;
    if (p.compare(0, 4, "AREA") == 0 && p.size() > 4 && p[4] >= '1' && p[4] <= '8') return p[4] - '0';
    return 1;
}

struct Frontend::Button {
    std::string id;
    std::string dir;   // Bildersatz im Archiv
    std::string text;  // statt Bild: Schrift MEDIUM (Optionen, eigene Level)
    bool enabled = false;
    Rect r;
    bool small = false;  // text in SMALL (list of open games)
};

}  // namespace gruntz
