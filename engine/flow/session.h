#pragma once
// Spielablauf von gruntz.exe: Titelbilder -> Hauptmenü -> Levelwahl -> Ladebildschirm -> Level -> Bootybildschirm
// -> Levelwahl. Hält Frontend (engine/frontend) und das laufende Level (LevelPlay) und verteilt Eingaben, Zeit und
// Ton. Kennt kein Fenster: gruntz.exe gibt Eingaben in Bildpixeln und zeichnet in einen Surface, die Tests ebenso.
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "assets/rez_archive.h"
#include "flow/chat.h"
#include "flow/internal_menu.h"
#include "flow/level_play.h"
#include "flow/match_reporter.h"
#include "flow/movie_play.h"
#include "flow/net_game.h"
#include "flow/online_lobby.h"
#include "flow/pointer.h"
#include "flow/script.h"
#include "flow/sound_sink.h"
#include "frontend/frontend.h"
#include "mods/mod_set.h"
#include "net/match.h"
#include "re/perf.h"
#include "scene/sprite_cache.h"

namespace gruntz {

namespace net {
struct ConnectError;
}

class NetSim;
class Surface;

struct SessionInput {
    PointerInput pointer;  // Bildpixel
    bool escape = false;   // Esc gedrückt (Zustand)
    bool pause = false;  // P gedrückt (Zustand): Level anhalten oder weiter (Taste vermutet, nicht am Original geprüft)
    // Vorläufige Tasten, bis das Spielmenü (Karte 3263) Knöpfe dafür hat: R Level neu, C zurück zum Kontrollpunkt.
    bool restart = false;
    bool checkpoint = false;
    bool scroll_left = false, scroll_right = false, scroll_up = false, scroll_down = false;
    bool edge_scroll = false;
    bool tool_key = false, toy_key = false;  // T und Y (LevelInput)
    std::vector<int> keys;  // Karte 3442: in diesem Bild neu gedrückte Tasten (flow/keys.h), siehe LevelInput
    std::string text;       // typed characters of this frame (Window::take_text), for the chat
    bool ctrl = false;
};

// "-level 5" sucht LEVEL5.WWD in allen Gebieten (Patch zuerst, wie GameData::find), sonst gilt der Wert als
// Archivpfad (".WWD" wird ergänzt). Wirft, wenn eine Levelnummer nicht zu finden ist.
std::string find_level_path(const GameData& data, const std::string& level);

constexpr int kFrontendW = 640, kFrontendH = 480;  // the frontend draws 640x480 in the middle (frontend/frontend.h)

class Session {
public:
    enum class Mode { Frontend, Level };

    // width x height: Bildgröße (Surface). sink darf nullptr sein (stumm).
    Session(const GameData& data, int width, int height, SoundSink* sink);
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    // Gleich ins Level (-level N), ohne Ladebildschirm. Danach geht es wie gewohnt über den Bootybildschirm ins Menü.
    void start_level(const std::string& level_path);
    // Frontend an einem Ziel beginnen (-menu ziel), siehe Frontend::jump_to.
    bool jump_to(const std::string& target);

    // Ein Schritt um ms Millisekunden (Ablaufzeit; der Aufrufer kappt lange Pausen).
    void update(int ms, const SessionInput& in);
    void draw(Surface& target);
    // Neue Bildgröße (Fenster geändert), gilt für das laufende und alle folgenden Level.
    void set_size(int width, int height);
    // Ränder ums 640x480-Menü in breiten Fenstern: unscharfe, abgedunkelte Kopie (true) oder schwarz.
    void set_blur_borders(bool on) { blur_borders_ = on; }
    // The mods for all levels that start from now on (docs/modding.md). Network games never use them, all players need
    // the same level. hook runs their scripts and must outlive the session, nullptr for none.
    void set_mods(ModSet mods, LevelHook* hook = nullptr) {
        mods_ = std::move(mods);
        hook_ = hook;
    }
    // Seitenleiste und eigener Mauszeiger in jedem Level (LevelPlay side_bar), Vorgabe an; gilt ab dem nächsten Level.
    void set_side_bar(bool on) { side_bar_ = on; }
    // Internes Menü (F-Taste, Karte 3797): im Hintergrundmodus und im Autopiloten false, es öffnet dann nie.
    void set_menu_allowed(bool on) { menu_.set_allowed(on); }
    bool menu_open() const { return menu_.is_open(); }
    // Darstellung für den Reiter Graphics des internen Menüs: die App meldet den aktuellen Stand je Bild und holt mit
    // take_display_change, was der Spieler im Menü geändert hat (dann Fenster und ini anpassen).
    void set_display(const DisplayChoice& d) { menu_.set_display(d); }
    bool take_display_change(DisplayChoice& out) {
        out = menu_.display();
        const bool dirty = display_dirty_;
        display_dirty_ = false;
        return dirty;
    }

