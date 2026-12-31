#pragma once
// Seitenleiste im Level (Karte 3263): 160 Pixel breit am rechten Bildrand, oben fünf Reiter (Gruntz, Resource, Statz,
// Multiplayer, Game). Bilder aus GAME/IMAGEZ/STATUSBAR (Stellen relativ zur Mitte der Leiste, Bilder um ihren Anker
// gezeichnet). Die Lagen von Gruntz-, Statz- und Game-Seite sind pixelgenau an Aufnahmen des Originals gemessen
// (Karte 3465), der Rest folgt Dizgruntled draw/SideBar.ts. Ein Level beginnt auf der Game-Seite. Gruntz: fünf Öfen und
// Brunnen mit Goo; Resource: Grunt-Maschine mit den 12 Plätzen und dem nächsten Megaphon-Gegenstand; Game: Warpsteine,
// Pause bzw. Resume, Save, Load, Optionz, Help, Quit. Statz (Karte 3441): 15 Zeilen, je eigenem Grunt eine (Kopf auf
// grünem, gelbem oder rotem Grund nach Schaden, Totenkopf, Werkzeug, Spielzeug, Gruppe, roter Rahmen bei Auswahl),
// Linksklick meldet den Grunt zum Zentrieren. Multiplayer ist in Battlez die Battlez-Seite: die vier Warlord-Köpfe
// wählen ein Team, darunter dessen Gruntz ohne Gruppe und Auswahl.
//
// Karte 3512 (Hilfe "Side Tabz", "Side Tab Arrowz", "Hot Keyz"), Lagen und Verhalten statisch an Gruntz.exe gelesen:
// - Die Leiste steht rechts, links oder ist eingeklappt (FUN_004fe590/650/730, Spielfeld FUN_004d8c90). Neben der
//   Überschrift: Pfeil links, Pfeil rechts, darunter Einklappen (Felder aus FUN_004fff10). Eingeklappt steht nur
//   STATUSBARSPRITE im Bild, ein Doppelklick holt die Leiste auf die alte Seite zurück (FUN_004ce690).
// - Side Tabz: je Statz-Zeile ein 28 Pixel breiter Reiter außen an der Leiste zum Spielfeld hin (FUN_005051a0,
//   FUN_004e9730), nur mit dem Kopf. Der Pfeil der Zeile öffnet und schließt ihn (FUN_00507bd0), Rechtsklick auf den
//   Reiter schließt ihn (FUN_004ceb10), er verschwindet mit dem Grunt (FUN_004e9980).
#include <array>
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
    static constexpr int kStatzRows = 15;
    static constexpr int kSideTabW = 28;
    static constexpr int kDoubleClickMs = 500;  // Vorgabe von Windows, vermutet
    enum class Tab { Gruntz, Resource, Statz, Multiplayer, Game };
    enum class Pos { Right, Left, Hidden };
    enum class Action { None, Pause, Quit, Save, Load, Options, Help, Destruct };

    explicit SideBar(SpriteCache& sprites) : sprites_(sprites) {}

    // Bildgröße: danach richten sich die Lagen des eingeklappten Zustands.
    void set_view(int w, int h) {
        view_w_ = w;
        view_h_ = h;
    }
    Pos pos() const { return pos_; }
    // Nur über LevelPlay::set_bar_pos (das Spielfeld und die Kamera hängen daran).
    void set_pos(Pos p);
    Pos restore_pos() const { return restore_; }
    // Von der Maus gewünschte Lage (Pfeile, Einklappen, Doppelklick auf das eingeklappte Bild), einmal abholen.
    bool take_pos(Pos& p) {
        if (!pos_wanted_) return false;
        pos_wanted_ = false;
        p = wanted_;
        return true;
    }
    bool side_tab_open(int row) const { return row >= 0 && row < kStatzRows && open_[size_t(row)]; }
    // Öffnet bzw. schließt den Reiter der Zeile; ohne Grunt bleibt er zu.
    void toggle_side_tab(int row, const Game& game);
    int statz_row_of(int32_t grunt_id) const;  // -1: keine Zeile
    // Zeile des offenen Reiters an der Bildstelle, -1: keiner.
    int side_tab_at(int x, int y) const;
    // Das Drücken dieser Taste gehörte einem Reiter oder dem eingeklappten Bild: nicht ins Spielfeld.
    bool holds_left() const { return holds_left_; }
    bool holds_right() const { return holds_right_; }
    // Reiter wurde auf der Statz-Seite geöffnet oder geschlossen (Ton), einmal abholen.
    bool take_toggle_sound() {
        const bool r = toggle_sound_;
        toggle_sound_ = false;
        return r;
    }
    // Rechtsklick auf einen Reiter beendet auch die Grunt-Kamera, einmal abholen.
    bool take_cam_stop() {
        const bool r = cam_stop_;
        cam_stop_ = false;
        return r;
    }
    void draw_side_tabs(Surface& s, const Game& game);
    void draw_restore(Surface& s);

    // Maus in Bildpixeln, left = linke Kante der Leiste. now_ms: Uhr für den Doppelklick. Ein Linksklick (beim Drücken)
    // in der Leiste wechselt den Reiter oder löst einen Knopf aus; Drücken auf einen Chip der Maschine (Reiter
    // Resource) beginnt ihn zu ziehen, Drücken auf einen vollen Ofen (Reiter Gruntz) meldet ihn (take_oven). Läuft
    // jedes Bild, auch in der Pause.
    Action update(const PointerInput& p, int left, const Game& game, int64_t now_ms = 0);
    // Gezogener Platz der Maschine (-1: keiner) und, nach dem Loslassen einmal, wo er abgelegt wurde.
    int dragging() const { return drag_slot_; }
    bool take_drop(int& slot, int& x, int& y);
    // Liegt (x, y) auf dem Schredder? Er ist nur auf dem Reiter Resource zu sehen.
    bool shredder_at(int x, int y);
    // Reiter Gruntz: auf einen vollen Ofen gedrückt (einmal abholen). Solange der Zeiger einen Grunt trägt, ist sein
    // Ofen leer gezeichnet (oven -1: der erste volle, wie beim Absetzen).
    bool take_oven(int& oven) {
        if (oven_press_ < 0) return false;
        oven = oven_press_;
        oven_press_ = -1;
        return true;
    }
    void set_carried_oven(bool carried, int oven) {
        carried_ = carried;
        carried_oven_ = oven;
    }
    // Chipbild eines Gegenstands (NORMCHIPZ, für den Zeiger beim Ziehen).
    static std::string chip_set(const std::string& item);
    void draw(Surface& s, int left, const Game& game, int warpstones);
    // In der Pause heißt der Knopf "Resume Game".
    void set_paused(bool on) { paused_ = on; }
    // After a defeat the Game page shows "Mission Failed!" instead of its buttons (Gruntz.exe 1.01, 0x005016b0).
    void set_lost(bool on) { lost_ = on; }
    // Statz-Seite: eigene Gruntz auf festen Zeilen, auch die gefallenen. sync gibt neuen die erste freie Zeile; die
    // beim Start schon vorhandenen kommen in absteigender Nummer (im Original stand in Level 1 der zweite Grunt oben,
    // die Regel ist vermutet).
    void sync(const Game& game);
    int32_t statz_grunt(int row) const { return row >= 0 && row < kStatzRows ? rows_[size_t(row)] : 0; }

    // Karte 3441/3512: Grunt-Zeile oder Side Tab angeklickt (einmal abholen). select: auch auswählen (FUN_00505930),
    // cam: Doppelklick, die Grunt-Kamera.
    struct GruntClick {
        int32_t id = 0;
        bool select = false, cam = false;
    };
    bool take_click(GruntClick& c) {
        if (!click_.id) return false;
        c = click_;
        click_ = GruntClick{};
        return true;
    }
    // Gruppen je Grunt als Bitmaske, Bit n - 1 = Gruppe n (1 bis 9).
    void set_group_mask(int32_t grunt_id, uint16_t mask) {
        if (mask)
            groups_[grunt_id] = mask;
        else
            groups_.erase(grunt_id);
    }
    int view_team() const { return view_team_; }
    void set_view_team(int team) { view_team_ = team; }

    Tab tab() const { return tab_; }
    void set_tab(Tab t) { tab_ = t; }
    // Mitte eines Knopfs des Game-Reiters ("PAUSE", "OPTIONZ", "HELP", "QUIT", "DESTRUCT"), eines Reiters ("TAB:GAME"),
    // einer Gruntzeile ("BAR:0"), ihres Pfeils ("ARROW:0"), ihres Side Tabs ("SIDETAB:0"), der Knöpfe neben der
    // Überschrift ("BARLEFT", "BARRIGHT", "BARMIN") oder des eingeklappten Bilds ("RESTORE") in Bildpixeln, für Skripte
    // und Tests; false, wenn unbekannt.
    bool button_center(const std::string& name, int left, int& x, int& y);

