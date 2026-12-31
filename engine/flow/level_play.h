#pragma once
// Ein laufendes Level: Spiellogik (engine/game), Darstellung (engine/scene) und Ton (über SoundSink) zusammen.
// Nimmt Eingaben in Bildpixeln, rechnet sie mit der Kamera in Weltpixel um und gibt Befehle an Game; reicht Kachel-
// und Objektwechsel und Effekte an LevelView weiter und spielt Spielereignisse, ANI-Ereignistöne der Grunts und
// Ambient-Geräusche ab. Aufbau und Belege: docs/module-flow.md.
#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "assets/animation.h"
#include "assets/world.h"
#include "flow/chat.h"
#include "flow/level_hook.h"
#include "flow/level_totals.h"
#include "flow/lost_dialog.h"
#include "flow/pointer.h"
#include "flow/save_game.h"
#include "flow/side_bar.h"
#include "flow/sound_sink.h"
#include "frontend/font.h"
#include "frontend/frontend.h"
#include "game/game.h"
#include "mods/level_diff.h"
#include "scene/level_view.h"
#include "scene/sprite_cache.h"

namespace gruntz {

class GameData;
class Surface;

struct LevelInput {
    PointerInput pointer;  // Bildpixel
    bool scroll_left = false, scroll_right = false, scroll_up = false, scroll_down = false;
    bool edge_scroll = false;                // Maus am Bildrand scrollt (nur mit echter Maus im Vordergrund)
    bool tool_key = false, toy_key = false;  // T und Y: Werkzeug bzw. Spielzeug des gewählten Grunts vormerken
    // Karte 3442 (Hilfe "Hot Keyz"): in diesem Bild neu gedrückte Tasten (flow/keys.h, Buchstaben und Ziffern als
    // Zeichen) und Strg; Umschalt steht in pointer.shift.
    std::vector<int> keys;
    bool ctrl = false;
};

// Lautstärke und Balance eines Geräuschs an (x, y) bei der Kamera (cam_x, cam_y) und Bildgröße view_w x view_h.
// Eigene Festlegung (nicht am Original geprüft): im Bild volle Lautstärke, außerhalb linear leiser bis 0 bei einer
// halben Bildbreite (bzw. -höhe) Abstand vom Rand; Balance nach waagerechtem Abstand zur Bildmitte, höchstens 0,7.
void sound_position(int x, int y, int cam_x, int cam_y, int view_w, int view_h, float& volume, float& pan);

// Lautstärke eines Ambient-Geräuschs mit Rechteck (Dizgruntled game/SoundManager.ts flush): in der Rechteckmitte
// voll, zum Rand hin nach Wurzel des Abstands leiser, außerhalb 0. Ohne Rechteck (leer) überall base.
float ambient_rect_volume(float base, const WwdRect& rect, int mid_x, int mid_y);

// NOLINTNEXTLINE(clang-analyzer-optin.performance.Padding): ein Objekt je Level, Felder nach Sinn geordnet
class LevelPlay {
public:
    // Lädt das Level (Archivpfad mit .WWD, oder eine Datei auf der Platte, die nicht im Archiv liegt: eigene Level
    // aus <Spielordner>/Custom) und baut Logik und Ansicht. sink darf nullptr sein (stumm).
    // side_bar: Seitenleiste rechts und eigener Mauszeiger (Karte 3263); das Spielfeld ist dann 160 Pixel schmaler.
    // local_team: das Team, das hier spielt und angezeigt wird (Netzspiel, sonst 0).
    LevelPlay(const GameData& data, const std::string& level_path, int view_w, int view_h, SoundSink* sink,
              bool side_bar = false, const Game::BattleSetup* battle = nullptr, int local_team = 0, bool easy = false,
              const LevelDiff& mods = LevelDiff());
    ~LevelPlay();
    LevelPlay(const LevelPlay&) = delete;
    LevelPlay& operator=(const LevelPlay&) = delete;

