#include "flow/session.h"

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <sstream>
#include <stdexcept>

#include "assets/custom_levels.h"
#include "assets/rez_archive.h"
#include "audio/sound_table.h"
#include "core/file.h"
#include "core/log.h"
#include "core/player_files.h"
#include "flow/autopilot.h"
#include "flow/keys.h"
#include "flow/net_game.h"
#include "flow/save_game.h"
#include "flow/typed_text.h"
#include "gfx/surface.h"
#include "scene/sprite_cache.h"

namespace gruntz {

std::string find_level_path(const GameData& data, const std::string& level) {
    const bool numeric = !level.empty() && level.find_first_not_of("0123456789") == std::string::npos;
    if (!numeric) {
        std::string p = normalize_rez_path(level);
        if (p.size() < 4 || p.compare(p.size() - 4, 4, ".WWD") != 0) p += ".WWD";
        // Battlez-Karten haben Leerzeichen im Namen; auf der Kommandozeile geht auch "_" (-level
        // GAME/BATTLEZ/RUMBLE_IN_THE_ROCKZ).
        if (!data.find(p)) {
            std::string alt = p;
            std::replace(alt.begin(), alt.end(), '_', ' ');
            if (data.find(alt)) return alt;
            // For -host: a map of the Custom folder, "CUSTOM/<file name>".
            for (const std::string& map : {p, alt}) {
                const std::string own = find_custom_map(path_join(data.folder(), "Custom"), map);
                if (!own.empty()) return kCustomMapPrefix + own;
            }
        }
        return p;
    }
    const std::string name = "LEVEL" + level + ".WWD";
    for (int area = 1; area <= 8; ++area) {
        const std::string p = "AREA" + std::to_string(area) + "/WORLDZ/" + name;
        if (data.find(p)) return p;
    }
    throw std::runtime_error("Level nicht gefunden: " + name);
}

Session::Session(const GameData& data, int width, int height, SoundSink* sink)
    : data_(data),
      original_data_(data.without_mods()),
      width_(width),
      height_(height),
      sink_(sink),
      sprites_(data),
      frontend_(data, sprites_),
      chat_(original_data_) {
    // Eigene Level wie im Original unter <Spielordner>/Custom (neben GRUNTZ.REZ).
    const std::string game_dir = data_.folder();
    frontend_.set_custom_dir(path_join(game_dir, "Custom"));
    menu_.load_font(game_dir);
    std::vector<TeleportLevel> levels = teleport_levels(data_);
    for (TeleportLevel& l : levels)
        if (l.path.find("/WORLDZ/") != std::string::npos) l.title = frontend_.level_name(l.path);
    menu_.set_levels(std::move(levels));
    // Spielordner, sonst neben der Exe: dorthin kopiert das Setup die Filme von der CD (der Spielordner kann
    // schreibgeschützt unter Program Files liegen).
    movie_file_ = find_movie_file(game_dir);
    if (movie_file_.empty()) movie_file_ = find_movie_file(program_directory());
    log_line("Filme: %s", movie_file_.empty() ? ("keine unter " + game_dir + "/MOVIEZ").c_str() : movie_file_.c_str());
    frontend_.set_movies_available(!movie_file_.empty());
    perf_.set_allowed(false);
}

bool Session::play_movies(const std::vector<std::string>& names) {
    if (movie_file_.empty()) return false;
    movie_queue_ = names;
    return next_movie();
}

bool Session::next_movie() {
    movie_.reset();
    while (!movie_queue_.empty()) {
        const std::string name = movie_queue_.front();
        movie_queue_.erase(movie_queue_.begin());
        try {
            if (sink_) sink_->music("", "");
            music_.clear();
            movie_ = std::make_unique<MoviePlay>(movie_file_, movie_index(name), sink_);
            movie_skip_armed_ = false;
            return true;
        } catch (const std::exception& ex) {
            log_line("Film %s nicht spielbar: %s", name.c_str(), ex.what());
        }
    }
    return false;
}

void Session::set_options_file(const std::string& path, const std::string& seed) {
    options_path_ = path;
    options_seed_ = seed;
    GameOptions o = frontend_.options();
    read_game_options(read_path(path, seed), o);
    frontend_.set_options(o);
    if (!name_from_switch_ && !o.player_name.empty()) frontend_.set_net_name(net::clean_name(o.player_name, "Player"));
    apply_options();
}

void Session::set_save_file(const std::string& path, const std::string& seed) {
    save_path_ = path;
    save_seed_ = seed;
    frontend_.set_can_load(file_exists(read_path(path, seed)));
}

SaveGame Session::level_state() const {
    SaveGame s = level_->save_state();
    s.mod_names = mods_.label();
    return s;
}

bool Session::save_game() {
    if (!level_ || level_->networked() || save_path_.empty()) return false;
    const bool ok = write_save_game(save_path_, level_state());
    log_line(ok ? "Spielstand gespeichert: %s" : "Spielstand nicht schreibbar: %s", save_path_.c_str());
    if (ok) frontend_.set_can_load(true);
    return ok;
}

bool Session::load_game() {
    return !save_path_.empty() && load_game_from(read_path(save_path_, save_seed_));
}

bool Session::load_game_from(const std::string& path) {
    if (match_) return false;  // im Netzspiel wird nicht geladen
    SaveGame s;
    if (!read_save_game(path, s)) {
        log_line("Saved game not loaded: %s is missing or broken", path.c_str());
        return false;
    }
    if (s.mods != diff_fingerprint(mods_.level_diff(s.level_path))) {
        log_line("Saved game not loaded: %s was played with other mods", s.level_path.c_str());
        return false;
    }
    jumped_ = false;
    enter_level(s.level_path, s.easy ? 1 : 0, s.battle);
    if (!level_) return false;
    level_->restore_from(s);
    if (s.mod_names != mods_.label()) {
        log_line("Saved with mods \"%s\", now \"%s\"", s.mod_names.c_str(), mods_.label().c_str());
        level_->set_notice("This game was saved with other mods.", 5000);
    }
    set_paused(false);
    return true;
}

void Session::set_paused(bool on) {
    paused_ = on;
    if (level_) level_->set_paused(on);
}

void Session::open_over_level(bool help) {
    frontend_.open_over_level(help);
    input_armed_ = false;
}

FrontendResult Session::step_frontend(int ms, const SessionInput& in) {
    FrontendInput fi;
    fi.mouse_x = in.pointer.x;
    fi.mouse_y = in.pointer.y;
    fi.mouse_left = in.pointer.left;
    fi.mouse_right = in.pointer.right;
    fi.escape = in.escape;
    fi.key = !in.keys.empty();
    for (const int k : in.keys) {
        fi.up |= k == key::Up;
        fi.down |= k == key::Down;
        fi.enter |= k == key::Enter;
        fi.backspace |= k == key::Back;
    }
    fi.typed = typed_text(in.keys, in.pointer.shift);
    const FrontendResult r = frontend_.update(ms, fi);
    for (const std::string& s : frontend_.take_sounds()) play_sound(s);
    if (frontend_.take_options_changed()) {
        apply_options();
        save_options();
    }
    return r;
}

// Strg+M / Strg+S / Strg+V (Hilfe "Hot Keyz"): Musik, Geräusche bzw. Stimmen an und aus; der alte Wert kommt beim
// nächsten Druck zurück.
void Session::toggle_sound(const std::string& what) {
    GameOptions o = frontend_.options();
    const bool music = what == "music", voice = what == "voice";
    int& v = music ? o.music : voice ? o.voice : o.sound;
    int& saved = music ? saved_music_ : voice ? saved_voice_ : saved_sound_;
    if (v > 0) {
        saved = v;
        v = 0;
    } else {
        v = saved > 0 ? saved : GameOptions::kVolumeMax;
    }
    keep_options(o);
}

void Session::keep_options(const GameOptions& o) {
    frontend_.set_options(o);
    apply_options();
    save_options();
}

void Session::save_options() {
    if (!options_path_.empty() && !write_game_options(options_path_, frontend_.options(), options_seed_))
        log_line("Settings not writable: %s", options_path_.c_str());
}

SessionInput Session::take_performance_key(SessionInput in) {
    const auto used =
        std::remove_if(in.keys.begin(), in.keys.end(), [this, &in](int k) { return perf_.key(k, in.ctrl); });
    if (used == in.keys.end()) return in;
    in.keys.erase(used, in.keys.end());
    GameOptions o = frontend_.options();
    o.performance_display = perf_.level();
    keep_options(o);
    menu_.reload(o);
    return in;
}

void Session::apply_options() {
    const GameOptions& o = frontend_.options();
    perf_.set_level(o.performance_display);
    perf_.set_corner(o.performance_corner);
    if (sink_) {
        sink_->set_levels(o.sound_volume(), o.music_volume());
        sink_->set_voice_level(o.voice_volume());
    }
    if (level_) level_->set_scroll_speed(o.scroll_speed());
}

void Session::record() {
    if (level_ && !level_->networked() && !record_path_.empty() && !write_save_game(record_path_, level_state()))
        log_line("Aufnahme nicht schreibbar: %s", record_path_.c_str());
}

bool Session::script_action(const ScriptStep& step) {
    if (!level_ || level_->networked()) return false;  // Entwicklerhilfen würden die Stände auseinanderlaufen lassen
    if (step.kind == ScriptStep::Kind::Teleport) return teleport_first_grunt(*level_, TilePos{step.v[0], step.v[1]});
    const int32_t id = first_own_grunt(level_->game());
    return id && level_->game().give_tool(id, step.text);
}

Session::~Session() {
    record();
    close_match();
    level_.reset();
    if (sink_) sink_->stop_all();
}

void Session::set_size(int width, int height) {
    width_ = width;
    height_ = height;
    if (level_) level_->set_view_size(width, height);
}

bool Session::jump_to(const std::string& target) {
    return frontend_.jump_to(target);
}

void Session::start_level(const std::string& level_path) {
    close_match();
    jumped_ = false;
    enter_level(level_path);
}

// The teleporter of the in-game menu: from the main menu or a level into any level, as it starts.
void Session::teleport(const std::string& level_path) {
    log_line("Teleport to %s", level_path.c_str());
    frontend_.show_menu();  // closes Optionz or Help over the level
    start_level(level_path);
    jumped_ = true;
}

bool Session::restart_level() {
    if (!level_ || level_->networked()) return false;
    const std::string path = level_->path();
    log_line("Level %s neu", level_label(data_, path).c_str());
    if (sink_) sink_->stop_all();
    level_.reset();
    music_.clear();
    enter_level(path);
    return true;
}

bool Session::restart_from_checkpoint() {
    if (!level_ || level_->networked() || !level_->restore_checkpoint()) return false;
    set_paused(false);
    end_timer_ms_ = -1;
    return true;
}

void Session::set_progress_file(const std::string& path, const std::string& seed) {
    progress_path_ = path;
    int unlocked = 1;
    for (int& w : warp_) w = 0;
    for (std::optional<BootyCounts>& s : stats_) s.reset();
    completed_ = false;
    std::istringstream in = text_stream(read_path(path, seed));
    std::string line;
    while (std::getline(in, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.pop_back();
        const int value = std::atoi(line.c_str() + eq + 1);
        if (key == "unlocked") unlocked = value;
        if (key == "completed") completed_ = value != 0;
        if (key.compare(0, 4, "warp") == 0) {
            const int n = std::atoi(key.c_str() + 4);
            if (n >= 1 && n <= Frontend::kLevelCount) warp_[n - 1] = value & 15;
        }
        if (key.compare(0, 5, "stats") == 0) {
            const int n = std::atoi(key.c_str() + 5);
            if (n >= 1 && n <= Frontend::kLevelCount) stats_[n - 1] = BootyCounts::from_text(line.substr(eq + 1));
        }
    }
    frontend_.set_unlocked(unlocked);
    frontend_.set_final_unlocked(completed_);
}

int Session::quest_level(const std::string& path) const {
    const std::string p = normalize_rez_path(path);
    const size_t at = p.rfind("/LEVEL");
    if (at == std::string::npos || !data_.find(p)) return 0;
    const int n = std::atoi(p.c_str() + at + 6);
    return n >= 1 && n <= Frontend::kLevelCount ? n : 0;
}

std::string Session::warp_letters(int area) const {
    if (area < 1 || area > 8) return std::string();
    int bits = 0;
    for (int s = 0; s < 4; ++s) bits |= warp_[(area - 1) * 4 + s];
    std::string out;
    for (int i = 0; i < 4; ++i)
        if (bits & (1 << i)) out += "WARP"[i];
    return out;
}

std::optional<BootyCounts> Session::area_statistics(int area) const {
    if (area < 1 || area > 8 || !stats_[area * 4 - 1]) return std::nullopt;
    BootyCounts sum;
    for (int stage = 0; stage < 4; ++stage)
        if (const std::optional<BootyCounts>& s = stats_[(area - 1) * 4 + stage]) sum += *s;
    return sum;
}

// Sieg: nächstes Level freischalten, WARP-Buchstaben merken, progress.ini schreiben.
void Session::level_completed() {
    if (jumped_) return;
    const std::string path = level_->path();
    frontend_.level_won(path);
    const int n = quest_level(path);
    if (!n) return;
    if (n == Frontend::kLevelCount) {
        completed_ = true;
        frontend_.set_final_unlocked(true);
    }
    for (const char c : level_->game().secret_letters())
        for (int i = 0; i < 4; ++i)
            if (c == "WARP"[i]) warp_[n - 1] |= 1 << i;
    stats_[n - 1] = level_->booty();
    if (progress_path_.empty()) return;
    std::ostringstream out;
    out << "unlocked = " << frontend_.unlocked() << "\n";
    for (int i = 0; i < Frontend::kLevelCount; ++i)
        if (warp_[i]) out << "warp" << i + 1 << " = " << warp_[i] << "\n";
    for (int i = 0; i < Frontend::kLevelCount; ++i)
        if (const std::optional<BootyCounts>& s = stats_[i]) out << "stats" << i + 1 << " = " << s->to_text() << "\n";
    if (completed_) out << "completed = 1\n";
    write_text_file(progress_path_, out.str());
    log_line("Spielstand: Level 1 bis %d frei (%s)", frontend_.unlocked(), progress_path_.c_str());
}

namespace {
Game::BattleSetup battle_setup(const GameOptions& opt) {
    Game::BattleSetup setup;
    for (int i = 0; i < 3; ++i) {
        setup.active[i + 1] = opt.battle_opponent[i] > 0;
        setup.difficulty[i + 1] = opt.battle_opponent[i] > 0 ? opt.battle_opponent[i] - 1 : 1;
    }
    for (int& m : setup.max_gruntz) m = opt.battle_max_gruntz;
    return setup;
}
}  // namespace

void Session::enter_level(const std::string& level_path, int easy, const std::optional<Game::BattleSetup>& battle) {
    try {
        level_.reset();
        if (sink_) sink_->stop_all();
        music_.clear();
        const GameOptions& opt = frontend_.options();
        // Battlez Setup (Karte 3406): Gegner und MaxGruntz aus den Optionen, beim Laden aus dem Spielstand.
        const Game::BattleSetup setup = battle ? *battle : battle_setup(opt);
        level_ = std::make_unique<LevelPlay>(data_, level_path, width_, height_, sink_, side_bar_, &setup, 0,
                                             easy < 0 ? opt.easy_mode : easy != 0, mods_.level_diff(level_path));
        level_->set_scroll_speed(frontend_.options().scroll_speed());
        level_->set_hook(hook_);
        if (bar_left_) level_->set_bar_pos(SideBar::Pos::Left);
        ++levels_started_;
    } catch (const std::exception& ex) {
        // Kaputtes oder fehlendes Level: zurück ins Menü statt Abbruch.
        log_line("Level %s nicht ladbar: %s", level_label(data_, level_path).c_str(), ex.what());
        level_.reset();
        frontend_.show_menu();
    }
    input_armed_ = false;
    escape_was_down_ = false;
    paused_ = false;
    // Eine Taste, die den Ladebildschirm geschlossen hat und noch gedrückt ist, löst im Level nichts aus.
    pause_was_down_ = restart_was_down_ = checkpoint_was_down_ = true;
    end_timer_ms_ = -1;
}

void Session::leave_level(bool booty) {
    if (!level_) return;
    paused_ = false;
    const bool net = level_->networked();
    if (level_->state() == GameState::Won) level_completed();
    // Nach dem letzten Level das Finale (danach der Bootybildschirm; Reihenfolge vermutet).
    const bool final_level = level_->state() == GameState::Won && level_->path() == "AREA8/WORLDZ/LEVEL32.WWD";
    if (booty) {
        last_booty_ = level_->booty();
        if (const int n = quest_level(level_->path())) {
            last_booty_.stage = (n - 1) % 4 + 1;
            last_booty_.warp_letters = warp_letters((n - 1) / 4 + 1);
            if (last_booty_.won && !jumped_) last_booty_.world = area_statistics((n - 1) / 4 + 1);
        }
        last_booty_.net = net;
        log_line("Level %s beendet (%s): %d ms, Münzen %d von %d, Geheimnisse %d von %d, %d Tode",
                 level_label(data_, level_->path()).c_str(),
                 level_->state() == GameState::Won ? "geschafft" : "verloren", last_booty_.time_ms, last_booty_.coins,
                 last_booty_.coins_total, last_booty_.secrets, last_booty_.secrets_total, last_booty_.deaths);
        frontend_.show_booty(last_booty_);
    } else {
        log_line("Level %s verlassen", level_label(data_, level_->path()).c_str());
        if (net)
            frontend_.show_multiplayer(std::string());
        else
            frontend_.show_menu();
    }
    if (net && booty) {
        end_report();
        // Die Verbindung bleibt bis zum Verlassen der Statistik (update_net).
        net_finished_ = true;
        net_sim_.reset();
        level_->set_ticker(nullptr);
    } else if (net) {
        close_match();
    }
    level_.reset();
    if (sink_) sink_->stop_all();
    music_.clear();
    input_armed_ = false;
    if (final_level) play_movies({"FINAL"});
}

int Session::screen_id() const {
    if (level_ || movie_) return -1;
    const int state = int(frontend_.state());
    if (frontend_.state() != Frontend::State::Menu) return state * 1000;
    return state * 1000 + int(frontend_.page()) * 10 +
           (frontend_.page() == Frontend::Page::Area ? frontend_.area() : 0);
}

void Session::update_music() {
    const std::string m = frontend_.music();
    if (m == music_) return;
    music_ = m;
    if (sink_) sink_->music("", m);
}

void Session::play_sound(const std::string& path) {
    if (sink_) sink_->play(path, 1.0f, 0.0f, false);
}

// The internal menu: while it is open, the game stands (in a network game it goes on, as with Optionz). true: this
// step belongs to the menu.
bool Session::update_internal_menu(int ms, const SessionInput& in) {
    GameOptions o = frontend_.options();
    const InternalMenu::Result m = menu_.update(in.keys, {in.pointer, menu_area()}, o);
    if (m.options_changed) keep_options(o);
    if (menu_was_open_ && !m.open) input_armed_ = false;  // Esc or the click that closed the menu does not go on
    menu_was_open_ = m.open;
    if (m.display_changed) display_dirty_ = true;
    update_menu_actions(m);
    if (m.open) {
        // A key still down when the menu closes (F9 as menu key) must be released before the level sees it.
        pause_was_down_ = restart_was_down_ = checkpoint_was_down_ = true;
        if (level_) net_idle(ms);
        return true;
    }
    // Just loaded or jumped: this step belongs to the loading.
    return (m.action == InternalMenu::Action::Load || m.action == InternalMenu::Action::Teleport) && level_;
}

void Session::update_movie(int ms, const SessionInput& in) {
    // A click or Esc skips (only after releasing the key that started the movie).
    const bool down = in.pointer.left || in.pointer.right || in.escape;
    if (!down) movie_skip_armed_ = true;
    const bool skip = movie_skip_armed_ && down;
    if (skip || !movie_->update(ms)) {
        if (!next_movie()) {
            input_armed_ = false;  // the key that skipped does nothing in the menu
            update_music();
        }
    }
}

// The quit question is open: only Yes and No; Esc counts as No (assumed).
void Session::step_quit_dialog(int ms, const SessionInput& in, bool esc_press) {
    const LevelPlay::Answer a = level_->quit_dialog_input(in.pointer);
    if (a == LevelPlay::Answer::Yes) {
        leave_level(false);
        return;
    }
    if (a == LevelPlay::Answer::No || esc_press) {
        level_->close_quit_dialog();
        input_armed_ = false;
    }
    net_idle(ms);
}

// true: the level is left or covered, nothing more happens in this step.
bool Session::take_bar_action(int ms, SideBar::Action bar, bool net) {
    if (bar == SideBar::Action::Quit) {
        // Whether the original asks here too is not checked.
        leave_level(false);
        return true;
    }
    if (bar == SideBar::Action::Options || bar == SideBar::Action::Help) {
        open_over_level(bar == SideBar::Action::Help);
        net_idle(ms);
        return true;
    }
    // A network game has neither pause nor saving, loading or restarting.
    if (bar == SideBar::Action::Save) save_game();
    if (bar == SideBar::Action::Load && load_game()) return true;
    if (bar == SideBar::Action::Destruct && !paused_ && !net && level_->game().command_destruct()) log_line("Destruct");
    return false;
}

static LevelInput level_input(const SessionInput& in) {
    LevelInput li;
    li.pointer = in.pointer;
    li.scroll_left = in.scroll_left;
    li.scroll_right = in.scroll_right;
    li.scroll_up = in.scroll_up;
    li.scroll_down = in.scroll_down;
    li.edge_scroll = in.edge_scroll;
    li.tool_key = in.tool_key;
    li.toy_key = in.toy_key;
    li.keys = in.keys;
    li.ctrl = in.ctrl;
    return li;
}

// Keys of the level for the session. true: a game was loaded.
bool Session::take_level_requests(bool net) {
    for (const std::string& r : level_->take_requests()) {
        if (r == "save")
            save_game();
        else if (r == "load" && net)
            continue;
        else if (r == "load" && load_game())
            return true;
        else if (r == "music" || r == "sfx" || r == "voice")
            toggle_sound(r);
        else if (r == "help")
            open_over_level(true);
        else
            log_line("Taste: %s (nicht umgesetzt)", r.c_str());
    }
    return false;
}

// true: the secret level has been entered.
bool Session::enter_secret_level(bool net) {
    const std::string secret = level_->take_secret_level();
    if (secret.empty() || net) return false;
    if (data_.find(secret)) {
        log_line("Geheimlevel %s", secret.c_str());
        enter_level(secret);
        return true;
    }
    log_line("Geheimlevel %s liegt nicht im Archiv", secret.c_str());
    return false;
}

void Session::update_level(int ms, const SessionInput& eff) {
    const bool net = level_->networked();
    if (frontend_.over_level()) {
        // Optionz or help over the level: the game stands until the page is closed (in a network game it goes on).
        step_frontend(ms, eff);
        if (!frontend_.over_level()) input_armed_ = false;
        net_idle(ms);
        return;
    }
    if (level_->lost_dialog()) {
        step_lost_dialog(eff);
        return;
    }
    const bool esc_press = eff.escape && !escape_was_down_;
    escape_was_down_ = eff.escape;
    if (level_->quit_dialog()) {
        step_quit_dialog(ms, eff, esc_press);
        return;
    }
    // Esc closes a help text, Action Optionz or an armed tool first.
    if (esc_press && !level_->close_overlay()) {
        level_->open_quit_dialog(eff.pointer);
        log_line("Esc: Rückfrage zum Verlassen");
        net_idle(ms);
        return;
    }
    const SideBar::Action bar = level_->bar_input(eff.pointer, ms);
    // The side of the bar holds for the next level too (the original remembers it, "StatusBar Position").
    if (level_->side_bar()) bar_left_ = level_->side_bar()->pos() == SideBar::Pos::Left;
    if (take_bar_action(ms, bar, net)) return;
    const bool pause_press = eff.pause && !pause_was_down_;
    pause_was_down_ = eff.pause;
    if (!net && (pause_press || bar == SideBar::Action::Pause)) {
        set_paused(!paused_);
        log_line(paused_ ? "Pause" : "weiter");
    }
    if (take_restart_keys(eff)) return;
    if (paused_) return;  // game, camera and sound stand still; the same picture is drawn on
    level_->update(ms, level_input(eff));
    if (level_->side_bar()) bar_left_ = level_->side_bar()->pos() == SideBar::Pos::Left;  // also after [ and ]
    if (take_level_requests(net) || enter_secret_level(net)) return;
    check_level_end(ms);
}

void Session::update(int ms, const SessionInput& input) {
    if (quit_) return;
    const SessionInput in = take_performance_key(input);
    if (match_) update_net(ms);
    report_.update(ms);
    update_online(ms);
    if (!movie_ && pending_level_.empty() && update_internal_menu(ms, in)) return;
    // After a change between level and menu, keys count only after they were released (no clicking through, Esc in
    // the level does not go back a menu page at once).
    if (!input_armed_ && !in.pointer.left && !in.pointer.right && !in.escape) input_armed_ = true;
    SessionInput eff = in;
    // The menu key belongs to the menu: it must not also save, load or continue the loading screen.
    const int menu_key = key::kFKeyBase + frontend_.options().menu_key;
    eff.keys.erase(std::remove(eff.keys.begin(), eff.keys.end(), menu_key), eff.keys.end());
    if (!input_armed_) {
        eff.pointer.left = eff.pointer.right = false;
        eff.escape = false;
    }

    if (movie_) {
        update_movie(ms, in);
        return;
    }
    if (!pending_level_.empty()) {
        // The loading screen is drawn, now load (blocks for the time of loading).
        const std::string path = pending_level_;
        pending_level_.clear();
        jumped_ = false;
        enter_level(path);
        return;
    }
    eff = take_chat_input(eff);
    if (level_) {
        update_level(ms, eff);
        return;
    }

    const FrontendResult r = step_frontend(ms, eff);
    net_action(r);
    if (r.action == FrontendResult::Action::Quit) quit_ = true;
    if (r.action == FrontendResult::Action::PlayMovie) play_movies({r.level_path});
    if (r.action == FrontendResult::Action::LoadGame) {
        log_line("Menü: Spielstand laden");
        load_game();
    }
    if (r.action == FrontendResult::Action::StartLevel) {
        log_line("Menü: Level %s", level_label(data_, r.level_path).c_str());
        pending_level_ = r.level_path;
    }
    update_music();
}

void Session::check_level_end(int ms) {
    if (!level_) return;
    if (level_->state() == GameState::Won) {
        leave_level(true);
    } else if (level_->state() == GameState::Lost) {
        if (end_timer_ms_ < 0) end_timer_ms_ = 0;
        end_timer_ms_ += ms;
        if (end_timer_ms_ < int(level_->game().lost_dialog_delay())) return;
        if (level_->networked())
            leave_level(true);
        else
            level_->open_lost_dialog();
    }
}

bool Session::take_restart_keys(const SessionInput& in) {
    const bool restart_press = in.restart && !restart_was_down_,
               checkpoint_press = in.checkpoint && !checkpoint_was_down_;
    restart_was_down_ = in.restart;
    checkpoint_was_down_ = in.checkpoint;
    return (restart_press && restart_level()) || (checkpoint_press && restart_from_checkpoint());
}

// The game stands still behind the dialog. Esc does nothing, as in the original.
void Session::step_lost_dialog(const SessionInput& in) {
    escape_was_down_ = in.escape;
    if (!take_restart_keys(in)) {
        const LostDialog::Choice choice = level_->lost_dialog_input(in.pointer, in.keys);
        if (choice == LostDialog::Choice::None) return;
        if (choice == LostDialog::Choice::Replay)
            restart_level();
        else
            leave_level(choice == LostDialog::Choice::Statz);
    }
    play_sound(sound::kTabHighlight);  // last, because leaving a level stops all sounds
}

void Session::net_idle(int ms) {
    if (!level_ || !level_->networked()) return;
    level_->idle_step(ms);
    check_level_end(ms);
}

void Session::update_menu_actions(const InternalMenu::Result& m) {
    if (m.action == InternalMenu::Action::Save)
        save_game();
    else if (m.action == InternalMenu::Action::Load)
        load_game();
    else if (m.action == InternalMenu::Action::Teleport)
        teleport(m.level);
}

void Session::draw(Surface& target) {
    draw_scene(target);
    menu_.draw(target, menu_area());
}

re::menu::Rect Session::menu_area() const {
    if (!movie_ && level_ && pending_level_.empty() && !frontend_.over_level())
        return {level_->play_x(), 0, level_->play_w(), height_};
    return {0, 0, width_, height_};
}

void Session::draw_scene(Surface& target) {
    if (movie_) {
        movie_->draw(target);
        return;
    }
    if (level_ && pending_level_.empty() && !frontend_.over_level()) {
        level_->draw(target);
        return;
    }
    target.clear(rgb(0, 0, 0));
    frontend_.draw(target);
    if (blur_borders_)
        target.fill_backdrop((width_ - kFrontendW) / 2, (height_ - kFrontendH) / 2, kFrontendW, kFrontendH);
    if (const std::optional<ChatArea> area = chat_area()) chat_.draw(target, *area);  // in the lobby
}

bool Session::locate(const ScriptStep& step, int& x, int& y) {
    switch (step.kind) {
        case ScriptStep::Kind::Button:
            // Im Level: Knöpfe und Reiter der Seitenleiste ("PAUSE", "QUIT", "TAB:GAMETAB").
            if (level_ && !frontend_.over_level()) {
                if (level_->lost_dialog()) return level_->lost_dialog_button(step.text, x, y);
                if (level_->quit_dialog()) return level_->quit_dialog_button(step.text, x, y);
                return level_->side_bar() && level_->side_bar()->button_center(step.text, level_->bar_x(), x, y);
            }
            // Knöpfe liegen in 640x480, das Frontend zeichnet diese Fläche mittig und rechnet den Versatz selbst ein.
            return frontend_.button_center(step.text, x, y);
        case ScriptStep::Kind::Grunt:
            return level_ && level_->own_grunt_screen(step.v[0], x, y);
        case ScriptStep::Kind::Tile:
        case ScriptStep::Kind::RightTile:
            if (!level_) return false;
            level_->tile_screen(step.v[0], step.v[1], x, y);
            return true;
        default:
            return false;
    }
}

}  // namespace gruntz
