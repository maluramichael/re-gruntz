// The parts of the game's window that only macOS and Linux have.
#include <SDL.h>

#include "platform/window.h"
#include "re/launcher/canvas.h"

// launcher/art/icon.png, put into the program by engine/CMakeLists.txt.
extern const unsigned char gruntz_window_icon[];
extern const unsigned int gruntz_window_icon_size;

namespace gruntz {

void show_error_box(const char* title, const char* text) {
    re::sdl::show_error_box(title, text);
}

void Window::prepare() {
    // macOS shows a generic icon in the Dock for a program without an app bundle.
    re::launcher::Picture icon;
    if (re::launcher::ui::decode_png(gruntz_window_icon, gruntz_window_icon_size, &icon))
        set_icon(icon.argb.data(), icon.width, icon.height);
}

// SDL names a key by its character, so no text input is needed. While that is on, macOS shows its accent popup for a
// held key.
int Window::bar_key(const re::WindowEvent& event) {
    if (event.type != re::WindowEvent::Type::KeyDown || event.repeat) return 0;
    if (event.ctrl || (SDL_GetModState() & (KMOD_ALT | KMOD_GUI)) != 0) return 0;
    switch (event.key) {
        case VK_OEM_4:
        case VK_OEM_6:
        case VK_OEM_MINUS:
        case VK_OEM_PLUS:
            return event.key;
        case VK_SUBTRACT:
            return VK_OEM_MINUS;
        case VK_ADD:
            return VK_OEM_PLUS;
        default:
            return 0;
    }
}

void Window::set_text_input(bool on) {
    collect();
    if (on != text_wanted_) text_.clear();
    text_wanted_ = on;
    re::Window::set_text_input(on);
}

}  // namespace gruntz