    void update(int ms, const LevelInput& in);
    void draw(Surface& target);
    // Netzspiel (Karte 3440): statt game().tick rechnet ticker (der Lockstep der Session). Mit ticker hält nichts mehr
    // das Spiel an. idle_step ist ein Bild ohne Eingaben, während eine Rückfrage oder Menüseite offen ist.
    void set_ticker(std::function<void(int)> ticker) { ticker_ = std::move(ticker); }
    bool networked() const { return bool(ticker_); }
    void idle_step(int ms);
    // Mods (flow/level_hook.h), nullptr for none. The hook must outlive the level.
    void set_hook(LevelHook* hook) { hook_ = hook; }
    // Namen der Plätze für Meldungen und Statistik; Meldung oben im Spielfeld für ms, Status steht bis zur Änderung.
    void set_team_name(int team, const std::string& name);
    void set_notice(const std::string& text, int ms);
    void set_status(const std::string& text) { status_ = text; }
    const std::string& status() const { return status_; }
    // Network game: the chat drawn over the playfield. It must outlive the level.
    void set_chat(Chat* chat) { chat_ = chat; }
    ChatArea chat_area() const;

    // Kamera (Weltpixel der linken oberen Bildecke), wird auf das Level begrenzt.
    void set_camera(int x, int y);
    // Neue Bildgröße (Fenster geändert), die Bildmitte bleibt an derselben Weltstelle.
    void set_view_size(int w, int h);
    void center_on(int wx, int wy);  // beendet die Grunt-Kamera
    int cam_x() const { return int(cam_x_); }
    // Videoaufnahme (Karte 3915): die Kamera gleitet dem gewählten Grunt nach; ms: vergangene Videozeit.
    void ease_camera(int ms);
    // Scrollen mit Tasten und Bildrand in Pixeln je Sekunde (Optionen, GameOptions::scroll_speed).
    void set_scroll_speed(double px_per_s) { scroll_speed_ = px_per_s; }
    // Breite des Spielfelds in Bildpixeln (ohne Seitenleiste), seine linke Kante und die der Leiste. cam_x ist die
    // Weltstelle der linken Kante des Spielfelds.
    int view_height() const { return view_h_; }
    int play_w() const { return bar_shown() ? (std::max)(0, view_w_ - SideBar::kWidth) : view_w_; }
    int play_x() const { return bar_shown() && bar_->pos() == SideBar::Pos::Left ? SideBar::kWidth : 0; }
    int bar_x() const { return bar_ && bar_->pos() == SideBar::Pos::Left ? 0 : view_w_ - SideBar::kWidth; }
    // Leiste rechts, links oder eingeklappt (Karte 3512); die Bildmitte bleibt an derselben Weltstelle. Reine Anzeige.
    void set_bar_pos(SideBar::Pos pos);
    // Maus an die Seitenleiste, die Side Tabz und das eingeklappte Bild (jedes Bild, auch in der Pause); None ohne
    // Leiste. ms: Uhr für den Doppelklick.
    SideBar::Action bar_input(const PointerInput& p, int ms = 0);
    SideBar* side_bar() { return bar_.get(); }
    // Pause (die Session hält das Spiel an): "Game Paused" über dem Spielfeld, Knopf "Resume Game" (Karte 3465).
    void set_paused(bool on) {
        paused_ = on;
        if (bar_) bar_->set_paused(on);
    }
    // Rückfrage "Quit, are you sure?" (Esc im Level, Karte 3465) mitten im Spielfeld. Solange sie offen ist, ruft die
    // Session nur quit_dialog_input; sie ist für Leiste und Spielfeld gesperrt (so im Original).
    enum class Answer { None, Yes, No };
    void open_quit_dialog(const PointerInput& p);
    void close_quit_dialog();
    bool quit_dialog() const { return dialog_open_; }
    Answer quit_dialog_input(const PointerInput& p);
    // Mitte von "YES" oder "NO" in Bildpixeln (Skripte und Tests); false ohne offene Rückfrage.
    bool quit_dialog_button(const std::string& name, int& x, int& y) const;
    // The dialog after a defeat (flow/lost_dialog.h). While it is open the session calls only lost_dialog_input.
    void open_lost_dialog();
    bool lost_dialog() const { return lost_dialog_.is_open(); }
    LostDialog::Choice lost_dialog_input(const PointerInput& p, const std::vector<int>& keys);
    bool lost_dialog_button(const std::string& name, int& x, int& y) const;
    // Lage der Übersichtskarte in Bildpixeln und Pixel je Kachel; false, wenn sie nicht zu sehen ist (ohne Leiste und
    // auf der Game-Seite).
    struct MinimapRect {
        int x = 0, y = 0, w = 0, h = 0;
        double scale = 0;
    };
    bool minimap_rect(MinimapRect& m) const;
    // Ordner des Mauszeigers unter GAME/IMAGEZ/CURSORZ (Spielhilfe "Dynamic Mouse Pointer"): Werkzeug des einen
    // gewählten Grunts, wenn er an der Stelle unter dem Zeiger etwas damit tun kann (Game::can_act), das vorgemerkte
    // Werkzeug oder Spielzeug immer, sonst POINTER. cursor_animates: er kann es dort, das Symbol bewegt sich.
    std::string cursor_set() const;
    bool cursor_animates() const;
    int cam_y() const { return int(cam_y_); }

