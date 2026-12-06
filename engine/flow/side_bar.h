#pragma once
// Seitenleiste im Level (Karte 3263): 160 Pixel breit am rechten Bildrand, oben fünf Reiter (Gruntz, Resource, Statz,
// Multiplayer, Game). Bilder aus GAME/IMAGEZ/STATUSBAR, Lage und Inhalt der Reiter nach Dizgruntled draw/SideBar.ts
// (Stellen relativ zur Mitte der Leiste, Bilder um ihren Anker gezeichnet). Gruntz: Öfen und Brunnen mit Goo;
// Resource: Grunt-Maschine mit den 12 Plätzen und dem nächsten Megaphon-Gegenstand; Game: Warpsteine, Pause, Quit
// (Save und Load speichern bzw. laden den Spielstand über die Session, Karte 3262). Statz (Karte 3441): je eigenem Grunt
// eine Zeile (Kopf auf grünem, gelbem oder rotem Grund nach Schaden, Totenkopf, Werkzeug, Spielzeug, Gruppe, roter Rahmen
// bei Auswahl), Linksklick meldet den Grunt zum Zentrieren. Multiplayer ist in Battlez die Battlez-Seite: die vier
// Warlord-Köpfe wählen ein Team, darunter dessen Gruntz ohne Gruppe und Auswahl.
#include <cstdint>
#include <map>
#include <string>

#include "flow/pointer.h"

namespace gruntz {

class Game;
class SpriteCache;
class Surface;
struct Sprite;

class SideBar {
public:
    static constexpr int kWidth = 160;
    static constexpr int kHeight = 480;
    enum class Tab { Gruntz, Resource, Statz, Multiplayer, Game };
    enum class Action { None, Pause, Quit, Save, Load };

    explicit SideBar(SpriteCache& sprites) : sprites_(sprites) {}

    // Maus in Bildpixeln, left = linke Kante der Leiste. Ein Linksklick (beim Drücken) in der Leiste wechselt den
    // Reiter oder löst einen Knopf aus; Drücken auf einen Chip der Maschine (Reiter Resource) beginnt ihn zu ziehen.
    // Läuft jedes Bild, auch in der Pause.
    Action update(const PointerInput& p, int left, const Game& game);
    // Gezogener Platz der Maschine (-1: keiner) und, nach dem Loslassen einmal, wo er abgelegt wurde.
    int dragging() const { return drag_slot_; }
    bool take_drop(int& slot, int& x, int& y);
    // Chipbild eines Gegenstands (NORMCHIPZ, für den Zeiger beim Ziehen).
    static std::string chip_set(const std::string& item);
    void draw(Surface& s, int left, const Game& game, int warpstones);

    // Karte 3441: Grunt-Zeile angeklickt (einmal abholen); Gruppen je Grunt als Bitmaske, Bit n - 1 = Gruppe n (1 bis 9).
    bool take_center(int32_t& grunt_id) {
        if (!center_id_) return false;
        grunt_id = center_id_;
        center_id_ = 0;
        return true;
    }
    void set_group_mask(int32_t grunt_id, uint16_t mask) {
        if (mask) groups_[grunt_id] = mask;
        else groups_.erase(grunt_id);
    }
    int view_team() const { return view_team_; }

    Tab tab() const { return tab_; }
    void set_tab(Tab t) { tab_ = t; }
    // Mitte eines Knopfs des Game-Reiters ("PAUSE", "QUIT") bzw. eines Reiters ("TAB:GAME") in Bildpixeln, für
    // Skripte und Tests; false, wenn unbekannt.
    bool button_center(const std::string& name, int left, int& x, int& y);

private:
    const Sprite* img(const std::string& path, int frame = 1, const std::string& color = std::string());
    void put(Surface& s, const std::string& path, int frame, int dx, int dy, const std::string& color = std::string());
    bool hit(const std::string& path, int dx, int dy, int x, int y);

    SpriteCache& sprites_;
    Tab tab_ = Tab::Gruntz;
    int left_ = 0;  // linke Kante beim letzten update/draw
    int mouse_x_ = -1, mouse_y_ = -1;
    bool was_left_ = true;  // erst nach dem Loslassen scharf
    int drag_slot_ = -1;
    int drop_slot_ = -1, drop_x_ = 0, drop_y_ = 0;
    int32_t center_id_ = 0;
    int view_team_ = 0;  // Battlez-Seite: Team, dessen Gruntz zu sehen sind
    std::map<int32_t, uint16_t> groups_;
    // Zeilen der Statz- und Battlez-Seite: Mitte der Zeile i (Bildpixel) und Breite.
    void draw_grunt_bars(Surface& s, const Game& game, int team, bool statz);
    int bar_row_y(int i, bool statz) const;
};

}  // namespace gruntz
