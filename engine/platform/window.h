#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "platform/win_types.h"

#ifndef _WIN32
namespace re::sdl {
class Window;
}  // namespace re::sdl
#endif

namespace re::perf {
class Display;
}  // namespace re::perf

namespace gruntz {

class Surface;

// Fehlermeldung für den Nutzer (Windows: MessageBox, macOS: SDL-Meldungsfenster über anvil). Nur für Läufe mit
// Aufsicht, nie im Hintergrundmodus.
void show_error_box(const char* title, const char* text);

// Hauptfenster mit Nachrichtenschleife, Tasten- und Mauszustand. Zeigt einen Surface per GDI
// (StretchDIBits, auf jedem XP vorhanden), skaliert auf die Fenstergröße.
// Drei Darstellungsarten: Fenster, randlos (Fenster in Bildschirmgröße, Auflösung bleibt), Vollbild (Bildschirm auf
// die Vollbildauflösung umgestellt). Alt+Enter schaltet zwischen Fenster und dem eingestellten Vollbildmodus
// (set_fullscreen_mode, Vorgabe randlos) hin und her. Im Hintergrundmodus (core/background.h) wird ein sichtbares
// Fenster nie Vollbild.
// Mausfang (HANDBUCH.md Abschnitt 8): ein Klick in die Zeichenfläche macht ihn scharf, Alt+Tab, Fokusverlust,
// Fenster ziehen und Minimieren lösen ihn. capture_target entscheidet, welches Rechteck gilt; ClipCursor ruft das
// Fenster nur, wenn es vorne ist, damit Tests mit unsichtbaren Fenstern nie systemweit eingreifen (Abschnitt 22).
// Unter macOS (window_sdl.cpp) steckt dahinter re::sdl::Window aus anvil: Fenster, Bild und Alt/Option/Cmd+Enter;
// Mausrad, Zeichentasten und Tempotasten kommen über einen SDL-Ereignisbeobachter dazu. Der Bildschirm wird nie
// umgestellt: Vollbild ist dort immer randlos.
class Window {
public:
    enum class Mode { Windowed, Borderless, Fullscreen };

    // Außenmaß eines Fensters in echten Pixeln (Rahmen eingerechnet): die Kachel des Schaufensters (-showcase-window).
    struct Tile {
        int x = 0, y = 0, w = 0, h = 0;
    };

    // visible = false: unsichtbares Fenster für Tests (Nachrichten per SendMessage an handle()).
    Window(const std::string& title, int client_width, int client_height, bool visible = true);
    // Zuschauerfenster des Schaufensters (HANDBUCH.md Abschnitt 31): genau auf der Kachel, ohne den Fokus zu nehmen
    // (WS_EX_NOACTIVATE) und nicht dauerhaft oben, nie Vollbild, Alt+Enter wirkungslos, die Maus wird nie gefangen.
    // Nur ein Klick in die Kachel holt den Fokus (für Esc und die Tempotasten). Liegt die Kachel auf keinem
    // Bildschirm (Test), steht das Fenster nicht in der Taskleiste.
    Window(const std::string& title, int client_width, int client_height, const Tile& tile);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    // Arbeitet alle anstehenden Nachrichten ab. false, sobald das Fenster geschlossen wurde.
    bool pump_messages();
    // Streckt s auf das Rechteck (x, y, w, h) des Fensters (darf überstehen), w = 0: auf das ganze Fenster.
    void present(const Surface& s, int x = 0, int y = 0, int w = 0, int h = 0);
    // The performance display present() counts the frame for and draws on top of the window picture, never into s.
    // nullptr: none. It must live as long as it is presented with.
    void set_overlay(re::perf::Display* overlay);

    // Darstellungsart wechseln. Vollbild stellt den Bildschirm des Fensters auf fullscreen_w x fullscreen_h um
    // (Farbtiefe bleibt); klappt das nicht, wird es randlos.
    void set_mode(Mode m);
    Mode mode() const { return mode_; }
    void set_fullscreen_size(int w, int h) {
        fullscreen_w_ = w;
        fullscreen_h_ = h;
    }
    // Vollbildmodus für Alt+Enter: Borderless (Vorgabe) oder Fullscreen.
    void set_fullscreen_mode(Mode m) {
        if (m != Mode::Windowed) fullscreen_mode_ = m;
    }
    Mode fullscreen_mode() const { return fullscreen_mode_; }
    // true, wenn seit dem letzten Aufruf Alt+Enter gedrückt wurde (einmal je Druck, gehalten nicht nochmal).
    bool take_fullscreen_toggle();

    // System-Mauszeiger über der Zeichenfläche zeigen (Menü) oder nicht (Level zeichnet seinen eigenen, Karte 3263).
    void set_system_cursor(bool visible) { system_cursor_ = visible; }
    // Mausfang erlaubt (im Level ja, im Menü nein). false gibt die Maus sofort frei.
    void set_mouse_capture(bool allowed);
    bool capture_armed() const { return armed_; }
    // Rechteck, auf das die Maus gerade gefangen wäre (Zeichenfläche in Bildschirmkoordinaten), oder keines.
    // assume_foreground: so tun, als wäre das Fenster vorne (für Tests mit unsichtbarem Fenster).
    std::optional<RECT> capture_target(bool assume_foreground) const;