    // Bildpixel des n-ten eigenen Grunts (1 = erster, lebend), false wenn es ihn nicht gibt.
    bool own_grunt_screen(int n, int& x, int& y) const;
    // Bildpixel der Mitte einer Kachel der Hauptebene.
    void tile_screen(int tx, int ty, int& x, int& y) const;

    // Posen wie gezeichnet (mit Aufhebe-Animation aus dem Pickup-Ereignis, siehe Integration in docs/module-flow.md).
    const std::vector<GruntPose>& poses() const { return poses_; }
    GameState state() const { return game_.state(); }
    BootyStats booty() const;
    const std::string& path() const { return path_; }
    int area() const { return area_; }

    Game& game() { return game_; }
    LevelView& view() { return *view_; }
    const WwdLevel& level() const { return level_; }
    size_t animation_sounds() const { return animation_sounds_; }
    size_t object_sounds() const { return object_sounds_; }  // davon aus Levelobjekten und Effekten

    // Kontrollpunkt (Karte 3262): beim Erreichen sichert das Level Spiel, Ansicht, Kamera und Tode (Dizgruntled
    // saveLevel am CheckpointFlag). restore_checkpoint setzt alles darauf zurück; false, wenn keiner erreicht wurde.
    void save_checkpoint();     // sonst beim Ereignis Checkpoint; öffentlich für Tests
    bool restore_checkpoint();  // ausgelöste ANI-Ereignistöne (Diagnose, Tests)

