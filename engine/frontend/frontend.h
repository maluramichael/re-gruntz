#pragma once
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "assets/animation.h"
#include "core/game_options.h"
#include "frontend/booty_counts.h"
#include "frontend/font.h"
#include "frontend/list_pager.h"
#include "gfx/surface.h"

namespace gruntz {

class GameData;
class SpriteCache;

// Eingabe für einen Schritt des Frontends, in Bildschirmpixeln des Surface (nicht des Fensters).
struct FrontendInput {
    int mouse_x = -1;  // -1: Maus unbekannt
    int mouse_y = -1;
    bool mouse_left = false;   // Taste gedrückt (Zustand, keine Flanke)
    bool escape = false;       // Esc gedrückt (Zustand, keine Flanke)
    bool mouse_right = false;  // Zustand; zählt nur beim Warten nach dem Laden
    bool key = false;          // in diesem Schritt eine Taste neu gedrückt (Flanke), ebenso
    // Spielhilfe "Menu Navigation": Pfeil hoch, Pfeil runter und Enter, in diesem Schritt neu gedrückt (Flanke).
    bool up = false, down = false, enter = false;
    std::string typed;  // in diesem Schritt getippte Zeichen (Felder NAME und ADDRESS im Mehrspieler)
    bool backspace = false;
};

// Ergebnis eines Schritts an den Aufrufer.
struct FrontendResult {
    // Ab HostGame: Mehrspieler (Karte 3440), die Verbindung führt die Session.
    enum class Action {
        None,
        StartLevel,
        Quit,
        LoadGame,
        PlayMovie,
        HostGame,    // level_path: Karte
        JoinGame,    // level_path: Adresse
        JoinListed,  // game: a game of the list
        NetStart,
        NetLeave,
        NetSeat,  // value: Platz 0 bis 3
        NetMap,
        NetMaxGruntz
    };
    Action action = Action::None;
    std::string
        level_path;  // bei StartLevel: Archivpfad mit Endung, z. B. "AREA1/WORLDZ/LEVEL1.WWD"; bei PlayMovie der Film
    int value = 0;
    uint32_t game = 0;
};

// The open games on the JOIN page (the session gets them from the lobby server).
struct NetGamesView {
    struct Game {
        uint32_t id = 0;
        std::string text;
        bool open = false;  // has a free seat
        bool operator==(const Game& o) const { return id == o.id && text == o.text && open == o.open; }
    };
    std::vector<Game> games;
    std::string info;  // line at the bottom
    bool operator==(const NetGamesView& o) const { return games == o.games && info == o.info; }
};

// Was die Lobby-Seite zeigt (die Session füllt es aus der Verbindung).
struct NetLobbyView {
    bool host = false, can_start = false, connecting = false;
    int max_gruntz = 8;
    std::string map;       // Anzeigename der Karte
    std::string seats[4];  // eine Zeile je Platz
    std::string info;      // Zeile unter den Knöpfen
    std::string note;      // second line, for the host: is the game in the online list?
    bool operator==(const NetLobbyView& o) const {
        return host == o.host && can_start == o.can_start && connecting == o.connecting && max_gruntz == o.max_gruntz &&
               map == o.map && seats[0] == o.seats[0] && seats[1] == o.seats[1] && seats[2] == o.seats[2] &&
               seats[3] == o.seats[3] && info == o.info && note == o.note;
    }
};

// Werte für den Bootybildschirm nach einem Level (liefert die Spiellogik).
struct BootyStats : BootyCounts {
    std::string level_path;  // wie bei StartLevel
    bool won = false;        // the show of the original (warpstone, texts, "Perfect") only after a win
    // Sums over the area, once its last stage is won: a click shows them after the numbers of the level.
    std::optional<BootyCounts> world;
    std::string letters;  // in diesem Level gefundene WARP-Buchstaben, z. B. "W"
    int letters_total = 0;
    // WARP-Zeile (nur Questz-Level 1 bis 32): Stufe 1 bis 4 im Gebiet und die in allen vier Stufen gefundenen
    // Buchstaben (Session aus progress.ini). stage 0 = keine Zeile.
    int stage = 0;
    std::string warp_letters;
    // Battlez (Karte 3406): Battle Statz je Team (Hilfe "Completing a Battlez Game"): Fortz, Killz, Gruntz, Toolz,
    // Toyz, Powerupz, Cursez; winner = als einziges nicht besiegt.
    bool battle = false;
    int local_team = 0;    // "Victory!" gilt für dieses Team
    std::string names[4];  // Platznamen, leer: die der Computergegner
    bool net = false;      // Netzspiel: Klick führt zur Mehrspieler-Seite
    struct TeamStats {
        bool in_game = false, winner = false;
        int forts = 0, kills = 0, gruntz = 0, tools = 0, toys = 0, powerups = 0, curses = 0;
    } teams[4];
};

// Menüs und Zwischenbildschirme von Gruntz: Titelbilder, Hauptmenü mit Untermenüs, Levelwahl,
// Ladebildschirm, Bootybildschirm, Hilfe, Abspann. Zeichnet nur in einen Surface, spielt selbst keinen Ton,
// sondern meldet Tonpfade (take_sounds, music). Aufbau und Belege: docs/module-frontend.md.
class Frontend {
public:
    enum class State { Attract, Menu, Help, Credits, Loading, Booty };
    // NetHost, NetJoin, NetLobby: eigene Seiten des Mehrspielers (das Original nutzte Dialoge), sie stehen am Ende.
    enum class Page {
        Main,
        SinglePlayer,
        Questz,
        Area,
        Multiplayer,
        Moviez,
        Options,
        Custom,
        Battlez,
        BattleSetup,
        NetHost,
        NetJoin,
        NetLobby
    };