    // The performance display (anvil re/perf.h, Ctrl+F11). The session feeds it settings and network figures, the app
    // hands it to its window. Not allowed until the app says so: tests, autopilot runs and recordings never have it.
    re::perf::Display& performance() { return perf_; }

    bool quit() const { return quit_; }
    Mode mode() const { return level_ ? Mode::Level : Mode::Frontend; }
    // Kennung des gezeigten Menübildschirms für den punktweisen Übergang (gfx/dissolve.h), -1 im Level und im Film.
    int screen_id() const;
    // true, wenn die Engine den Mauszeiger selbst zeichnet (Level ohne Menüseite und ohne internes Menü darüber).
    bool game_cursor() const { return level_ && !frontend_.over_level() && !menu_.is_open(); }
    Frontend& frontend() { return frontend_; }
    LevelPlay* level() { return level_.get(); }
    // Letzte Ergebnisse (für Tests und Log).
    const BootyStats& last_booty() const { return last_booty_; }
    int levels_started() const { return levels_started_; }

    // Spielstand der Levelwahl in path, Zeilen "schlüssel = zahl": "unlocked" (Frontend::set_unlocked, fehlt die Datei:
    // nur Level 1), "warpN" (in Level N gefundene WARP-Buchstaben als Bits W A R P) und "completed" (Level 32
    // gewonnen), dazu "statsN" (numbers of the last win in level N, BootyCounts::to_text). Geschrieben wird nach jedem
    // Sieg in einem Questz-Level. Ohne Aufruf bleibt alles frei und nichts wird geschrieben.
    // seed, here and below: read while path does not exist yet (core/player_files.h).
    void set_progress_file(const std::string& path, const std::string& seed = {});
    // WARP-Buchstaben eines Gebiets (1 bis 8) aus seinen vier Leveln, in der Reihenfolge W A R P.
    std::string warp_letters(int area) const;
    // Sums of the last wins in the levels of an area (1 to 8), empty until its fourth stage is won. A file from before
    // the statistics lacks levels: they count nothing until they are played again.
    std::optional<BootyCounts> area_statistics(int area) const;
    // Optionen (Frontend-Seite OPTIONZ): liest path, wendet an und schreibt nach jeder Änderung. Ohne Aufruf gelten
    // die Vorgaben, nichts wird geschrieben (Hintergrundmodus).
    void set_options_file(const std::string& path, const std::string& seed = {});
    void apply_options();
    // Spielstand (Karte 3262): Seitenleiste "Save Game" schreibt ihn nach path, "Load Game" und Einzelspieler
    // LOADGAME laden ihn. Ohne Aufruf (Hintergrundmodus) wird nichts gespeichert.
    void set_save_file(const std::string& path, const std::string& seed = {});
    bool save_game();
    bool load_game();
    // Speed-Modus (Karte 3447). Aufnahme: der Befehlsstand des Levels (Format flow/save_game.h) geht beim Verlassen
    // des Levels und beim Programmende nach path. Wiedergabe: load_game_from startet das Level und spielt ihn nach.
    // script_action führt die Skriptbefehle teleport und give aus; false ohne Level, Grunt oder bei belegter Kachel.
    void set_record_file(const std::string& path) { record_path_ = path; }
    bool load_game_from(const std::string& path);
    bool script_action(const ScriptStep& step);
    // Filme (Karte 3265): aus <Spielordner>/MOVIEZ (find_movie_file). play_movies spielt die Namen ("LOGO", "INTRO",
    // "FINAL") nacheinander, Klick oder Esc überspringt einen. Moviez im Menü und das Finale nach Level 32 nutzen das.
    bool play_movies(const std::vector<std::string>& names);
    MoviePlay* movie() { return movie_.get(); }
    bool paused() const { return paused_; }
    // Level von vorn (gleicher Pfad, ohne Ladebildschirm) bzw. zurück zum letzten Kontrollpunkt. false ohne Level
    // bzw. ohne erreichten Kontrollpunkt.
    bool restart_level();
    bool restart_from_checkpoint();