    // Hilfebuch (InGameText): 1160 ms nach dem Aufheben steht der Text aus der Stringtabelle von Gruntz.exe im
    // Spielordner (assets/exe_strings.h) über dem Spielfeld, das Spiel hält an, bis ein Klick (oder Esc über die
    // Session) ihn schließt. Wie Dizgruntled PickupController.showHelp und Level.ts (Help pausiert).
    const std::string& help_text() const { return help_text_; }
    // Spielstand (Karte 3262, flow/save_game.h): Befehle und Zeit heraus, bzw. auf einem frisch geladenen Level die
    // Befehle zu ihren Zeiten nachspielen (stumm, Ansicht und Kontrollpunkt laufen mit).
    SaveGame save_state() const;
    void restore_from(const SaveGame& s);
    void close_help();
    // Action Optionz (Karte 3258, nach den Hilfetexten in Gruntz.exe): Rechtsklick auf einen eigenen Grunt öffnet
    // über ihm GAME/IMAGEZ/ACTIONOPTIONZMENUBAR mit Werkzeug und Spielzeug als Chip; Linksklick auf den Chip merkt ihn
    // vor (Zeiger wird CURSORZ/<NAME>Z), der nächste Linksklick auf eine brauchbare Stelle ist das Ziel. Zauberstab und
    // Schriftrolle wirken sofort. T und Y merken ohne Kasten vor. Kasten zu: Klick daneben, Rechtsklick oder Esc.
    enum class Armed { None, Tool, Toy };
    int32_t action_grunt() const { return action_grunt_; }
    Armed armed() const { return armed_; }
    void action_box(int& x, int& y) const {  // linke obere Ecke des Kastens in Bildpixeln
        x = box_x_;
        y = box_y_;
    }
    // Esc: schließt Hilfetext, Kasten oder Vormerkung; true, wenn etwas zu war.
    bool close_overlay();
    // Anfragen der Tasten an die Session (Strg+M/S/V Musik, Geräusche, Stimmen; F1 Hilfe, F2/F5 speichern, F3/F8
    // laden), einmal abholen. Namen: "music", "sfx", "voice", "help", "save", "load".
    std::vector<std::string> take_requests() {
        std::vector<std::string> r;
        r.swap(requests_);
        return r;
    }
    // Gruppen 1 bis 9 (Strg+Ziffer weist die Auswahl zu), Heimatfort, Fort-Reihe, Kartenpunkte, Grunt-Kamera, Griffe
    // aus der Grunt-Maschine per Ziffernblock (zum Testen lesbar).
    const std::vector<int32_t>& group(int n) const;
    int map_point_count() const { return int(map_points_.size()); }
    int32_t following() const { return follow_id_; }
    int grabbed_slot() const { return grab_slot_; }
    bool grabbed_baked() const { return grab_baked_; }
    // Geheimlevel ausgelöst (GameEventKind::SecretLevel): Pfad einmal, sonst leer.
    std::string take_secret_level() {
        std::string s;
        s.swap(secret_level_);
        return s;
    }

private:
    bool bar_shown() const { return bar_ && bar_->pos() != SideBar::Pos::Hidden; }
    // Liegt die Bildstelle im Spielfeld (nicht auf Leiste oder Side Tab)?
    bool in_play(int x, int y) const;
    int screen_left() const { return cam_x() - play_x(); }  // Weltstelle von Bildpixel x = 0
    void scroll_back() { view_->scroll_back(cam_x(), cam_y(), view_w_, view_h_, play_w(), game_.time_ms()); }
    void to_world(int x, int y, int& wx, int& wy) const { surface_to_world(x, y, screen_left(), cam_y(), wx, wy); }
    int32_t own_grunt_at(int wx, int wy) const;
    void start_grunt_cam(int32_t grunt_id);
    void follow_grunt();  // jedes Bild nach dem Spiel
    void grunt_clicked(const SideBar::GruntClick& c);
    void draw_grunt_cam(Surface& target);
    struct AniInfo {
        bool ok = false;
        Animation anim;
        std::vector<FrameTiming> timing;
    };
    struct GruntSound {
        std::string ani;
        int frame = -1;
        SoundSink::Handle voice = 0;
    };
    struct Ambient {
        std::string path;
        float volume = 0;
        WwdRect rect;
        bool loop = false;
        int32_t play_min = 0, play_max = 0, pause_min = 0, pause_max = 0;
        bool paused = false;
        int32_t next_ms = 0;
        bool on = false;  // Dauerschleife angefordert
        SoundSink::Handle handle = 0;
    };

