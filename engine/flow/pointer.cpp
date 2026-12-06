#include "flow/pointer.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace gruntz {

void window_to_surface(int window_x, int window_y, const ViewFit& f, int& x, int& y) {
    if (window_x < 0 || window_y < 0) {
        x = y = -1;
        return;
    }
    // Mitte des Fensterpixels umrechnen, nicht seine linke obere Ecke: bei gebrochenem Faktor (1,5) träfe die Ecke
    // sonst den Nachbarpixel (test_display.cpp display_mouse_roundtrip).
    const long long dx = 2LL * (window_x - f.dest_x) + 1, dy = 2LL * (window_y - f.dest_y) + 1;
    x = int(std::floor(double(dx) * f.view_w / (2.0 * (std::max)(1, f.dest_w))));
    y = int(std::floor(double(dy) * f.view_h / (2.0 * (std::max)(1, f.dest_h))));
    x = (std::max)(0, (std::min)(x, f.view_w - 1));
    y = (std::max)(0, (std::min)(y, f.view_h - 1));
}

ViewFit fit_view(int window_w, int window_h, int min_w, int min_h, bool integer_scale) {
    ViewFit f;
    window_w = (std::max)(1, window_w);
    window_h = (std::max)(1, window_h);
    const double s = (std::min)(double(window_w) / min_w, double(window_h) / min_h);
    if (integer_scale && s >= 1) {
        const int down = int(std::floor(s)), up = int(std::floor(s + 0.5));
        const bool fits = min_w * up <= window_w * 1.1 && min_h * up <= window_h * 1.1;
        const int k = up > down && fits ? up : down;
        // Abrunden darf das Bild nicht viel kleiner machen: verliert es mehr als ein Viertel (zwischen 1x und 2x,
        // z. B. 1,78 wird 1, Menü und Welt winzig), dann gebrochen. Eigene Festlegung nach Projektinhabers Sichtung.
        if (k < s * 0.75) return fit_view(window_w, window_h, min_w, min_h, false);
        f.scale = k;
        f.view_w = (window_w + k - 1) / k;
        f.view_h = (window_h + k - 1) / k;
        f.dest_w = f.view_w * k;
        f.dest_h = f.view_h * k;
        f.dest_x = (window_w - f.dest_w) / 2;
        f.dest_y = (window_h - f.dest_h) / 2;
        return f;
    }
    if (static_cast<long long>(window_w) * min_h >= static_cast<long long>(window_h) * min_w) {
        f.view_h = min_h;  // breiter als das Minimum: mehr links und rechts
        f.view_w = int(static_cast<long long>(window_w) * min_h / window_h);
    } else {
        f.view_w = min_w;  // höher: mehr oben und unten
        f.view_h = int(static_cast<long long>(window_h) * min_w / window_w);
    }
    f.dest_w = window_w;
    f.dest_h = window_h;
    return f;
}

void PointerTracker::reset() {
    armed_ = false;
    pressed_ = dragging_ = false;
}

std::vector<PointerAction> PointerTracker::update(const PointerInput& in) {
    std::vector<PointerAction> out;
    if (!armed_) {
        // Erst reagieren, wenn beide Tasten einmal losgelassen waren (kein Durchklicken aus dem Menü).
        if (!in.left && !in.right) armed_ = true;
        was_left_ = in.left;
        was_right_ = in.right;
        return out;
    }
    const bool known = in.x >= 0 && in.y >= 0;
    if (known) {
        last_x_ = in.x;
        last_y_ = in.y;
    }
    if (in.left && !was_left_ && known) {
        pressed_ = true;
        dragging_ = false;
        start_x_ = in.x;
        start_y_ = in.y;
    }
    if (pressed_ && in.left && known &&
        (std::abs(in.x - start_x_) > kDragThreshold || std::abs(in.y - start_y_) > kDragThreshold))
        dragging_ = true;
    if (pressed_ && !in.left) {
        PointerAction a;
        a.shift = in.shift;
        a.ctrl = in.ctrl;
        if (dragging_) {
            a.kind = PointerAction::Kind::Box;
            a.x0 = start_x_;
            a.y0 = start_y_;
            a.x1 = last_x_;
            a.y1 = last_y_;
        } else {
            a.kind = PointerAction::Kind::Click;
            a.x0 = a.x1 = start_x_;
            a.y0 = a.y1 = start_y_;
        }
        out.push_back(a);
        pressed_ = dragging_ = false;
    }
    if (in.right && !was_right_ && known) {
        PointerAction a;
        a.kind = PointerAction::Kind::RightClick;
        a.x0 = a.x1 = in.x;
        a.y0 = a.y1 = in.y;
        a.shift = in.shift;
        a.ctrl = in.ctrl;
        out.push_back(a);
    }
    was_left_ = in.left;
    was_right_ = in.right;
    return out;
}

void PointerTracker::drag_rect(int& x0, int& y0, int& x1, int& y1) const {
    x0 = start_x_;
    y0 = start_y_;
    x1 = last_x_;
    y1 = last_y_;
}

}  // namespace gruntz
