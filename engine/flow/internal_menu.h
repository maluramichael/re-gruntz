#pragma once
// Internes Menü im laufenden Spiel (Karte 3797, Handbuch 37): ein Fenster über Level oder Menüseite mit den
// Einstellungen der options.ini (Audio, Steuerung, Spiel) und den Spielständen (Save Game, Load Game). Taste: eine
// F-Taste, einstellbar (menu_key, Vorgabe F10), im Launcher und hier im Menü. Das Gerüst (Reiter, Zeilen, Navigation)
// ist re::menu aus common/, hier stehen nur die Einträge, die Schrift und die Übergabe an GameOptions. Cheats,
// Teleporter und Entwicklerschalter sind Karten für später und kämen als Reiter mit developer = true dazu: Das Spiel
// hat heute keine, der Original-Modus (nur Einstellungen) gilt damit schon. Im Hintergrundmodus und im Autopiloten
// öffnet das Menü nie (set_allowed). Gezeichnet wird mit TINY.FNT aus dem Spielordner; fehlt sie, bleibt das Menü
// unsichtbar.
#include <memory>
#include <string>
#include <vector>

#include "core/game_options.h"
#include "re/menu.h"

namespace gruntz {

class BitmapFont;
class Surface;

class InternalMenu {
public:
    enum class Action { None, Save, Load };
    struct Result {
        bool open = false;             // das Menü ist offen: das Spiel steht
        bool options_changed = false;  // options wurde geändert (anwenden und speichern)
        Action action = Action::None;  // Save Game oder Load Game gewählt (das Menü ist dann zu)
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
    bool is_open() const { return menu_.is_open(); }
    void close() { menu_.close(); }

    // keys: in diesem Bild neu gedrückte Tasten (flow/keys.h). Die Menütaste öffnet und schließt, offen gelten Pfeile,
    // Tab (nächster Reiter), Enter und Leertaste (wählen) und Esc (zu).
    Result update(const std::vector<int>& keys, GameOptions& options);
    void draw(Surface& target) const;

private:
    re::menu::Hooks hooks();
    void load_from(const GameOptions& o);
    GameOptions store_into(GameOptions o) const;

    re::menu::Menu menu_;
    std::unique_ptr<BitmapFont> font_;
    Action pending_ = Action::None;
};

}  // namespace gruntz