    void take_slot_keys(const LevelInput& in);
    PointerInput field_pointer(const PointerInput& in) const;
    void place_grabbed(int wx, int wy);
    void toggle_selected(int wx, int wy);
    void armed_click(const PointerAction& a, int wx, int wy);
    bool side_tab_double_click(const PointerAction& a);
    void creation_pad_click(TilePos t);
    void left_click(const PointerAction& a, int wx, int wy);
    void right_click(const PointerAction& a, int wx, int wy);
    void drop_chip(int slot, int x, int y);
    void release_dragged_grunt(const PointerInput& p);
    void handle_pointer(const LevelInput& in);
    void advance(int ms);  // Spiel weiterrechnen und alles Sichtbare und Hörbare nachziehen
    void show_target(int wx, int wy, bool use_tool);
    void apply_changes();
    void settle();  // nach game_.tick: Ansicht, Ereignisse, Posen, Hilfetext, Kontrollpunkt
    void play_voice(const GameEvent& e);
    void announce_conquest(const GameEvent& e);
    void handle_events();
    void update_poses();
    void grunt_animation_sounds();
    void object_animation_sounds();
    void update_ambient();
    // Dauerschleife starten oder stoppen, je nachdem ob die Mitte des Spielfelds im Rechteck liegt.
    void update_ambient_loop(Ambient& a, int mid_x, int mid_y);
    std::string help_string(uint32_t id);
    void load_texts();  // Gruntz.exe und die Schriften, einmal
    void dialog_origin(int& x, int& y) const;
    void draw_pause(Surface& target);
    void draw_quit_dialog(Surface& target);
    void draw_dialogs(Surface& target);
    LostDialog::Area lost_dialog_area() const { return {play_x(), play_w(), view_h_}; }
    void draw_help(Surface& target);
    void draw_minimap(Surface& target);
    void draw_action_box(Surface& target);
    bool action_box_click(int x, int y);  // true: Klick verbraucht
    // late_ms: the sound was due that long ago, its minimum interval counts from there.
    void play_at(const std::string& path, int x, int y, uint32_t late_ms = 0);
    const AniInfo& ani_info(const std::string& path);
    uint32_t random();

