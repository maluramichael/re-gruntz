#include "flow/pointer.h"

#include <algorithm>
#include <cstdlib>

namespace gruntz {

void window_to_surface(int window_x, int window_y, int window_w, int window_h, int surface_w, int surface_h, int& x, int& y) {
    if (window_x < 0 || window_y < 0) {
        x = y = -1;
        return;
    }
    x = int(static_cast<long long>(window_x) * surface_w / (std::max)(1, window_w));
    y = int(static_cast<long long>(window_y) * surface_h / (std::max)(1, window_h));
    x = (std::min)(x, surface_w - 1);
    y = (std::min)(y, surface_h - 1);
}

void view_size(int window_w, int window_h, int min_w, int min_h, int& w, int& h) {
    window_w = (std::max)(1, window_w);
    window_h = (std::max)(1, window_h);
    if (static_cast<long long>(window_w) * min_h >= static_cast<long long>(window_h) * min_w) {
        h = min_h;  // breiter als das Minimum: mehr links und rechts
        w = int(static_cast<long long>(window_w) * min_h / window_h);
    } else {
        w = min_w;  // höher: mehr oben und unten
        h = int(static_cast<long long>(window_h) * min_w / window_w);
    }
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