    // Schriften liegen neben GRUNTZ.REZ (LARGE.FNT ...). Fehlt eine, bleibt Text dieser Größe aus (Log).
    Frontend(const GameData& data, SpriteCache& sprites);
    ~Frontend();
    Frontend(const Frontend&) = delete;
    Frontend& operator=(const Frontend&) = delete;

    // Ein Schritt um ms Millisekunden. StartLevel und Quit kommen genau einmal.
    FrontendResult update(int ms, const FrontendInput& in);
    // Zeichnet den aktuellen Zustand, 640x480 mittig im Surface.
    void draw(Surface& s);

    // Nach dem Level: Bootybildschirm, ein Klick führt zurück zur Levelwahl des Gebiets (eigenes Level: Seite Custom,
    // Battlez: Kartenliste, Netzspiel: Mehrspieler).
    void show_booty(const BootyStats& stats);
    // Zurück ins Menü (Levelwahl des zuletzt gestarteten Gebiets, sonst Hauptmenü).
    void show_menu();
    // Ladebildschirm (Karte 3465, wie im Original): ist der Balken voll, wird das Bild abgedunkelt und wartet mit
    // "Click a mouse button or press any key to continue...", erst dann kommt StartLevel. auto_ms >= 0 geht nach so
    // vielen Millisekunden Warten von selbst weiter (unbeaufsichtigte Läufe), -1 (Vorgabe) wartet auf den Spieler.
    void set_loading_auto_ms(int auto_ms) { loading_auto_ms_ = auto_ms; }
    bool loading_waits() const { return state_ == State::Loading && time_ms_ >= kLoadingMs; }
    static constexpr int kLoadingMs = 1500;  // Dauer des Balkens (vermutet, das Original lädt so lange es dauert)

    // Optionz bzw. Hilfe aus dem laufenden Level (Reiter Game, F1): zeigt die Seite des Menüs; "Back", Esc bzw. ein
    // Klick schließt sie, danach ist over_level() wieder false.
    void open_over_level(bool help);
    bool over_level() const { return over_level_; }

    // Mehrspieler (Karte 3440): HOST (Name, Karte), JOIN (Name, Adresse) und die Lobby. Die Verbindung führt die
    // Session; die Seiten zeigen, was sie bekommen, und melden Klicks.
    void set_net_name(const std::string& name) { net_name_ = name; }
    const std::string& net_name() const { return net_name_; }
    void set_net_address(const std::string& address) { net_address_ = address; }
    const std::string& net_address() const { return net_address_; }
    void set_net_lobby(const NetLobbyView& v);  // zeigt die Lobby bzw. frischt sie auf
    const NetLobbyView& net_lobby() const { return lobby_; }
    // Was the highlighted button reached with the arrow keys? Then Enter belongs to it, not to the chat.
    bool picked_by_key() const { return hover_ >= 0 && hover_by_key_; }
    void set_net_games(const NetGamesView& v);
    const NetGamesView& net_games() const { return net_games_; }
    // Zurück auf die Mehrspieler-Seite, mit Meldung darunter (z. B. warum die Verbindung weg ist).
    void show_multiplayer(const std::string& message);
    // The JOIN page with its list, the message instead of the line about the list until the player does something.
    void show_join(const std::string& message);
    const std::string& net_message() const { return net_message_; }
    // The maps for a network game: GAME/MULTI in the order of Battlez, then "CUSTOM/<file>" (assets/custom_levels.h).
    const std::vector<std::string>& net_maps();

