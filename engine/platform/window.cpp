#include "platform/window.h"

#include <windowsx.h>

#include <stdexcept>
#include <utility>

#include <re/background.h>
#include <re/perf.h>
#include "core/background.h"
#include "core/wide_win32.h"
#include "gfx/surface.h"
#include "platform/gdi_blit_win32.h"

namespace gruntz {
namespace {
const char kClassName[] = "GruntzEngineWindow";
const UINT kReapplyMode =
    WM_APP + 1;                 // Vollbild nach Alt+Tab zurück wiederherstellen (nachgereicht, nicht verschachtelt)
constexpr int kRevealPos = 80;  // linke obere Ecke eines per Taskleiste aufgeholten Hintergrundfensters
}  // namespace

namespace {

// Eigene Pixel statt Hochskalierung durch Windows bei 125/150 % Anzeigegröße (sonst unscharf). Die Funktion gibt es
// erst ab Vista, darum per GetProcAddress: XP kennt keine Skalierung und startet so weiter. Ergebnis: Prozent der
// 96-dpi-Größe.
int dpi_percent() {
    using SetDpiAwareFn = BOOL(WINAPI*)();
    if (auto fn = reinterpret_cast<SetDpiAwareFn>(GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDPIAware")))
        fn();
    HDC screen_dc = GetDC(nullptr);
    const int dpi = GetDeviceCaps(screen_dc, LOGPIXELSX);
    ReleaseDC(nullptr, screen_dc);
    return dpi > 96 ? dpi * 100 / 96 : 100;
}

void register_window_class(HINSTANCE inst, WNDPROC proc) {
    WNDCLASSA wc = {};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hIcon = LoadIconA(inst, MAKEINTRESOURCEA(1));  // app/gruntz.rc, fehlt in gruntz_test (dann NULL)
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = kClassName;
    RegisterClassA(&wc);  // schlägt beim zweiten Fenster fehl, das ist in Ordnung
}

// Kachel auf keinem Bildschirm (Test): nicht in die Taskleiste.
DWORD tile_ex_style(const Window::Tile* tile) {
    if (!tile) return 0;
    const RECT r = {tile->x, tile->y, tile->x + tile->w, tile->y + tile->h};
    return WS_EX_NOACTIVATE | (MonitorFromRect(&r, MONITOR_DEFAULTTONULL) ? WS_EX_APPWINDOW : 0);
}

}  // namespace

Window::Window(const std::string& title, int client_width, int client_height, bool visible)
    : Window(title, client_width, client_height, Placement{visible, nullptr}) {}

Window::Window(const std::string& title, int client_width, int client_height, const Tile& tile)
    : Window(title, client_width, client_height, Placement{true, &tile}) {}

Window::Window(const std::string& title, int client_width, int client_height, const Placement& placement)
    : visible_(placement.visible), spectator_(placement.tile != nullptr) {
    const Tile* tile = placement.tile;
    const int percent = dpi_percent();
    client_width = client_width * percent / 100;  // Startfenster so groß wie ohne die Einstellung
    client_height = client_height * percent / 100;
    HINSTANCE inst = GetModuleHandleA(nullptr);
    register_window_class(inst, &Window::window_proc);

    const DWORD style = WS_OVERLAPPEDWINDOW;
    RECT rc = {0, 0, client_width, client_height};
    AdjustWindowRect(&rc, style, FALSE);
    const DWORD ex_style = tile_ex_style(tile);
    hwnd_ = CreateWindowExA(ex_style, kClassName, title.c_str(), style, CW_USEDEFAULT, CW_USEDEFAULT,
                            rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, inst, this);
    if (!hwnd_) throw std::runtime_error("Fenster ließ sich nicht anlegen");
    width_ = client_width;
    height_ = client_height;
    background_ = background_mode();
    if (visible_) show(tile);
}

// Fenster zeigen: auf die Kachel, im Hintergrundmodus außerhalb aller Bildschirme, sonst normal.
void Window::show(const Tile* tile) {
    if (tile) {
        // Erst auf die Kachel, beim ersten Zeigen SWP_SHOWWINDOW statt ShowWindow (HANDBUCH.md Abschnitt 18).
        SetWindowPos(hwnd_, HWND_NOTOPMOST, tile->x, tile->y, tile->w, tile->h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        RECT client;
        GetClientRect(hwnd_, &client);
        width_ = client.right;
        height_ = client.bottom;
    } else if (background_) {
        // Hintergrundmodus: nie Fokus und außerhalb aller Bildschirme, sonst blitzt das Fenster bei jedem Testlauf auf
        // (HANDBUCH.md Abschnitt 18). Erst verschieben, dann zeigen.
        SetWindowPos(hwnd_, HWND_BOTTOM, re::kBackgroundPos, re::kBackgroundPos, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
        ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    } else {
        ShowWindow(hwnd_, SW_SHOW);
    }
    UpdateWindow(hwnd_);
}

void show_error_box(const char* title, const char* text) {
    MessageBoxW(nullptr, wide(text).c_str(), wide(title).c_str(), MB_ICONERROR | MB_OK);
}

bool Window::has_focus() const {
    return GetForegroundWindow() == hwnd_;
}

Window::~Window() {
    disarm();
    restore_display();
    if (hwnd_) DestroyWindow(hwnd_);
}

void Window::restore_display() {
    if (!display_changed_) return;
    ChangeDisplaySettingsExA(display_device_, nullptr, nullptr, 0, nullptr);
    display_changed_ = false;
}

bool Window::take_fullscreen_toggle() {
    const bool t = toggle_requested_;
    toggle_requested_ = false;
    return t;
}

std::vector<int> Window::take_keys() {
    const bool alt_gr = keys_[VK_CONTROL] && keys_[VK_MENU];
    std::vector<int> out;
    for (int k = VK_BACK; k < 256; ++k) {
        const bool pressed = keys_[k] && !was_down_[k];
        was_down_[k] = keys_[k];
        if (!pressed || alt_gr || k == VK_SHIFT || k == VK_CONTROL || k == VK_MENU) continue;
        if (k == VK_RETURN && keys_[VK_MENU]) continue;  // Alt+Enter schaltet um und ist kein Enter fürs Menü
        const bool by_char =
            k == VK_OEM_4 || k == VK_OEM_6 || k == VK_OEM_MINUS || k == VK_OEM_PLUS || k == VK_ADD || k == VK_SUBTRACT;
        out.push_back(by_char ? VK_NONAME : k);
    }
    for (const char ch : typed_)
        out.push_back(ch == '[' ? VK_OEM_4 : ch == ']' ? VK_OEM_6 : ch == '-' ? VK_OEM_MINUS : VK_OEM_PLUS);
    typed_.clear();
    return out;
}

void Window::set_text_input(bool on) {
    if (on != text_input_) text_.clear();
    text_input_ = on;
}

std::string Window::take_text() {
    return std::exchange(text_, std::string());
}

std::vector<int> Window::take_speed_steps() {
    std::vector<int> out;
    out.swap(speed_steps_);
    return out;
}

int Window::take_wheel() {
    const int notches = wheel_ / WHEEL_DELTA;
    wheel_ -= notches * WHEEL_DELTA;
    return notches;
}

void Window::set_mouse_capture(bool allowed) {
    capture_allowed_ = allowed;
    apply_clip();
}

std::optional<RECT> Window::capture_target(bool assume_foreground) const {
    // Hintergrundmodus: ein sichtbares Fenster fängt nie (ein unsichtbares Testfenster ist ohnehin nie vorne).
    if (!capture_allowed_ || !armed_ || spectator_ || (background_ && visible_) || IsIconic(hwnd_)) return std::nullopt;
    if (!assume_foreground && GetForegroundWindow() != hwnd_) return std::nullopt;
    RECT rc;
    GetClientRect(hwnd_, &rc);
    POINT tl = {rc.left, rc.top}, br = {rc.right, rc.bottom};
    ClientToScreen(hwnd_, &tl);
    ClientToScreen(hwnd_, &br);
    return RECT{tl.x, tl.y, br.x, br.y};
}

void Window::apply_clip() {
    const std::optional<RECT> t = capture_target(false);
    if (t) {
        ClipCursor(&*t);
        clipped_ = true;
    } else if (clipped_) {
        ClipCursor(nullptr);  // nur ein eigenes Rechteck lösen, nie das eines anderen Programms
        clipped_ = false;
    }
}

void Window::disarm() {
    armed_ = false;
    apply_clip();
}

void Window::set_mode(Mode m) {
    if ((spectator_ || (background_ && visible_)) && m != Mode::Windowed)
        return;  // Schaufenster, Hintergrundmodus: nie Vollbild
    if (mode_ == Mode::Windowed && m != Mode::Windowed) {
        placement_.length = sizeof(placement_);
        GetWindowPlacement(hwnd_, &placement_);
    }
    mode_ = m;
    const DWORD shown = visible_ ? WS_VISIBLE : 0;
    if (m == Mode::Windowed) {
        restore_display();
        SetWindowLongPtrA(hwnd_, GWL_STYLE, WS_OVERLAPPEDWINDOW | shown);
        if (placement_.length) SetWindowPlacement(hwnd_, &placement_);
        SetWindowPos(hwnd_, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED | SWP_NOACTIVATE);
        return;
    }
    MONITORINFOEXA mi = {};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoA(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST), &mi);
    if (m == Mode::Fullscreen && !display_changed_) {
        DEVMODEA dm = {};
        dm.dmSize = sizeof(dm);
        dm.dmPelsWidth = DWORD(fullscreen_w_);
        dm.dmPelsHeight = DWORD(fullscreen_h_);
        dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
        if (ChangeDisplaySettingsExA(mi.szDevice, &dm, nullptr, CDS_FULLSCREEN, nullptr) == DISP_CHANGE_SUCCESSFUL) {
            display_changed_ = true;
            lstrcpynA(display_device_, mi.szDevice, sizeof(display_device_));
            GetMonitorInfoA(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST), &mi);  // neue Größe des Bildschirms
        } else {
            mode_ = Mode::Borderless;  // Auflösung geht nicht: randlos in der jetzigen
        }
    } else if (m == Mode::Borderless) {
        restore_display();
        GetMonitorInfoA(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST), &mi);
    }
    const RECT& r = mi.rcMonitor;
    SetWindowLongPtrA(hwnd_, GWL_STYLE, WS_POPUP | shown);
    SetWindowPos(hwnd_, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top,
                 SWP_FRAMECHANGED | (visible_ ? SWP_SHOWWINDOW : SWP_NOACTIVATE));
}

bool Window::pump_messages() {
    MSG msg;
    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) closed_ = true;
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return !closed_;
}

void Window::present(const Surface& s, int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) {
        x = y = 0;
        w = width_;
        h = height_;
    }
    const re::perf::Image* overlay = nullptr;
    if (overlay_) {
        overlay_->frame();
        overlay = overlay_->image(width_, height_);
    }
    HDC dc = GetDC(hwnd_);
    gdi_blit(dc, s, RECT{x, y, x + w, y + h}, overlay);
    ReleaseDC(hwnd_, dc);
}