private:
    const Sprite* img(const std::string& path, int frame = 1, const std::string& color = std::string());
    void put(Surface& s, const std::string& path, int frame, int dx, int dy, const std::string& color = std::string());
    bool hit(const std::string& path, int dx, int dy, int x, int y);
    bool press_warlord(const PointerInput& p, const Game& game);
    bool press_statz_arrow(const PointerInput& p, const Game& game);
    void press_grunt_rows(const PointerInput& p, const Game& game, int64_t now_ms);
    Action press_bar(const PointerInput& p, const Game& game, int64_t now_ms);

    SpriteCache& sprites_;
    Tab tab_ = Tab::Game;
    bool paused_ = false;
    bool lost_ = false;
    std::array<int32_t, kStatzRows> rows_ = {};
    int left_ = 0;  // linke Kante beim letzten update/draw
    int mouse_x_ = -1, mouse_y_ = -1;
    bool was_left_ = true;  // erst nach dem Loslassen scharf
    int drag_slot_ = -1;
    int drop_slot_ = -1, drop_x_ = 0, drop_y_ = 0;
    int oven_press_ = -1;
    bool carried_ = false;
    int carried_oven_ = -1;
    GruntClick click_;
    Pos pos_ = Pos::Right, restore_ = Pos::Right, wanted_ = Pos::Right;
    bool pos_wanted_ = false;
    std::array<bool, kStatzRows> open_ = {};
    bool was_right_ = true;
    bool holds_left_ = false, holds_right_ = false;
    bool toggle_sound_ = false, cam_stop_ = false;
    int view_w_ = 640, view_h_ = kHeight;
    int last_target_ = -1;  // Ziel des letzten Drückens, für den Doppelklick
    int64_t last_press_ms_ = 0;
    bool double_click(int target, int64_t now_ms);
    void want(Pos p) {
        wanted_ = p;
        pos_wanted_ = true;
    }
    int side_tab_x() const;  // linke Kante der Side Tabz
    int view_team_ = 0;      // Battlez-Seite: Team, dessen Gruntz zu sehen sind
    std::map<int32_t, uint16_t> groups_;
    void draw_gruntz_tab(Surface& s, const Game& game, const std::string& team);
    void draw_resource_tab(Surface& s, const Game& game, const std::string& team);
    void draw_game_tab(Surface& s, int warpstones);
    void draw_multiplayer_tab(Surface& s, const Game& game);
    void draw_statz(Surface& s, const Game& game);
    void draw_battle_bars(Surface& s, const Game& game, int team);
    void put_grunt(Surface& s, int32_t head_x, int y, int tool_x, int health, bool alive, const std::string& tool,
                   const std::string& toy);
    // Rows of the Statz and Battlez page: the middle of row i (picture pixels).
    static int bar_row_y(int i, bool statz);
};

}  // namespace gruntz
