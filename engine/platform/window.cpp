#include "platform/window.h"

#include <windowsx.h>

#include <stdexcept>

#include "core/background.h"
#include "gfx/surface.h"

namespace gruntz {
namespace {
const char kClassName[] = "GruntzEngineWindow";
const UINT kReapplyMode = WM_APP + 1;  // Vollbild nach Alt+Tab zurück wiederherstellen (nachgereicht, nicht verschachtelt)
}

Window::Window(const std::string& title, int client_width, int client_height) {
    // Eigene Pixel statt Hochskalierung durch Windows bei 125/150 % Anzeigegröße (sonst unscharf). Die Funktion gibt
    // es erst ab Vista, darum per GetProcAddress: XP kennt keine Skalierung und startet so weiter.
    typedef BOOL(WINAPI * SetDpiAwareFn)();
    if (auto fn = reinterpret_cast<SetDpiAwareFn>(GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDPIAware")))
        fn();
    HDC screen_dc = GetDC(nullptr);
    const int dpi = GetDeviceCaps(screen_dc, LOGPIXELSX);
    ReleaseDC(nullptr, screen_dc);
    if (dpi > 96) {  // Startfenster so groß wie ohne die Einstellung, das Bild zeigt deshalb nicht mehr Welt
        client_width = client_width * dpi / 96;
        client_height = client_height * dpi / 96;
    }

    HINSTANCE inst = GetModuleHandleA(nullptr);
    WNDCLASSA wc = {};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &Window::window_proc;
    wc.hInstance = inst;
    wc.hIcon = LoadIconA(inst, MAKEINTRESOURCEA(1));  // app/gruntz.rc, fehlt in gruntz_test (dann NULL)
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = kClassName;
    RegisterClassA(&wc);  // schlägt beim zweiten Fenster fehl, das ist in Ordnung

    const DWORD style = WS_OVERLAPPEDWINDOW;
    RECT rc = {0, 0, client_width, client_height};
    AdjustWindowRect(&rc, style, FALSE);
    hwnd_ = CreateWindowA(kClassName, title.c_str(), style, CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left,
                          rc.bottom - rc.top, nullptr, nullptr, inst, this);
    if (!hwnd_) throw std::runtime_error("Fenster ließ sich nicht anlegen");
    width_ = client_width;
    height_ = client_height;
    background_ = background_mode();
    if (background_) {
        // Hintergrundmodus: nie Fokus, hinter allen anderen Fenstern (HANDBUCH.md Abschnitt 18).
        ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
        SetWindowPos(hwnd_, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    } else {
        ShowWindow(hwnd_, SW_SHOW);
    }
    UpdateWindow(hwnd_);
}

Window::~Window() {
    clip_mouse(false);
    restore_display();
    if (hwnd_) DestroyWindow(hwnd_);
}

void Window::restore_display() {
    if (!display_changed_) return;
    ChangeDisplaySettingsExA(display_device_, nullptr, nullptr, 0, nullptr);
    display_changed_ = false;
}

void Window::set_mouse_capture(bool allowed) {
    capture_allowed_ = allowed;
    if (!allowed && mouse_clipped_) clip_mouse(false);
}

void Window::clip_mouse(bool on) {
    if (on && (!capture_allowed_ || background_)) return;
    mouse_clipped_ = on;
    if (!on) {
        ClipCursor(nullptr);
        return;
    }
    RECT rc;
    GetClientRect(hwnd_, &rc);
    POINT tl = {rc.left, rc.top}, br = {rc.right, rc.bottom};
    ClientToScreen(hwnd_, &tl);
    ClientToScreen(hwnd_, &br);
    RECT screen = {tl.x, tl.y, br.x, br.y};
    ClipCursor(&screen);
}

void Window::set_mode(Mode m) {
    if (background_ && m != Mode::Windowed) return;  // Hintergrundmodus: nie Vollbild
    if (mode_ == Mode::Windowed && m != Mode::Windowed) {
        placement_.length = sizeof(placement_);
        GetWindowPlacement(hwnd_, &placement_);
    }
    mode_ = m;
    if (m == Mode::Windowed) {
        restore_display();
        SetWindowLongPtrA(hwnd_, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        if (placement_.length) SetWindowPlacement(hwnd_, &placement_);
        SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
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
    SetWindowLongPtrA(hwnd_, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowPos(hwnd_, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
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
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = s.width();
    bi.bmiHeader.biHeight = -s.height();  // oben nach unten
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    HDC dc = GetDC(hwnd_);
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchDIBits(dc, x, y, w, h, 0, 0, s.width(), s.height(), s.pixels(), &bi, DIB_RGB_COLORS, SRCCOPY);
    ReleaseDC(hwnd_, dc);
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
        closed_ = true;
        return 0;
    case WM_SIZE:
        if (LOWORD(lp) > 0 && HIWORD(lp) > 0) {
            width_ = LOWORD(lp);
            height_ = HIWORD(lp);
        }
        if (mouse_clipped_) clip_mouse(true);
        return 0;
    case WM_MOVE:
        if (mouse_clipped_) clip_mouse(true);
        break;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE) clip_mouse(false);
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
        if (wp == VK_RETURN && (lp & (1 << 29)) && !(lp & (1 << 30))) {  // Alt gedrückt, keine Wiederholung
            // Hin und her zwischen Fenster und dem eingestellten Vollbildmodus (HANDBUCH.md Abschnitt 7), nicht im
            // Kreis: ein Druck führt immer zurück ins Fenster. Das Enter kommt nicht im Spiel an.
            if (!background_) set_mode(mode_ == Mode::Windowed ? fullscreen_mode_ : Mode::Windowed);
            return 0;
        }
        keys_[wp & 0xff] = true;
        break;
    case WM_KEYDOWN:
        keys_[wp & 0xff] = true;
        if (wp == VK_ESCAPE && escape_closes_) closed_ = true;
        break;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        keys_[wp & 0xff] = false;
        break;
    case WM_KILLFOCUS:
        clip_mouse(false);
        for (bool& k : keys_) k = false;
        mouse_left_ = mouse_right_ = false;
        break;
    case WM_MOUSEMOVE:
        mouse_x_ = GET_X_LPARAM(lp);
        mouse_y_ = GET_Y_LPARAM(lp);
        mouse_seen_ = true;
        return 0;
    case WM_LBUTTONDOWN:
        mouse_left_ = true;
        SetCapture(hwnd_);
        clip_mouse(true);
        return 0;
    case WM_LBUTTONUP:
        mouse_left_ = false;
        ReleaseCapture();
        return 0;
    case WM_RBUTTONDOWN:
        mouse_right_ = true;
        clip_mouse(true);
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
