#pragma once
// Internes Menü im laufenden Spiel (Karte 3797, Handbuch 37): ein Fenster über Level oder Menüseite mit den
// Einstellungen der options.ini (Spiel, Bild, Ton, Steuerung) und den Spielständen (Save Game, Load Game). Taste: eine
// F-Taste, einstellbar (menu_key, Vorgabe F10), im Launcher und hier im Menü. Das Gerüst (Reiter, Zeilen, Navigation)
// ist re::menu aus anvil, die Reiter und ihre Reihenfolge aus re/menu_standard.h; hier stehen nur die Einträge, die
// Schrift und die Übergabe an GameOptions. Der Reiter Cheats (Teleporter) ist developer = true und zeigt sich nur mit
// GameOptions::cheats. Im Hintergrundmodus und im Autopiloten
// öffnet das Menü nie (set_allowed). Gezeichnet wird mit TINY.FNT aus dem Spielordner; fehlt sie, bleibt das Menü
// unsichtbar.
#include <memory>
#include <string>
#include <vector>

#include "core/game_options.h"
#include "flow/pointer.h"
#include "re/menu.h"

namespace gruntz {

class BitmapFont;
class GameData;
class Surface;

// Mouse over the menu: state in picture pixels and the area the window is centred in (the playfield in a level).
struct MenuPointer {
    PointerInput pointer;
    re::menu::Rect area;
};

// Darstellung (gruntz.ini), Reiter Picture: mode 0 Fenster, 1 randlos, 2 Vollbild. Das Fenster gehört der App, das
// Menü zeigt und ändert nur den Wunsch (Session::set_display, take_display_change).
struct DisplayChoice {
    int mode = 0;
    bool integer_scale = true;  // ganze Vielfache (Pixel bleiben scharf) statt stufenlos einpassen
    bool blur_borders = true;   // Ränder unscharf statt schwarz
    bool operator==(const DisplayChoice& o) const {
        return mode == o.mode && integer_scale == o.integer_scale && blur_borders == o.blur_borders;
    }
};

// A level the teleporter offers (GRU-6371).
struct TeleportLevel {
    std::string path;   // archive path, "AREA1/WORLDZ/LEVEL1.WWD"
    std::string area;   // "Area 1", "Battlez", "Multi"
    std::string name;   // "Level 1", "Training 2", "Casino Conflictz"
    std::string title;  // what the game calls it, may be empty
};

// Every level file of the game's archives, grouped by folder. Nothing is typed in.
std::vector<TeleportLevel> teleport_levels(const GameData& data);

class InternalMenu {
public:
    enum class Action { None, Save, Load, Teleport };
    struct Result {
        bool open = false;             // das Menü ist offen: das Spiel steht
        bool options_changed = false;  // options wurde geändert (anwenden und speichern)
        bool display_changed = false;  // der Reiter Picture hat display() geändert (App anwenden und speichern)
        Action action = Action::None;  // Save Game oder Load Game gewählt (das Menü ist dann zu)
        std::string level;             // Action::Teleport: archive path of the chosen level
    };

    InternalMenu();
    ~InternalMenu();
    InternalMenu(const InternalMenu&) = delete;
    InternalMenu& operator=(const InternalMenu&) = delete;
    InternalMenu(InternalMenu&&) = delete;
    InternalMenu& operator=(InternalMenu&&) = delete;

    // Schrift aus dem Spielordner; false, wenn TINY.FNT fehlt.
    bool load_font(const std::string& game_dir);
    void set_allowed(bool on) { menu_.set_allowed(on); }
    // The levels of the teleporter rows of the tab Cheats, which shows with GameOptions::cheats. Call before the first
    // update.
    void set_levels(std::vector<TeleportLevel> levels);
    // Stand der Darstellung: gilt beim nächsten Öffnen und als Vergleich für display_changed.
    void set_display(const DisplayChoice& d) { display_ = d; }
    const DisplayChoice& display() const { return display_; }
    bool is_open() const { return menu_.is_open(); }
    // Every row of the menu, the teleporter ones only after set_levels.
    std::vector<re::menu::Entry> entries() const;
    // For options changed outside the menu: an open menu shows them and does not write its old values back.
    void reload(const GameOptions& o);
    void close() { menu_.close(); }

    // keys: in diesem Bild neu gedrückte Tasten (flow/keys.h). Die Menütaste öffnet und schließt, offen gelten Pfeile,
    // Tab (nächster Reiter), Enter und Leertaste (wählen) und Esc (zu).
    Result update(const std::vector<int>& keys, GameOptions& options);
    // Mit Maus (Bildpixel, Fenster in mouse.area): ein Linksklick auf eine Zeile wählt sie; in
    // der rechten Fensterhälfte schaltet er weiter (wie Enter), in der linken zurück (wie Pfeil links), Aktionen (Save,
    // Load) löst er immer aus. Ein Rechtsklick schaltet immer zurück. Ein Klick auf einen Reiter wechselt ihn, ein
    // Klick neben das Fenster schließt das Menü. Die Maus über einer Zeile wählt sie. Ohne Maus ist pointer.x < 0.
    Result update(const std::vector<int>& keys, const MenuPointer& mouse, GameOptions& options);
    void draw(Surface& target, const re::menu::Rect& area) const;

private:
    re::menu::Hooks hooks();
    re::menu::Canvas canvas(Surface* target) const;
    re::menu::Style style(const re::menu::Rect& area) const;

public:
    // Rechtecke des Fensters, der Reiter und der Zeilen im Bild (leer, solange das Menü zu ist oder die Schrift fehlt).
    re::menu::Layout layout(const re::menu::Rect& area) const;

private:
    void load_from(const GameOptions& o);
    GameOptions store_into(GameOptions o) const;
    DisplayChoice display_from_menu() const;
    void take_changes(GameOptions& options, Result& r);
    void level_changed(const char* id, int value);
    void update_pointer(const MenuPointer& mouse, GameOptions& options, Result& r);
    void click(const re::menu::Hit& hit, const re::menu::Layout& l, bool left_button, int x);

    std::vector<TeleportLevel> levels_;
    std::vector<std::string> areas_;                     // in list order, once each
    std::vector<const char*> area_names_, level_names_;  // into areas_ and levels_, for the menu entries
    re::menu::Menu menu_;
    std::unique_ptr<BitmapFont> font_;
    Action pending_ = Action::None;
    DisplayChoice display_;
    int last_x_ = -1, last_y_ = -1;
    bool was_left_ = false, was_right_ = false;
};

}  // namespace gruntz
