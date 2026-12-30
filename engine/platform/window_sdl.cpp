// Fenster unter macOS: Adapter von gruntz::Window auf re::sdl::Window (anvil::sdl, SDL2). Unter Windows: window.cpp.
// anvil zeigt das Bild, schaltet mit Option/Alt/Cmd+Enter zwischen Fenster und Vollbild um (randlos, der Bildschirm
// wird nie umgestellt), fängt die Maus und hält Tasten- und Mauszustand. Was anvil nicht liefert, kommt über einen
// SDL-Ereignisbeobachter (SDL_AddEventWatch): Mausrad, Zeichentasten [ ] - + = (nach der Belegung des Spielers, wie
// WM_CHAR unter Windows) und die Tempotasten des Schaufensters.
#include <SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <stdexcept>

#include "core/background.h"
#include "gfx/surface.h"
#include "platform/window.h"
#include "re/launcher/canvas.h"
#include "re/perf.h"
#include "re/sdl/window.h"

// launcher/art/icon.png, put into the program by engine/CMakeLists.txt.
extern const unsigned char gruntz_window_icon[];
extern const unsigned int gruntz_window_icon_size;

namespace gruntz {
namespace {

re::WindowMode to_anvil(Window::Mode m) {
    return m == Window::Mode::Windowed     ? re::WindowMode::Windowed
           : m == Window::Mode::Borderless ? re::WindowMode::Borderless
                                           : re::WindowMode::Exclusive;
}

Window::Mode from_anvil(re::WindowMode m) {
    return m == re::WindowMode::Windowed     ? Window::Mode::Windowed
           : m == re::WindowMode::Borderless ? Window::Mode::Borderless
                                             : Window::Mode::Fullscreen;
}

}  // namespace

void show_error_box(const char* title, const char* text) {
    re::sdl::show_error_box(title, text);
}

// Sammelt, was anvil::sdl::Window nicht weitergibt. Der Beobachter läuft in dem Faden, der das Ereignis einreiht (der
// Hauptfaden), die Mutex schützt trotzdem gegen Ausnahmen.
struct Window::Events {
    std::mutex lock;
    double wheel = 0;  // Rasten, nach oben positiv
    std::string typed;
    std::vector<int> speed_steps;