void Window::set_overlay(re::perf::Display* overlay) {
    overlay_ = overlay;
}

LRESULT CALLBACK Window::window_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTA*>(lp);
        SetWindowLongPtrA(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* self = reinterpret_cast<Window*>(GetWindowLongPtrA(hwnd, GWLP_USERDATA));
    if (self && self->hwnd_ == hwnd) return self->handle_message(msg, wp, lp);
    return DefWindowProcA(hwnd, msg, wp, lp);
}

LRESULT Window::handle_message(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CLOSE:
            if (revealed_) {  // aufgeholtes Hintergrundfenster: wieder wegschicken, der Lauf geht weiter
                revealed_ = false;
                SetWindowPos(hwnd_, HWND_BOTTOM, re::kBackgroundPos, re::kBackgroundPos, 0, 0,
                             SWP_NOSIZE | SWP_NOACTIVATE);
                return 0;
            }
            closed_ = true;
            return 0;
        case WM_SETCURSOR:
            if (!system_cursor_ && LOWORD(lp) == HTCLIENT) {
                SetCursor(nullptr);
                return TRUE;
            }
            break;
        case WM_SIZE:
            if (wp == SIZE_MINIMIZED) {
                disarm();
                return 0;
            }
            if (LOWORD(lp) > 0 && HIWORD(lp) > 0) {
                width_ = LOWORD(lp);
                height_ = HIWORD(lp);
            }
            apply_clip();
            return 0;
        case WM_MOVE:
            apply_clip();
            break;
        case WM_ENTERSIZEMOVE:  // Fenster ziehen oder Größe ändern: Maus frei
            disarm();
            break;
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) {
                disarm();
            } else if (background_ && visible_ && !spectator_ && !revealed_) {
                // Klick auf das Taskleistensymbol: Fenster auf den Hauptbildschirm holen (HANDBUCH.md Abschnitt 18),
                // von selbst kommt es nie hervor.
                revealed_ = true;
                SetWindowPos(hwnd_, HWND_NOTOPMOST, kRevealPos, kRevealPos, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
            }
            break;
        case WM_ACTIVATEAPP:
            // Vollbild und Alt+Tab: Auflösung zurück und klein machen, beim Zurückkommen wieder umstellen.
            if (mode_ == Mode::Fullscreen) {
                if (!wp && display_changed_) {
                    restore_display();
                    ShowWindow(hwnd_, SW_MINIMIZE);
                } else if (wp && !display_changed_) {
                    PostMessageA(hwnd_, kReapplyMode, 0, 0);
                }
            }
            break;
        case kReapplyMode:
            if (mode_ == Mode::Fullscreen && !display_changed_) {
                ShowWindow(hwnd_, SW_RESTORE);
                set_mode(Mode::Fullscreen);
            }
            return 0;
        case WM_SYSCHAR:
            if (wp == VK_RETURN) return 0;  // Alt+Enter ohne Warnton
            break;
        case WM_SYSKEYDOWN:
            if (wp == VK_RETURN && (lp & (1 << 29))) {  // Alt gedrückt
                // Hin und her zwischen Fenster und dem eingestellten Vollbildmodus (HANDBUCH.md Abschnitt 7), nicht im
                // Kreis: ein Druck führt immer zurück ins Fenster. Gehalten (Bit 30) schaltet nicht nochmal, das Enter
                // kommt nicht im Spiel an.
                if (!(lp & (1 << 30))) {
                    toggle_requested_ = true;
                    if (!(background_ && visible_) && !spectator_)
                        set_mode(mode_ == Mode::Windowed ? fullscreen_mode_ : Mode::Windowed);
                }
                return 0;
            }
            keys_[wp & 0xff] = true;
            // F10 (the menu key) is a system key: DefWindowProc would open the system menu on release.
            if (wp == VK_F10) return 0;
            break;
        case WM_KEYDOWN:
            keys_[wp & 0xff] = true;
            if (!(lp & (1 << 30))) {
                if (wp == VK_OEM_PLUS || wp == VK_ADD) speed_steps_.push_back(1);
                if (wp == VK_OEM_MINUS || wp == VK_SUBTRACT) speed_steps_.push_back(-1);
            }
            if (wp == VK_ESCAPE && escape_closes_) closed_ = true;
            break;
        case WM_CHAR: {  // von TranslateMessage, nach der Tastaturbelegung des Spielers
            const char ch = static_cast<char>(wp);
            if (text_input_ && ch >= 32 && ch <= 126) text_ += ch;
            const bool repeat = (lp & (1 << 30)) != 0;  // gehalten zählt nicht nochmal, wie bei den Tasten
            if (!repeat && (ch == '[' || ch == ']' || ch == '-' || ch == '+' || ch == '=')) typed_ += ch;
            return 0;
        }
        case WM_KEYUP:
        case WM_SYSKEYUP:
            keys_[wp & 0xff] = false;
            if (wp == VK_F10) return 0;
            break;
        case WM_KILLFOCUS:
            disarm();
            for (bool& k : keys_) k = false;
            typed_.clear();
            mouse_left_ = mouse_right_ = false;
            break;
        case WM_MOUSEWHEEL:
            wheel_ += GET_WHEEL_DELTA_WPARAM(wp);
            return 0;
        case WM_MOUSEMOVE:
            mouse_x_ = GET_X_LPARAM(lp);
            mouse_y_ = GET_Y_LPARAM(lp);
            mouse_seen_ = true;
            return 0;
        case WM_LBUTTONDOWN:
            mouse_left_ = true;
            if (spectator_)
                SetForegroundWindow(hwnd_);  // der Klick holt den Fokus, von selbst nimmt ihn das Fenster nie
            if (visible_ && !spectator_)
                SetCapture(hwnd_);  // Ziehen über den Rand hinaus; Testfenster greifen nie nach der Maus
            armed_ = true;
            apply_clip();
            return 0;
        case WM_LBUTTONUP:
            mouse_left_ = false;
            if (visible_) ReleaseCapture();
            return 0;
        case WM_RBUTTONDOWN:
            mouse_right_ = true;
            armed_ = true;
            apply_clip();
            return 0;
        case WM_RBUTTONUP:
            mouse_right_ = false;
            return 0;
        case WM_ERASEBKGND:
            return 1;
        default:
            break;
    }
    return DefWindowProcA(hwnd_, msg, wp, lp);
}

}  // namespace gruntz