    // Springt direkt in einen Zustand (für Bildbelege und Tests): "attract", "main", "single", "questz",
    // "training", "area1" bis "area8", "multi", "host", "join", "moviez", "help", "credits", "loading" (Level 1),
    // "booty" (mit Vorführwerten). false, wenn das Ziel unbekannt ist.
    bool jump_to(const std::string& target);

    // Freigeschaltete Level (Karte 3262): Level 1 bis unlocked sind wählbar, ein Gebiet, sobald sein erstes Level frei
    // ist; Training immer. Sieg in Level N schaltet N + 1 frei (im Original Level nach Level,
    // mit den 4 Warpstein-Stücken eines Gebiets das nächste). Schnellstart nimmt das höchste freie Level.
    // Vorgabe: alles frei (Prüfläufe, -menu); die Session setzt den Stand aus progress.ini.
    static constexpr int kLevelCount = 32;
    void set_unlocked(int level) { quick_ = unlocked_ = level < 1 ? 1 : level > kLevelCount ? kLevelCount : level; }
    int unlocked() const { return unlocked_; }
    // Nach einem Sieg: nächstes Level freischalten. true, wenn sich der Stand geändert hat.
    bool level_won(const std::string& level_path);

    // Optionsseite (Hauptmenü OPTIONZ, Karte 3264): Lautstärke Geräusche und Musik, Scrollgeschwindigkeit. Das Original
    // nutzte einen Windows-Dialog; hier eine Menüseite mit Schrift, Knöpfen und Tönen des Menüs (06.12.2026).
    void set_options(const GameOptions& o) {
        options_ = o;
        options_.clamp();
    }
    const GameOptions& options() const { return options_; }
    // true einmal nach jeder Änderung auf der Optionsseite.
    bool take_options_changed() {
        const bool c = options_changed_;
        options_changed_ = false;
        return c;
    }
    // Eigene Level (Einzelspieler CUSTOMLEVELZ): Questz-Level aus diesem Ordner, im Original <Spielordner>\Custom\*.wwd
    // (Zeichenketten "\custom\*.wwd" und "Custom Questz Level: " in Gruntz.exe). Battlez-Karten (Name enthält
    // "Battlez", vermutet) bleiben draußen (Karte 3406). Höchstens kCustomMax Einträge, acht Zeilen je Seite.
    static constexpr size_t kCustomMax = 512;
    // Einzelspieler LOADGAME ist wählbar, wenn ein Spielstand da ist (Session, Karte 3262); Klick meldet LoadGame.
    // Moviez INTRO, FINAL, LOGO wählbar, wenn die Filmdatei da ist (Session, Karte 3265); Klick meldet PlayMovie.
    // Spielhilfe "Moviez": das Finale erst, wenn das Spiel durchgespielt ist. Vorgabe frei (Prüfläufe, -menu); die
    // Session setzt den Stand aus progress.ini.
    void set_final_unlocked(bool on) {
        final_unlocked_ = on;
        if (state_ == State::Menu) layout_page();
    }
    void set_movies_available(bool on) {
        movies_ = on;
        if (state_ == State::Menu) layout_page();
    }
    void set_can_load(bool on) {
        can_load_ = on;
        if (state_ == State::Menu) layout_page();
    }
    void set_custom_dir(const std::string& dir) {
        custom_dir_ = dir;
        net_maps_.clear();
    }
    const std::string& custom_dir() const { return custom_dir_; }
    // Battlez (Einzelspieler BATTLEZ, Karte 3406): die Schlachtfelder aus GAME/BATTLEZ im Archiv, nach der Zahl im Kopf
    // ("Gruntz - Battlez n") geordnet, die Übungskarte zuerst. Klick auf einen Eintrag meldet den Archivpfad zum Laden.
    const std::vector<std::string>& battlez_levels() const { return battlez_paths_; }
    // Nach der Kartenwahl folgt die Seite "Battlez Setup" (Dialog des Originals, FUN_00414d10): Gegner 1 bis 3 (None,
    // easy, normal, difficult), MaxGruntz; START lädt die Karte, die Werte stehen in options().
    const std::vector<std::string>& custom_levels() const { return custom_paths_; }