    const GameData& data_;
    std::string path_;
    WwdLevel level_;
    uint32_t mods_ = 0;                        // SaveGame::mods
    std::optional<Game::BattleSetup> battle_;  // SaveGame::battle
    SpriteCache sprites_;
    std::unique_ptr<LevelView> view_;
    Game game_;
    SoundSink* sink_;
    int view_w_, view_h_;
    int area_ = 1;
    double cam_x_ = 0, cam_y_ = 0;
    double scroll_speed_ = 400.0;
    PointerTracker pointer_;
    std::unique_ptr<SideBar> bar_;
    PointerInput last_pointer_;
    std::string help_text_, help_pending_;
    std::string secret_level_;
    int32_t action_grunt_ = 0;
    int box_x_ = 0, box_y_ = 0;
    Armed armed_ = Armed::None;
    int32_t armed_grunt_ = 0;   // wechselt die Auswahl, ist die Vormerkung weg
    int64_t ui_ms_ = 0;         // Uhr der Oberfläche (Zeigerbilder, Doppelklick)
    TilePos pad_tile_{-1, -1};  // letzter Klick auf einen Erschaffungspunkt (Doppelklick)
    int64_t pad_click_ms_ = -1000000;
    bool tool_key_was_ = false, toy_key_was_ = false;
    int64_t help_due_ms_ = -1;
    bool help_armed_ = false;  // Taste seit dem Erscheinen losgelassen
    bool exe_read_ = false;
    std::vector<uint8_t> exe_;
    std::optional<std::vector<uint32_t>> minimap_palette_;  // aus exe_ für area_, leer = mittlere Kachelfarbe
    std::unique_ptr<BitmapFont> help_font_, big_font_;
    bool paused_ = false;
    bool dialog_open_ = false;
    bool dialog_was_left_ = true;
    LostDialog lost_dialog_;
    std::vector<GruntPose> poses_;
    // Tasten (Karte 3442)
    std::vector<std::string> requests_;
    std::map<int, std::vector<int32_t>> groups_;
    std::set<int32_t> grouped_;   // Gruntz mit Gruppenanzeige in der Seitenleiste
    std::vector<TilePos> forts_;  // ExitTrigger: das eigene Fort zuerst
    int fort_index_ = -1;
    std::vector<std::pair<int, int>> map_points_;  // Weltpixel der Bildmitte
    int map_point_ = -1;
    int32_t follow_id_ = 0;    // Grunt-Kamera
    int64_t follow_ms_ = 0;    // seit wann (im Netzspiel kommt die Auswahl erst später an)
    int64_t bar_ms_ = 0;       // Uhr der Leiste, läuft auch in der Pause
    int32_t click_grunt_ = 0;  // letzter Linksklick auf einen eigenen Grunt (Doppelklick: Side Tab)
    int click_x_ = 0, click_y_ = 0;
    int64_t click_ms_ = 0;
    int grab_slot_ = -1;
    bool grab_baked_ = false;     // gebackener Grunt am Zeiger (Ofen oder Ziffernblock 0)
    int grab_oven_ = -1;          // aus welchem Ofen, -1: erster voller
    bool grab_dragging_ = false;  // mit gedrückter Taste aus dem Ofen gezogen
    // Kann der eine gewählte Grunt an der Bildstelle etwas tun? Für Zeiger und Linksklick.
    bool can_act_at(int x, int y, Game::Aim aim) const;
    std::string item_cursor(const std::string& item) const;  // Zeigerordner eines Werkzeugs oder Spielzeugs, "" ohne
    void use_slot(Armed slot, const GruntInfo& g);           // Chip der Action Optionz bzw. T und Y
    void draw_range_line(Surface& target);
    void draw_cursor(Surface& target);
    void handle_ctrl_key(int k);
    void grab_machine_slot(int k);
    void handle_keys(const LevelInput& in);
    int32_t ease_id_ = 0;  // ease_camera: Grunt im Blick und seit wann (Videozeit)
    int ease_ms_ = 0;
    void center_on_selection();
    void assign_group(int n);
    void select_group(int n);
    void refresh_group_display();
    // Flüche (Karte 3406): Musik des Levels merken, damit sie nach dem letzten Fluch zurückkommt.
    std::string level_intro_, level_theme_;
    bool curse_music_ = false;
    void update_curses();
    std::function<void(int)> ticker_;
    LevelHook* hook_ = nullptr;
    bool hook_started_ = false, hook_resumed_ = false;
    std::vector<GameEvent> hook_events_;  // since the last step
    void start_hook();
    void step_hook(const std::vector<int>& keys);
    std::string team_names_[4] = {"Player", "Zed", "Serra", "Jebediah"};  // Platznamen wie im Setup (FUN_00415dc0)
    std::string status_;
    int64_t armed_ms_ = 0;  // wann vorgemerkt wurde (im Netzspiel kommt die Auswahl erst später an)
    // Meldung oben im Spielfeld (Battlez: "X was conquered by Y!", 5 s), erst ab dem zweiten Bild Schrift.
    std::string notice_;
    int64_t notice_until_ms_ = -1;
    Chat* chat_ = nullptr;
    void ensure_notice_font();
    void draw_notice(Surface& target);
    void draw_curses(Surface& target);
    std::map<int32_t, std::string> pickup_anim_;  // Grunt -> Name der Aufhebe-Animation (PICKUPS/<NAME>)
    std::map<int32_t, GruntSound> grunt_sounds_;
    std::map<std::string, AniInfo> anis_;
    std::set<std::string> logged_events_;  // ANI|Ereignis, je Paar einmal ins Log
    std::set<std::string> frame_sounds_;   // in diesem Schritt schon gespielte Töne
    std::vector<Ambient> ambient_;
    LevelTotals totals_;
    int deaths_ = 0;
    uint32_t rng_ = 0x2545f491u;
    struct Checkpoint {
        std::shared_ptr<const Game::Impl> game;
        std::unique_ptr<LevelView> view;
        double cam_x = 0, cam_y = 0;
        int deaths = 0;
    } checkpoint_;
    void start_ambient();
    bool checkpoint_pending_ = false;
    size_t animation_sounds_ = 0;
    size_t object_sounds_ = 0;
    struct SeenFrame {
        std::string ani;
        int frame = -1, pass = 0;
    };
    std::map<int, SeenFrame> object_frames_;        // Objekt -> ANI und zuletzt gesehenes Bild
    std::map<std::string, int64_t> sound_started_;  // sounds with a minimum interval -> level time of the last start
};

}  // namespace gruntz
