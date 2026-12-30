#include <algorithm>
#include <utility>

#include "core/background.h"
#include "gfx/surface.h"
#include "platform/window.h"
#include "re/perf.h"
#include "re/viewport.h"

namespace gruntz {
namespace {

constexpr bool kShown = true;

re::WindowOptions window_options(bool visible, const re::Rect* tile) {
    re::WindowOptions options;
    options.tile = tile;
    options.background_env = "GRUNTZ_BACKGROUND";
    options.visible = visible;
    options.alt_enter_switches = !(visible && background_mode());
    options.events = true;
    return options;
}

// Nearest pixel, over the whole of out_w x out_h.
void stretch(const Surface& s, int out_w, int out_h, std::vector<uint32_t>& out) {
    out.resize(size_t(out_w) * size_t(out_h));
    std::vector<int> column(static_cast<size_t>(out_w));
    for (int x = 0; x < out_w; ++x) column[size_t(x)] = int(int64_t(x) * s.width() / out_w);
    uint32_t* to = out.data();
    for (int y = 0; y < out_h; ++y) {
        const uint32_t* row = s.pixels() + size_t(int64_t(y) * s.height() / out_h) * size_t(s.width());
        for (const int x : column) *to++ = row[x];
    }
}

}  // namespace

Window::Window(const std::string& title, int client_width, int client_height, bool visible)
    : re::Window(title, client_width, client_height, window_options(visible, nullptr)),
      visible_(visible),
      tiled_(false) {
    prepare();
}

Window::Window(const std::string& title, int client_width, int client_height, const re::Rect& tile)
    : re::Window(title, client_width, client_height, window_options(kShown, &tile)), visible_(kShown), tiled_(true) {
    prepare();
}

// Destroying the window sends messages, the members the hook uses are gone by then.
Window::~Window() {
    set_event_hook(nullptr);
}

bool Window::pump_messages() {
    const bool open = re::Window::pump_messages();
    collect();
    return open;
}

void Window::present(const Surface& s, bool whole_factor) {
    if (overlay_) overlay_->frame();
    // Black borders only come up where the picture leaves some of the window free, and it never does: with a free
    // factor anvil keeps the aspect ratio to the pixel, so a column could stay empty. The picture is stretched then.
    const int w = width(), h = height();
    const re::ViewRect r = re::fit_view(s.width(), s.height(), w, h, whole_factor);
    const bool covers = r.x <= 0 && r.y <= 0 && r.x + r.w >= w && r.y + r.h >= h;
    const bool blur_borders = false;
    set_presentation(whole_factor && covers, blur_borders);
    if (covers) {
        re::Window::present(s.pixels(), s.width(), s.height());
    } else {
        stretch(s, w, h, stretched_);
        re::Window::present(stretched_.data(), w, h);
    }
}

void Window::set_overlay(re::perf::Display* overlay) {
    overlay_ = overlay;
    re::Window::set_overlay(overlay);
}

void Window::set_mode(re::WindowMode m) {
    if (visible_ && background()) return;
    re::Window::set_mode(m);
}

void Window::set_fullscreen_mode(re::WindowMode m) {
    if (m == re::WindowMode::Windowed) return;
    fullscreen_mode_ = m;
    set_fullscreen_kind(m);
}

void Window::set_mouse_capture(bool allowed) {
    capture_allowed_ = allowed;
    set_mouse_confined(allowed);
}

// ---- Input ----

void Window::collect() {
    using Type = re::WindowEvent::Type;
    for (const re::WindowEvent& event : take_events()) {
        switch (event.type) {
            case Type::KeyDown:
                on_key_down(event);
                break;
            case Type::KeyUp:
                if (event.key == VK_MENU) alt_held_ = false;
                break;
            case Type::Text:  // also the codes of Backspace, Enter and Esc
                if (text_wanted_ && event.value >= 32 && event.value <= 126) text_ += char(event.value);
                break;
            case Type::ButtonDown:
                armed_ = true;
                break;
            case Type::FocusGained:
                focused_ = true;
                break;
            case Type::FocusLost:
                focused_ = alt_held_ = armed_ = false;
                pressed_.clear();
                break;
            default:
                break;
        }
        if (const int code = bar_key(event)) pressed_.push_back(code);
    }
}

void Window::on_key_down(const re::WindowEvent& event) {
    const int key = event.key;
    if (key == VK_MENU) alt_held_ = true;
    if (event.repeat) return;
    if (key == VK_OEM_PLUS || key == VK_ADD) speed_steps_.push_back(1);
    if (key == VK_OEM_MINUS || key == VK_SUBTRACT) speed_steps_.push_back(-1);
    const bool modifier = key == VK_SHIFT || key == VK_CONTROL || key == VK_MENU;
    if (modifier || (event.ctrl && alt_held_)) return;
    const bool by_character = key == VK_OEM_4 || key == VK_OEM_6 || key == VK_OEM_MINUS || key == VK_OEM_PLUS ||
                              key == VK_ADD || key == VK_SUBTRACT;
    pressed_.push_back(by_character ? VK_NONAME : key);
}

std::vector<int> Window::take_keys() {
    collect();
    return std::exchange(pressed_, {});
}

std::string Window::take_text() {
    collect();
    return std::exchange(text_, {});
}

std::vector<int> Window::take_speed_steps() {
    collect();
    return std::exchange(speed_steps_, {});
}

int Window::take_wheel() {
    wheel_ += re::Window::take_wheel();
    const int notches = wheel_ / re::kWheelNotch;
    wheel_ -= notches * re::kWheelNotch;
    return notches;
}

}  // namespace gruntz
