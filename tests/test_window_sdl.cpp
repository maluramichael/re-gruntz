// The game's window on macOS and Linux: SDL events in, keys, characters and speed keys out. Windows: test_display.cpp.
#include <SDL.h>

#include <string>
#include <vector>

#include "check.h"
#include "platform/window.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

constexpr bool kHidden = false;

void key(SDL_Keycode code, bool down = true, int modifiers = KMOD_NONE, bool repeat = false) {
    SDL_Event e = {};
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = code;
    e.key.keysym.mod = Uint16(modifiers);
    e.key.repeat = repeat ? 1 : 0;
    SDL_PushEvent(&e);
}

void type(const char* text) {
    SDL_Event e = {};
    e.type = SDL_TEXTINPUT;
    SDL_strlcpy(e.text.text, text, sizeof(e.text.text));
    SDL_PushEvent(&e);
}

}  // namespace

GRUNTZ_TEST(window_sdl_keys) {
    using Keys = std::vector<int>;
    Window window("window_sdl_keys", 160, 120, kHidden);
    const auto press = [&](SDL_Keycode code) {
        key(code);
        key(code, false);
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

    constexpr bool kDown = true, kRepeated = true;
    key(SDLK_w);
    key(SDLK_w, kDown, KMOD_NONE, kRepeated);
    window.pump_messages();
    check(window.take_keys() == Keys{'W'} && window.key_down('W'), "held: one press");
}

GRUNTZ_TEST(window_sdl_text_and_wheel) {
    Window window("window_sdl_text", 160, 120, kHidden);
    type("a");
    window.pump_messages();
    check(window.take_text().empty(), "no text while it is off");
    window.set_text_input(true);
    type("Hi~");
    type("\xC3\xA4");
    window.pump_messages();
    check(window.take_text() == "Hi~", "printable ASCII");
    window.set_text_input(false);

    SDL_Event e = {};
    e.type = SDL_MOUSEWHEEL;
    e.wheel.y = 2;
    e.wheel.preciseY = 2.5f;
    SDL_PushEvent(&e);
    window.pump_messages();
    check(window.take_wheel() == 2 && window.take_wheel() == 0, "whole notches, the rest stays");
}
