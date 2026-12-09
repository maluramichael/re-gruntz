#include "flow/showcase.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace gruntz {

int parse_showcase_speed(const std::string& text) {
    if (text == "max") return kShowcaseUnlocked;
    const int n = std::atoi(text.c_str());
    return n >= 1 && n <= kMaxShowcaseSpeed ? n : 1;
}

bool parse_showcase_tile(const std::string& text, int& x, int& y, int& w, int& h) {
    int a = 0, b = 0, c = 0, d = 0;
    char tail = 0;
    if (std::sscanf(text.c_str(), "%d,%d,%d,%d%c", &a, &b, &c, &d, &tail) != 4 || c <= 0 || d <= 0) return false;
    x = a;
    y = b;
    w = c;
    h = d;
    return true;
}

double showcase_step_seconds(int step_ms, int speed, bool film, bool sound) {
    const int effective = film && !sound ? std::max(speed, kShowcaseFilmSpeed) : speed;
    return effective >= kShowcaseUnlocked ? 0.0 : step_ms / 1000.0 / effective;
}

double showcase_present_gap(double draw_seconds) {
    return std::clamp(2 * draw_seconds, 0.007, 0.25);
}

int showcase_speed_step(int speed, int direction) {
    if (direction > 0)
        return speed >= kShowcaseUnlocked ? speed : speed * 2 > kMaxShowcaseSpeed ? kShowcaseUnlocked : speed * 2;
    if (direction < 0) return speed >= kShowcaseUnlocked ? kMaxShowcaseSpeed : std::max(speed / 2, 1);
    return speed;
}

bool showcase_draws_every_step(int speed) {
    return speed <= 2;
}

std::string showcase_speed_caption(int speed) {
    return speed >= kShowcaseUnlocked ? "max" : std::to_string(speed) + "x";
}

std::string showcase_caption(const std::string& level, int helps, int speed) {
    return level + ", Hilfen: " + std::to_string(helps) + ", " + showcase_speed_caption(speed);
}

std::string showcase_end_caption(int won, int total, int helps) {
    if (won >= total) return "fertig, Hilfen: " + std::to_string(helps);
    return "Ende, " + std::to_string(won) + " von " + std::to_string(total) +
           " Leveln, Hilfen: " + std::to_string(helps);
}

}  // namespace gruntz