    // Netzspiel (Karte 3440, session_net.cpp). Name und Port für HOST und JOIN; loopback: nur auf 127.0.0.1 lauschen
    // (Hintergrundmodus). host_game: Karte aus GAME/MULTI, leer = die erste; join_game: "adresse[:port]". Die Fassungen
    // mit fertiger Verbindung sind für Tests.
    void set_net(const std::string& name, int port, bool loopback);
    // Lobby server with the list of open games, "host[:port]" or "none" (the default here, for the tests).
    void set_lobby(const std::string& setting) { online_.set_server(setting); }
    void set_lan(uint16_t port) { online_.set_lan(port); }
    // -matchreport: like the tick box in the launcher, the host reports the match (flow/match_reporter.h).
    void set_match_report(bool on) { report_switch_ = on; }
    bool host_game(const std::string& map);
    bool host_game(std::unique_ptr<net::Acceptor> door, const std::string& map);
    bool join_game(const std::string& address);
    void join_game(std::unique_ptr<net::Link> link);
    bool start_net_game();  // Host in der Lobby
    net::Match* match() { return match_.get(); }
    // A match, the lobby server or the home network: their deadlines count in update ms against another program.
    bool on_network() const { return match_ || online_.active(); }
    // Is a chat line being typed (session_chat.cpp)? Then the window has to deliver characters.
    const Chat& chat() const { return chat_; }

    // Bildpixel eines Skriptziels (button, grunt, tile, rtile), für ScriptPlayer.
    bool locate(const ScriptStep& step, int& x, int& y);

private:
    // easy -1 and no battle setup: as the options say
    void enter_level(const std::string& level_path, int easy = -1,
                     const std::optional<Game::BattleSetup>& battle = std::nullopt);
    void leave_level(bool booty);
    void update_music();
    // Uses, applies and saves options changed while the game runs.
    void keep_options(const GameOptions& o);
    void save_options();
    // Ctrl+F11 everywhere: the next level of the performance display. The game never sees that key press.
    SessionInput take_performance_key(SessionInput in);
    void report_network();
    void play_sound(const std::string& path);  // once, in the middle
    // Chat (session_chat.cpp). Where it is right now, nothing: no chat on this screen.
    std::optional<ChatArea> chat_area() const;
    SessionInput take_chat_input(SessionInput in);  // what is left for menu and level
    void take_chat_lines(int ms);
    // Ein Schritt des Frontends samt Tönen und geänderten Optionen (Menü, oder Optionz und Hilfe über dem Level).
    FrontendResult step_frontend(int ms, const SessionInput& in);
    void open_over_level(bool help);
    void set_paused(bool on);
    // A win ends the level at once: the logic reports it only after the exit animation (4960 ms). A defeat opens its
    // dialog after Game::lost_dialog_delay, in the network game the statistics follow without it.
    void check_level_end(int ms);
    void step_lost_dialog(const SessionInput& in);
    bool update_internal_menu(int ms, const SessionInput& in);
    void update_movie(int ms, const SessionInput& in);
    void update_level(int ms, const SessionInput& eff);
    void step_quit_dialog(int ms, const SessionInput& in, bool esc_press);
    bool take_bar_action(int ms, SideBar::Action bar, bool net);
    bool take_level_requests(bool net);
    bool enter_secret_level(bool net);
    bool take_restart_keys(const SessionInput& in);  // R and F9; true: the level starts again
    void net_idle(int ms);  // Netzspiel läuft weiter, während Rückfrage oder Menüseite offen ist
    void update_net(int ms);
    void leave_closed_match();  // back to the menu with the reason, unless the result already stands
    void enter_net_level();
    void choose_next_map();      // as host in the lobby
    void check_own_map(int ms);  // as player in the lobby
    void net_action(const FrontendResult& r);
    void close_match();
    void end_report();  // the hosted game is over, one way or the other
    // The list of open games (session_online.cpp).
    void join_listed(uint32_t id);
    void update_online(int ms);
    std::optional<net::SessionInfo> own_open_game() const;
    NetGamesView games_view() const;
    std::string online_note() const;  // line for the host: is the game in the list?
    std::string close_text() const;
    // What the player reads when a connection cannot even begin.
    static std::string connect_error_text(const net::ConnectError& error, const std::string& otherwise);
    // Still trying to get into a game: the host has not let us into its lobby.
    bool joining() const { return match_ && !host_ && match_->lobby().seats[0].name.empty(); }
    NetLobbyView lobby_view() const;