    // true, wenn das Fenster vorne ist (Maus am Rand scrollt nur dann).
    bool has_focus() const;
#ifdef _WIN32
    HWND handle() const { return hwnd_; }
#else
    HWND handle() const;  // SDL_Window*
#endif
    int width() const { return width_; }
    int height() const { return height_; }
    bool key_down(int virtual_key) const { return keys_[virtual_key & 0xff]; }
    // Strg allein. AltGr kommt als Strg+Alt an und ist Zeicheneingabe, kein Strg.
    bool ctrl_down() const { return keys_[VK_CONTROL] && !keys_[VK_MENU]; }
    // Seit dem letzten Aufruf neu gedrückte Tasten als Tastencodes (flow/keys.h), einmal je Druck, ohne Umschalt,
    // Strg, Alt und das Enter von Alt+Enter. '[' ']' '-' '+' zählen nach dem getippten Zeichen (WM_CHAR, '=' wie '+',
    // Karte 3515), nicht nach der Lage der Taste: ihre Codes VK_OEM_4, VK_OEM_6, VK_OEM_MINUS, VK_OEM_PLUS stehen für
    // das Zeichen. Die Tasten dieser Codes und + - des Ziffernblocks melden VK_NONAME ("irgendeine Taste"). Solange
    // AltGr (Strg+Alt) unten ist, kommen nur die Zeichen: AltGr+8 ist '[' und keine 8.
    std::vector<int> take_keys();
    // Typed characters for the chat, by the keyboard layout of the player: printable ASCII, repeats too. Off by
    // default, switching drops what was not read.
    void set_text_input(bool on);
    std::string take_text();
    // Tempotasten des Schaufensters seit dem letzten Aufruf: +1 je + (auch Ziffernblock), -1 je -, nur beim Drücken
    // (WM_KEYDOWN ohne Wiederholbit), damit ein Antippen während eines langen Bildes nicht verloren geht.
    std::vector<int> take_speed_steps();
    // Mausrad: Rasten seit dem letzten Aufruf (nach oben positiv).
    int take_wheel();
    // Mausposition in Fensterpixeln.
    int mouse_x() const { return mouse_x_; }
    int mouse_y() const { return mouse_y_; }
    bool mouse_left() const { return mouse_left_; }
    bool mouse_right() const { return mouse_right_; }
    // true, sobald die Maus einmal über dem Fenster bewegt wurde (vorher ist die Position unbekannt).
    bool mouse_seen() const { return mouse_seen_; }
    // Esc schließt das Fenster (Vorgabe). Das Menü (Frontend) braucht Esc als Taste "zurück".
    void set_escape_closes(bool on) { escape_closes_ = on; }

private:
    struct Placement {
        bool visible;
        const Tile* tile;
    };
    Window(const std::string& title, int client_width, int client_height, const Placement& placement);
#ifdef _WIN32
    void show(const Tile* tile);
    static LRESULT CALLBACK window_proc(HWND, UINT, WPARAM, LPARAM);
    LRESULT handle_message(UINT, WPARAM, LPARAM);
    void restore_display();
    void disarm();
    void apply_clip();  // ClipCursor nach capture_target(false), nur wenn vorne

    HWND hwnd_ = nullptr;
    std::string text_;  // for take_text
    bool text_input_ = false;
#else
    struct Events;  // Ereignisbeobachter (Mausrad, Zeichentasten, Tempotasten), window_sdl.cpp
    void sync();    // Zustand aus dem anvil-Fenster übernehmen
    std::unique_ptr<re::sdl::Window> sdl_;
    std::unique_ptr<Events> events_;
    std::vector<uint32_t> frame_;  // Bild in Fenstergröße für present
#endif
    int width_ = 0;
    int height_ = 0;
    bool closed_ = false;
    bool keys_[256] = {};
    bool was_down_[256] = {};  // Stand beim letzten take_keys
    std::string typed_;        // Zeichen aus WM_CHAR seit dem letzten take_keys, nur "[]-+="
    int mouse_x_ = 0;
    int mouse_y_ = 0;
    bool mouse_left_ = false;
    bool mouse_right_ = false;
    bool mouse_seen_ = false;
    bool escape_closes_ = true;
    re::perf::Display* overlay_ = nullptr;
    int wheel_ = 0;  // WHEEL_DELTA-Einheiten
    Mode mode_ = Mode::Windowed;
    Mode fullscreen_mode_ = Mode::Borderless;
    bool background_ = false;
    bool visible_ = true;
    bool spectator_ = false;  // Kachel des Schaufensters
    std::vector<int> speed_steps_;
    bool toggle_requested_ = false;
    int fullscreen_w_ = 640, fullscreen_h_ = 480;
#ifdef _WIN32
    bool display_changed_ = false;
    bool revealed_ = false;           // Hintergrundfenster, das per Taskleiste auf den Hauptbildschirm geholt wurde
    char display_device_[32] = {};    // Bildschirm, dessen Auflösung umgestellt ist (MONITORINFOEX::szDevice)
    WINDOWPLACEMENT placement_ = {};  // Lage im Fenstermodus, für die Rückkehr aus randlos/Vollbild
#endif
    bool capture_allowed_ = true;
    bool system_cursor_ = true;
    bool armed_ = false;    // Klick in die Zeichenfläche seit dem letzten Lösen
    bool clipped_ = false;  // ClipCursor ist von diesem Fenster gesetzt
};

}  // namespace gruntz
