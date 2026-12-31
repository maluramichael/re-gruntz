// The game's window on macOS and Linux: SDL events in, keys, characters and speed keys out. Windows: test_display.cpp.
#include <SDL.h>

#include <string>
#include <vector>

#include "check.h"
#include "platform/window.h"

// Wheel and text go straight into the window: sdl2-compat (SDL2 on top of SDL3, what Homebrew installs as sdl2) crashes
// on a text that comes through SDL_PushEvent and loses preciseY. Events of a real device are not affected.
namespace re::sdl {
struct WindowTestAccess {
    static void handle(Window& w, const SDL_Event& e) { w.handle_event(&e); }
};
}  // namespace re::sdl

namespace gruntz {
struct WindowTestAccess {
    static void handle(Window& w, const SDL_Event& e) { re::sdl::WindowTestAccess::handle(w, e); }
};
}  // namespace gruntz

using namespace gruntz;
using gruntz::test::check;

namespace {

constexpr bool kHidden = false;

void key(SDL_EventType type, SDL_Keycode code, int repeat = 0) {
    SDL_Event e = {};
    e.type = type;
    e.key.keysym.sym = code;
    e.key.repeat = Uint8(repeat);
    SDL_PushEvent(&e);
}

void type(Window& window, const char* text) {
    SDL_Event e = {};
    e.type = SDL_TEXTINPUT;
    SDL_strlcpy(e.text.text, text, sizeof(e.text.text));
    WindowTestAccess::handle(window, e);
}

}  // namespace

GRUNTZ_TEST(window_sdl_keys) {
    using Keys = std::vector<int>;
    Window window("window_sdl_keys", 160, 120, kHidden);
    const auto press = [&](SDL_Keycode code) {
        key(SDL_KEYDOWN, code);
        key(SDL_KEYUP, code);
        window.pump_messages();
        return window.take_keys();
    };
    window.pump_messages();
    window.take_keys();
    check(press(SDLK_a) == Keys{'A'}, "a letter, also if it was let go in the same frame");
    check(press(SDLK_LEFTBRACKET) == Keys({VK_NONAME, VK_OEM_4}), "'['");
    check(press(SDLK_EQUALS) == Keys({VK_NONAME, VK_OEM_PLUS}), "'=' counts like '+'");
    check(press(SDLK_KP_MINUS) == Keys({VK_NONAME, VK_OEM_MINUS}), "- of the number pad");
    check(press(SDLK_LSHIFT).empty(), "Shift alone is no key");
    check(window.take_speed_steps() == Keys({1, -1}), "speed keys");

    constexpr int kRepeated = 1;
    key(SDL_KEYDOWN, SDLK_w);
    key(SDL_KEYDOWN, SDLK_w, kRepeated);
    window.pump_messages();
    check(window.take_keys() == Keys{'W'} && window.key_down('W'), "held: one press");
}

GRUNTZ_TEST(window_sdl_text_and_wheel) {
    Window window("window_sdl_text", 160, 120, kHidden);
    type(window, "a");
    window.pump_messages();
    check(window.take_text().empty(), "no text while it is off");
    window.set_text_input(true);
    type(window, "Hi~");
    type(window, "\xC3\xA4");
    window.pump_messages();
    check(window.take_text() == "Hi~", "printable ASCII");
    window.set_text_input(false);

    SDL_Event e = {};
    e.type = SDL_MOUSEWHEEL;
    e.wheel.y = 2;
    e.wheel.preciseY = 2.5f;
    WindowTestAccess::handle(window, e);
    window.pump_messages();
    check(window.take_wheel() == 2 && window.take_wheel() == 0, "whole notches, the rest stays");
}