    State state() const { return state_; }
    Page page() const { return page_; }
    int area() const { return area_; }  // 0 = Training, 1 bis 8

    // Tonereignisse seit dem letzten Aufruf als Archivpfade (z. B. "STATEZ/MENU/SOUNDZ/SELECT.WAV").
    std::vector<std::string> take_sounds();
    // Hintergrundmusik des aktuellen Zustands als Archivpfad einer WAV-Schleife (leer = keine).
    std::string music() const;

    // The name the game shows for a level (string table of Gruntz.exe, else the header of the level file).
    std::string level_name(const std::string& path);

    // Knöpfe der aktuellen Seite: id ist der Name des Bildersatzes ("SINGLEPLAYER", "STAGE1", "BACK" ...).
    struct ButtonInfo {
        std::string id;
        int x = 0, y = 0, w = 0, h = 0;  // in 640x480
        bool enabled = false;
    };
    std::vector<ButtonInfo> buttons() const;
    // Mitte eines Knopfs der aktuellen Seite; false, wenn es ihn nicht gibt.
    bool button_center(const std::string& id, int& x, int& y) const;

private:
    struct Button;
    struct Rect {
        int x = 0, y = 0, w = 0, h = 0;
    };

    void enter_attract();
    void enter_page(Page p, int area = 0);
    void enter_loading(const std::string& level_path, int area);
    void layout_page();
    void add_page_buttons();
    void add_lobby_buttons();
    void add_battle_setup_buttons();
    void add_battlez_buttons();
    void add_custom_buttons();
    void place_in_free_space(bool net_page);
    void add_button(const std::string& id, bool enabled, const std::string& dir = std::string());
    void add_text_button(const std::string& id, const std::string& text, bool enabled);
    void layout_options();
    void layout_join();
    void layout_host();
    // The line at the bottom of a network page, wrapped.
    std::vector<std::string> net_status_lines() const;
    static constexpr int kStatusLine = 22;
    void add_list_button(const std::string& id, const std::string& text, bool enabled, int y);
    int button_index(const std::string& id) const;  // -1: not on this page
    void click_join(const std::string& id, FrontendResult& r);
    void click_host(const std::string& id, FrontendResult& r);
    void scan_custom_levels();
    void scan_battlez_levels();
    static void scan_maps(const GameData& data, const char* dir, std::vector<std::string>& paths,
                          std::vector<int>& areas);
    void type_text(const std::string& typed, bool backspace);
    void draw_battle_booty(Surface& s, int ox, int oy);
    void draw_options(Surface& s, int ox, int oy);
    std::string title_dir() const;
    void click_main(const std::string& id, FrontendResult& r);
    void click_single_player(const std::string& id, FrontendResult& r);
    void click_moviez(const std::string& id, FrontendResult& r);
    static void click_lobby(const std::string& id, FrontendResult& r);
    void click_options(const std::string& id);
    void click_battlez(const std::string& id);
    void click_battle_setup(const std::string& id);
    void click_custom(const std::string& id);
    FrontendResult click(const Button& b);
    void go_back();
    // Buttons and keys pressed in this step, mouse in 640x480 (-1: outside).
    struct Presses {
        bool press = false, release = false, esc = false, right = false, enter = false;
        int mx = -1, my = -1;
    };
    Presses take_presses(const FrontendInput& in);
    void hover_at_mouse(int mx, int my);
    void hover_by_key(bool down);
    FrontendResult update_menu(const FrontendInput& in, const Presses& k);
    void leave_booty();