    static int watch(void* self, SDL_Event* e) {
        auto* ev = static_cast<Events*>(self);
        std::lock_guard<std::mutex> guard(ev->lock);
        if (e->type == SDL_MOUSEWHEEL) {
            double y = e->wheel.preciseY;
            if (e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED) y = -y;
            ev->wheel += y;
        } else if (e->type == SDL_KEYDOWN && !e->key.repeat) {
            const SDL_Keysym& k = e->key.keysym;
            const bool plain = !(k.mod & (KMOD_CTRL | KMOD_ALT | KMOD_GUI));
            const SDL_Keycode sym = k.sym;
            if (sym == SDLK_EQUALS || sym == SDLK_PLUS || sym == SDLK_KP_PLUS) ev->speed_steps.push_back(1);
            if (sym == SDLK_MINUS || sym == SDLK_KP_MINUS) ev->speed_steps.push_back(-1);
            if (plain) {
                if (sym == SDLK_LEFTBRACKET) ev->typed += '[';
                if (sym == SDLK_RIGHTBRACKET) ev->typed += ']';
                if (sym == SDLK_MINUS || sym == SDLK_KP_MINUS) ev->typed += '-';
                if (sym == SDLK_EQUALS || sym == SDLK_PLUS || sym == SDLK_KP_PLUS) ev->typed += '+';
            }
        }
        return 0;
    }
};

Window::Window(const std::string& title, int client_width, int client_height, bool visible)
    : Window(title, client_width, client_height, Placement{visible, nullptr}) {}

Window::Window(const std::string& title, int client_width, int client_height, const Tile& tile)
    : Window(title, client_width, client_height, Placement{true, &tile}) {}

Window::Window(const std::string& title, int client_width, int client_height, const Placement& placement)
    : visible_(placement.visible), spectator_(placement.tile != nullptr) {
    re::Rect rect;
    if (placement.tile) {
        const Tile& t = *placement.tile;
        rect = {t.x, t.y, t.x + t.w, t.y + t.h};
    }
    background_ = background_mode();
    sdl_ = std::make_unique<re::sdl::Window>(title, client_width, client_height, placement.tile ? &rect : nullptr,
                                             "GRUNTZ_BACKGROUND");
    // Das Bild kommt in Fenstergröße an: nichts strecken, gebrochen einpassen ist dann 1:1.
    const bool integer = false, blur_borders = false;
    sdl_->set_presentation(integer, blur_borders);
    // macOS shows a generic icon in the Dock for a program without an app bundle.
    re::launcher::Picture icon;
    if (re::launcher::ui::decode_png(gruntz_window_icon, gruntz_window_icon_size, &icon))
        sdl_->set_icon(icon.argb.data(), icon.width, icon.height);
    // Testfenster (visible = false) bleibt unsichtbar.
    if (!visible_ && sdl_->native_handle()) SDL_HideWindow(static_cast<SDL_Window*>(sdl_->native_handle()));
    events_ = std::make_unique<Events>();
    SDL_AddEventWatch(&Events::watch, events_.get());
    sync();
}

Window::~Window() {
    if (events_) SDL_DelEventWatch(&Events::watch, events_.get());
}

bool Window::has_focus() const {
    if (!sdl_ || !sdl_->native_handle()) return false;
    return (SDL_GetWindowFlags(static_cast<SDL_Window*>(sdl_->native_handle())) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

HWND Window::handle() const {
    return sdl_ ? sdl_->native_handle() : nullptr;
}

void Window::sync() {
    width_ = sdl_->width();
    height_ = sdl_->height();
    for (int k = 0; k < 256; ++k) keys_[k] = sdl_->key_down(k);
    mouse_x_ = sdl_->mouse_x();
    mouse_y_ = sdl_->mouse_y();
    mouse_left_ = sdl_->mouse_left();
    mouse_right_ = sdl_->mouse_right();
    mouse_seen_ = sdl_->mouse_seen();
    mode_ = from_anvil(sdl_->mode());
    if (sdl_->take_mode_changed()) toggle_requested_ = true;
}

bool Window::pump_messages() {
    sdl_->set_escape_closes(escape_closes_);
    sdl_->set_fullscreen_kind(to_anvil(fullscreen_mode_));
    sdl_->set_cursor_hidden(!system_cursor_);
    const bool open = sdl_->pump_messages();
    sync();
    closed_ = !open;
    return open;
}

void Window::set_overlay(re::perf::Display* overlay) {
    overlay_ = overlay;
    sdl_->set_overlay(overlay);  // anvil draws it
}

void Window::present(const Surface& s, int x, int y, int w, int h) {
    if (overlay_) overlay_->frame();
    const int fw = sdl_->width(), fh = sdl_->height();
    if (w <= 0 || h <= 0) {
        x = y = 0;
        w = fw;
        h = fh;
    }
    if (x == 0 && y == 0 && w == fw && h == fh && s.width() == fw && s.height() == fh) {
        sdl_->present(s.pixels(), fw, fh);
        return;
    }
    // Das Spiel passt das Bild selbst ein (fit_view): auf das Zielrechteck strecken (nächster Nachbar), Rest schwarz.
    frame_.assign(size_t(fw) * size_t(fh), 0xFF000000u);
    const int x0 = (std::max)(0, x), x1 = (std::min)(fw, x + w);
    const int y0 = (std::max)(0, y), y1 = (std::min)(fh, y + h);
    if (x1 > x0 && y1 > y0 && s.width() > 0 && s.height() > 0) {
        std::vector<int> src_x(size_t(x1 - x0));
        for (int dx = x0; dx < x1; ++dx)
            src_x[size_t(dx - x0)] = (std::min)(s.width() - 1, int((int64_t(dx - x) * s.width()) / w));
        for (int dy = y0; dy < y1; ++dy) {
            const int sy = (std::min)(s.height() - 1, int((int64_t(dy - y) * s.height()) / h));
            const uint32_t* row = s.pixels() + size_t(sy) * size_t(s.width());
            uint32_t* out = frame_.data() + size_t(dy) * size_t(fw);
            for (int dx = x0; dx < x1; ++dx) out[dx] = row[src_x[size_t(dx - x0)]];
        }
    }
    sdl_->present(frame_.data(), fw, fh);
}

void Window::set_mode(Mode m) {
    sdl_->set_mode(to_anvil(m));
    mode_ = from_anvil(sdl_->mode());
}

bool Window::take_fullscreen_toggle() {
    const bool t = toggle_requested_;
    toggle_requested_ = false;
    return t;
}

void Window::set_mouse_capture(bool allowed) {
    capture_allowed_ = allowed;
    sdl_->set_mouse_confined(allowed);
}

std::optional<RECT> Window::capture_target(bool) const {
    RECT r;
    if (sdl_->clip_rect(r)) return r;
    return std::nullopt;
}

std::vector<int> Window::take_keys() {
    std::vector<int> out;
    const bool alt_gr = keys_[VK_CONTROL] && keys_[VK_MENU];
    for (int k = VK_BACK; k < 256; ++k) {
        const bool was_held = was_down_[k];
        was_down_[k] = keys_[k];
        const bool modifier = k == VK_SHIFT || k == VK_CONTROL || k == VK_MENU;
        const bool alt_enter = k == VK_RETURN && keys_[VK_MENU];  // schaltet um und ist kein Enter fürs Menü
        if (!keys_[k] || was_held || alt_gr || modifier || alt_enter) continue;
        const bool by_char = k == VK_OEM_4 || k == VK_OEM_6 || k == VK_OEM_MINUS || k == VK_OEM_PLUS;
        out.push_back(by_char ? VK_NONAME : k);
    }
    {
        std::lock_guard<std::mutex> guard(events_->lock);
        typed_ = events_->typed;
        events_->typed.clear();
    }
    for (const char ch : typed_)
        out.push_back(ch == '[' ? VK_OEM_4 : ch == ']' ? VK_OEM_6 : ch == '-' ? VK_OEM_MINUS : VK_OEM_PLUS);
    typed_.clear();
    return out;
}

void Window::set_text_input(bool on) {
    sdl_->set_text_input(on);
}

std::string Window::take_text() {
    std::string text = sdl_->take_text();  // UTF-8
    text.erase(std::remove_if(text.begin(), text.end(), [](char c) { return c < 32 || c > 126; }), text.end());
    return text;
}

std::vector<int> Window::take_speed_steps() {
    std::vector<int> out;
    std::lock_guard<std::mutex> guard(events_->lock);
    out.swap(events_->speed_steps);
    return out;
}

int Window::take_wheel() {
    std::lock_guard<std::mutex> guard(events_->lock);
    const int notches = int(std::trunc(events_->wheel));
    events_->wheel -= notches;
    return notches;
}

}  // namespace gruntz
