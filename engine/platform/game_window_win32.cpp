// The parts of the game's window that only Windows has.
#include "core/wide_win32.h"
#include "platform/window.h"

namespace gruntz {

void show_error_box(const char* title, const char* text) {
    MessageBoxW(nullptr, wide(text).c_str(), wide(title).c_str(), MB_ICONERROR | MB_OK);
}

void Window::prepare() {
    // The process is aware of the screen's scaling once the window exists: as large as it would be without.
    const HDC screen = GetDC(nullptr);
    const int dpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(nullptr, screen);
    if (!tiled_ && dpi > 96) set_client_size(MulDiv(width(), dpi, 96), MulDiv(height(), dpi, 96));

    set_paint([] {});                  // the last picture stays while the frame is dragged, instead of black
    re::Window::set_text_input(true);  // '[' ']' '-' '+' count by the typed character, always
    set_event_hook([this](const void* message) { return on_message(*static_cast<const MSG*>(message)); });
    set_mouse_capture(true);
}

bool Window::on_message(const MSG& message) {
    constexpr LPARAM kRepeated = 1 << 30;
    switch (message.message) {
        case WM_CHAR:  // a held key types on in the chat only
            return !text_wanted_ && (message.lParam & kRepeated) != 0;
        case WM_ACTIVATE:
            if (LOWORD(message.wParam) != WA_INACTIVE) return false;
            break;
        case WM_ENTERSIZEMOVE:
            break;
        default:
            return false;
    }
    collect();  // a click from before
    armed_ = false;
    return false;
}

int Window::bar_key(const re::WindowEvent& event) {
    if (event.type != re::WindowEvent::Type::Text) return 0;
    switch (event.value) {
        case '[':
            return VK_OEM_4;
        case ']':
            return VK_OEM_6;
        case '-':
            return VK_OEM_MINUS;
        case '+':
        case '=':
            return VK_OEM_PLUS;
        default:
            return 0;
    }
}

void Window::set_text_input(bool on) {
    collect();
    if (on != text_wanted_) text_.clear();
    text_wanted_ = on;
}

bool Window::capture_armed() {
    collect();
    return armed_;
}

std::optional<RECT> Window::capture_target(bool assume_foreground) {
    if (!capture_allowed_ || !capture_armed() || tiled_ || (visible_ && background()) || minimized())
        return std::nullopt;
    if (!assume_foreground && !focused_) return std::nullopt;
    RECT area = {};
    GetClientRect(handle(), &area);
    MapWindowPoints(handle(), nullptr, reinterpret_cast<POINT*>(&area), 2);
    return area;
}

}  // namespace gruntz
