#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "platform/win_types.h"
#include "re/window.h"

namespace gruntz {

class Surface;

// Error message for the user. Only for runs with someone watching, never in background mode.
void show_error_box(const char* title, const char* text);

// The game's window: re::Window of anvil (Win32 or SDL2) with the input the session asks for. Alt+Enter switches
// between the window and the full screen of set_fullscreen_mode (borderless by default). In background mode
// (core/background.h) the window stands outside all screens, is never activated and never changes its mode.
class Window : private re::Window {
public:
    // visible = false: never shown, for tests.
    Window(const std::string& title, int client_width, int client_height, bool visible = true);
    // The window of the showcase (handbook 31) with exactly this outer rectangle, in real pixels: it never takes the
    // focus by itself, only a click gives it, never changes its mode and never holds the mouse.
    Window(const std::string& title, int client_width, int client_height, const re::Rect& tile);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    Window(Window&&) = delete;
    Window& operator=(Window&&) = delete;

    // Handles all pending messages. false as soon as the window was closed.
    bool pump_messages();
    using re::Window::set_escape_closes;

    // Shows the picture. whole_factor: enlarged by a whole factor and centered (flow/pointer.h fit_view with a scale),
    // otherwise stretched over the whole window.
    void present(const Surface& s, bool whole_factor = false);
    // The performance display that present() counts the frame for and draws on top, never into the picture. nullptr:
    // none. It must live as long as it is set.
    void set_overlay(re::perf::Display* overlay);

    using re::Window::height;
    using re::Window::mode;
    using re::Window::planned_rect;
    using re::Window::take_mode_changed;
    using re::Window::width;
    void set_mode(re::WindowMode m);
    // The full screen Alt+Enter switches to, Windowed is ignored.
    void set_fullscreen_mode(re::WindowMode m);
    re::WindowMode fullscreen_mode() const { return fullscreen_mode_; }
    // Display mode of the exclusive full screen. Only Windows has one.
#ifdef _WIN32
    using re::Window::set_exclusive_size;
#else
    void set_exclusive_size(int /*w*/, int /*h*/) {}
#endif

    using re::Window::key_down;
    using re::Window::mouse_left;
    using re::Window::mouse_right;
    using re::Window::mouse_seen;
    using re::Window::mouse_x;
    using re::Window::mouse_y;
    using re::Window::set_cursor_hidden;
    // May the window hold the mouse (in a level yes, in the menu no)? It does so from a click into the picture on until
    // the focus is lost or the frame is dragged. Call every frame.
    void set_mouse_capture(bool allowed);
    // Is the window in front? Only then the mouse at the edge scrolls.
    bool has_focus() const { return focused_; }
    // Ctrl alone. Ctrl+Alt is AltGr and types a character.
    bool ctrl_down() const { return key_down(VK_CONTROL) && !key_down(VK_MENU); }

    // Keys pressed since the last call as key codes (flow/keys.h), once per press, without Shift, Ctrl and Alt.
    // '[' ']' '-' '+' count by the typed character ('=' like '+'), not by the place of the key: VK_OEM_4, VK_OEM_6,
    // VK_OEM_MINUS and VK_OEM_PLUS stand for the character here. The keys with these codes and + - of the number pad
    // give VK_NONAME ("any key"). AltGr gives only the character: AltGr+8 is '[' and no 8.
    std::vector<int> take_keys();
    // Typed characters for the chat, by the keyboard layout of the player: printable ASCII, repeats too. Off by
    // default, switching drops what was not read.
    void set_text_input(bool on);
    std::string take_text();
    // Speed keys of the showcase since the last call: 1 for each press of +, -1 for each of -, without repeats.
    std::vector<int> take_speed_steps();
    // Whole notches of the wheel since the last call, positive away from the user.
    int take_wheel();

#ifdef _WIN32
    using re::Window::handle;
    // For the tests: did a click into the picture arm the capture, and which rectangle of the screen would hold the
    // mouse. assume_foreground: as if the window was in front.
    bool capture_armed();
    std::optional<RECT> capture_target(bool assume_foreground);
#endif

private:
    friend struct WindowTestAccess;  // tests/test_window_sdl.cpp
    void prepare();                  // what each system needs, game_window_win32.cpp and game_window_sdl.cpp
    void collect();                  // sorts the events of anvil into the members below
    void on_key_down(const re::WindowEvent& event);
    // The code take_keys() gives for '[' ']' '-' '+' if this event types one, otherwise 0.
    static int bar_key(const re::WindowEvent& event);
#ifdef _WIN32
    bool on_message(const MSG& message);  // true: anvil does not see it
#endif

    const bool visible_;
    const bool tiled_;
    re::WindowMode fullscreen_mode_ = re::WindowMode::Borderless;
    re::perf::Display* overlay_ = nullptr;
    std::vector<uint32_t> stretched_;  // for present()
    bool focused_ = false;
    bool alt_held_ = false;
    bool capture_allowed_ = false;
    bool armed_ = false;
    std::vector<int> pressed_;
    std::vector<int> speed_steps_;
    bool text_wanted_ = false;
    std::string text_;
    int wheel_ = 0;  // less than a notch
};

}  // namespace gruntz