    const Sprite* pcx(const std::string& path);
    // Text aus der Stringtabelle von Gruntz.exe; leer (nichts gezeichnet), wenn die Exe fehlt oder ihn nicht hat.
    std::string exe_text(uint32_t id) const;
    std::string loading_title(std::string& stage) const;
    const Sprite* dimmed(const std::string& key, const Sprite* src, int percent);
    const Sprite* button_frame(const Button& b, int frame);
    std::string page_dir() const;
    static std::string level_path(int area, int stage);
    void draw_button(Surface& s, int ox, int oy, int i);
    void draw_net_status(Surface& s, int ox, int oy);
    void draw_menu(Surface& s, int ox, int oy);
    void draw_loading(Surface& s, int ox, int oy);
    void draw_booty(Surface& s, int ox, int oy);
    void draw_booty_rows(Surface& s, int ox, int oy);
    void draw_warpstones(Surface& s, int ox, int oy);
    void draw_booty_letters(Surface& s, int ox, int oy);
    std::string booty_text() const;
    void update_booty();
    bool click_booty();  // true: the booty screen is over
    int warpstone_pieces() const;
    void draw_credits(Surface& s, int ox, int oy);
    void draw_cursor_coin(Surface& s, int cx, int cy);
    void draw_name(Surface& s, int cx, int y, const std::string& text, uint32_t color, int shadow);
    void sound(const std::string& path) { sounds_.push_back(path); }

    const GameData& data_;
    SpriteCache& sprites_;
    std::unique_ptr<BitmapFont> font_large_, font_medium_, font_small_, font_tiny_;
    std::vector<uint8_t> exe_;
    std::string version_;  // "Gruntz v1.01" aus der Versionsressource der Exe
    int loading_auto_ms_ = -1;
    bool over_level_ = false;
    Animation cursor_anim_;
    std::map<std::string, std::unique_ptr<Sprite>> pcx_cache_;
    std::map<std::string, std::unique_ptr<Sprite>> dim_cache_;
    std::map<std::string, std::string> level_names_;
    std::vector<std::string> title_screens_;
    struct CreditLine {
        std::string text;
        bool heading = false;  // Zeile ohne Einrückung in CREDITZ.TXT
    };
    std::vector<CreditLine> credit_lines_;

    State state_ = State::Attract;
    Page page_ = Page::Main;
    int area_ = 1;
    int time_ms_ = 0;   // seit Eintritt in den Zustand
    int clock_ms_ = 0;  // seit Start (Animationen)
    int title_index_ = 0;
    std::vector<Button> buttons_;
    Rect title_rect_;
    int origin_x_ = 0, origin_y_ = 0;  // Lage der 640x480 im Surface beim letzten draw
    int credits_height_ = 0;
    int hover_ = -1;  // hervorgehobener Knopf, von Maus oder Pfeiltasten
    bool hover_by_key_ = false;
    int pressed_ = -1;
    // Zuletzt gesehene Maus: nur eine bewegte Maus nimmt den Pfeiltasten die Hervorhebung weg.
    int last_mouse_x_ = -100000, last_mouse_y_ = -100000;
    bool final_unlocked_ = true;
    bool mouse_was_down_ = false;
    bool right_was_down_ = false;
    bool escape_was_down_ = false;
    bool input_armed_ = false;  // erst nach dem Loslassen aller Tasten reagieren (kein Durchklicken)
    std::string loading_path_;
    bool loading_reported_ = false;
    int unlocked_ = kLevelCount;
    int quick_ = 1;  // Ziel des Schnellstarts: ohne Spielstand Level 1
    BootyStats booty_;
    int booty_land_ms_ = 0;  // time_ms_ at which the warpstone piece lands, everything else appears with it
    bool booty_landed_ = false;
    int booty_world_ms_ = -1;  // time_ms_ of the click to the numbers of the area, -1: numbers of the level
    GameOptions options_;
    bool options_changed_ = false;
    std::string custom_dir_;
    std::vector<std::string> custom_paths_;  // Dateipfade der Einträge CUSTOM1 ...
    std::vector<int> custom_areas_;
    ListPager custom_pages_;
    bool custom_started_ = false;
    std::vector<std::string> battlez_paths_;  // Archivpfade der Einträge BATTLE1 ...
    std::vector<int> battlez_areas_;
    bool battlez_started_ = false;
    std::vector<std::string> net_maps_;
    ListPager map_pages_;  // HOST page
    std::vector<int> net_map_areas_;
    std::string net_name_ = "Player", net_address_, net_message_;
    std::string focus_;  // Feld, in das getippt wird: "NAME" oder "ADDRESS"
    NetLobbyView lobby_;
    NetGamesView net_games_;
    ListPager game_pages_;        // JOIN page
    std::string battle_pending_;  // gewählte Karte auf der Seite Battlez Setup
    int battle_pending_area_ = 1;
    bool can_load_ = false;
    bool movies_ = false;  // laufendes bzw. letztes Level kam von der Seite Custom
    std::vector<std::string> sounds_;
};

}  // namespace gruntz