    void update_menu_actions(const InternalMenu::Result& m);
    void teleport(const std::string& level_path);
    void draw_scene(Surface& target);
    re::menu::Rect menu_area() const;  // of the internal menu: the playfield in a level, else the picture

    const GameData& data_;
    ModSet mods_;
    const GameData original_data_;  // without the files of mods: a network game runs on them on every machine
    InternalMenu menu_;
    re::perf::Display perf_;
    bool menu_was_open_ = false;
    bool jumped_ = false;  // reached by teleport (GRU-6371): winning leaves the progress of the player alone
    bool display_dirty_ = false;
    int width_, height_;
    bool blur_borders_ = true;
    bool side_bar_ = true;
    bool bar_left_ = false;  // Leiste links, über Level hinweg (nicht über Programmstarts)
    SoundSink* sink_;
    SpriteCache sprites_;  // Bilder des Frontends; jedes Level hat einen eigenen Speicher
    Frontend frontend_;
    std::unique_ptr<LevelPlay> level_;
    std::string pending_level_;
    std::string music_;        // laufende Frontend-Musik
    bool input_armed_ = true;  // nach Wechsel Level <-> Frontend erst nach Loslassen aller Tasten reagieren
    bool escape_was_down_ = false, pause_was_down_ = false, restart_was_down_ = false;
    bool checkpoint_was_down_ = false;
    bool paused_ = false;
    bool completed_ = false;         // Level 32 gewonnen (Finale im Menü frei)
    bool name_from_switch_ = false;  // -name goes before the name of the options file
    std::string progress_path_;
    int warp_[Frontend::kLevelCount] = {};
    std::optional<BootyCounts> stats_[Frontend::kLevelCount];
    // Nummer 1 bis 32 eines Questz-Levels aus dem Archiv, sonst 0 (Training, Geheimlevel, eigene Level, Battlez).
    int quest_level(const std::string& path) const;
    void level_completed();
    std::string options_path_, options_seed_;
    std::string save_path_, save_seed_;
    std::string record_path_;
    void record();
    SaveGame level_state() const;  // of the running level, to be written to a file
    LevelHook* hook_ = nullptr;
    std::string movie_file_;
    std::unique_ptr<MoviePlay> movie_;
    std::vector<std::string> movie_queue_;
    bool movie_skip_armed_ = false;
    int saved_music_ = 0, saved_sound_ = 0, saved_voice_ = 0;
    void toggle_sound(const std::string& what);  // "music", "sfx" oder "voice"
    bool next_movie();
    int end_timer_ms_ = -1;
    bool quit_ = false;
    // Netzspiel: match_ steht von HOST bzw. JOIN bis zum Verlassen der Statistik; net_sim_ gehört zum Level.
    std::unique_ptr<net::Match> match_;
    net::MatchHost* host_ = nullptr;      // zeigt in match_, wenn man selbst Host ist
    net::MatchClient* client_ = nullptr;  // points into match_ when somebody else hosts
    MapWatch map_watch_;
    std::string map_problem_;  // why the map of the network game does not work here, for the player
    std::unique_ptr<NetSim> net_sim_;
    bool net_finished_ = false;
    Chat chat_;
    bool chat_keys_down_ = false;  // T or Y may still be down from typing
    int net_port_ = 28800;
    bool net_loopback_ = false;
    OnlineLobby online_;
    MatchReporter report_;
    bool report_switch_ = false;
    uint16_t host_port_ = 0;    // TCP port the own game listens on, 0: not reachable over the network
    uint16_t listed_port_ = 0;  // joining a game of the list: its TCP port, otherwise 0
    BootyStats last_booty_;
    int levels_started_ = 0;
};

}  // namespace gruntz
