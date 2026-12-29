#include "flow/level_play.h"

#include "flow/keys.h"
#include "flow/minimap_colors.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "assets/exe_minimap.h"
#include "assets/exe_strings.h"
#include "assets/rez_archive.h"
#include "audio/sound_table.h"
#include "core/file.h"
#include "core/log.h"
#include "game/items.h"
#include "gfx/surface.h"

namespace gruntz {

namespace {
// Bildrand zum Scrollen 8 Pixel (vermutet); die Geschwindigkeit kommt aus den Optionen (vorgegeben 400 Pixel je
// Sekunde).
constexpr int kEdge = 8;
// Zielmarke beim Befehl (Dizgruntled game/CommandController.ts): ANI und Lichtbilder.
const char kTargetAni[] = "GAME/ANIZ/TARGETCURSOR";
const char kTargetImages[] = "GAME/IMAGEZ/LIGHTING/TARGETCURSOR";
// Stimmen der eigenen Grunts sind Rückmeldung auf Befehle: nie leiser als die Hälfte (eigene Festlegung).
constexpr float kVoiceMinVolume = 0.5f;
// Hilfetext erscheint so lange nach dem Aufheben (Dizgruntled PickupController HELP_DELAY, wie kHelpDelay in game.cpp).
constexpr int64_t kHelpDelayMs = 1160;
// Bildwechsel des Mauszeigers und Zeit für den Doppelklick auf einen Erschaffungspunkt (beides vermutet; 500 ms ist
// die Vorgabe von Windows).
constexpr int64_t kCursorFrameMs = 100, kDoubleClickMs = 500;
// Grunt-Kamera (Karte 3512): GAME/IMAGEZ/CAMERASPRITE unten rechts im Spielfeld (FUN_00478830), und der Ton beim
// Öffnen und Schließen eines Side Tabs.
const char kCameraSprite[] = "GAME/IMAGEZ/CAMERASPRITE";
constexpr int kCameraRightBar = 200, kCameraEdge = 40;
const char kSideTabSound[] = "GAME/SOUNDZ/STATZTABTOGGLE.WAV";

std::string last_component(const std::string& path) {
    const size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

WwdLevel load_modded_level(const GameData& data, const std::string& path, const LevelDiff& mods) {
    WwdLevel original = load_level(data, path);
    if (mods.empty()) return original;
    if (mods.original != level_checksum(original))
        log_line("Mods: %s differs from the level the changes were made for", path.c_str());
    PatchedLevel patched = apply_diff(original, mods);
    log_line("Mods: %zu tiles and %zu objects of %s changed, %zu changes do not fit", mods.tiles.size(),
             mods.objects.size(), path.c_str(), patched.skipped);
    return std::move(patched.level);
}

constexpr int kPassStartMs = 100;  // longer than one step of the game, shorter than any pass with a sound
}  // namespace

void sound_position(int x, int y, int cam_x, int cam_y, int view_w, int view_h, float& volume, float& pan) {
    const int sx = x - cam_x, sy = y - cam_y;
    const float fade_x = (std::max)(1.0f, float(view_w) * 0.5f), fade_y = (std::max)(1.0f, float(view_h) * 0.5f);
    float out_x = 0, out_y = 0;
    if (sx < 0)
        out_x = float(-sx);
    else if (sx >= view_w)
        out_x = float(sx - view_w + 1);
    if (sy < 0)
        out_y = float(-sy);
    else if (sy >= view_h)
        out_y = float(sy - view_h + 1);
    volume = (std::max)(0.0f, 1.0f - (std::max)(out_x / fade_x, out_y / fade_y));
    const float half = (std::max)(1.0f, float(view_w) * 0.5f);
    pan = (std::max)(-0.7f, (std::min)(0.7f, (float(sx) - half) / half * 0.7f));
}

float ambient_rect_volume(float base, const WwdRect& rect, int mid_x, int mid_y) {
    if (rect.right <= rect.left || rect.bottom <= rect.top) return (std::min)(1.0f, base);
    const float x = float(mid_x - rect.left) / float(rect.right - rect.left);
    const float y = float(mid_y - rect.top) / float(rect.bottom - rect.top);
    const float dx = (std::max)(0.0f, x > 0.5f ? 1.0f - x : x) * 2.0f;
    const float dy = (std::max)(0.0f, y > 0.5f ? 1.0f - y : y) * 2.0f;
    const float offset = std::sqrt((std::min)(dx, dy)) + (base > 1.0f ? base - 1.0f : 0.0f);
    return (std::min)(1.0f, base * offset);
}

LevelPlay::LevelPlay(const GameData& data, const std::string& level_path, int view_w, int view_h, SoundSink* sink,
                     bool side_bar, const Game::BattleSetup* battle, int local_team, bool easy, const LevelDiff& mods)
    : data_(data),
      path_(level_path),
      level_(load_modded_level(data, level_path, mods)),
      mods_(diff_fingerprint(mods)),
      sprites_(data),
      sink_(sink),
      view_w_(view_w),
      view_h_(view_h) {
    view_ = std::make_unique<LevelView>(sprites_, level_);
    if (side_bar) {
        bar_ = std::make_unique<SideBar>(sprites_);
        bar_->set_view(view_w, view_h);
    }

    // Nummer des Questz-Levels aus dem Archivpfad ("AREAn/WORLDZ/LEVELk.WWD"), für das Warpstein-Teil.
    const size_t number_at = path_.rfind("LEVEL");
    const bool quest = data.find(level_path) && number_at != std::string::npos;
    game_.set_easy(easy);
    game_.load(data, level_, quest ? std::atoi(path_.c_str() + number_at + 5) : 0, Game::kLoadingLeadMs);
    game_.set_local_team(local_team);
    if (game_.is_battle())
        game_.start_battle(
            battle ? *battle : Game::BattleSetup{});  // Karte 3406: ohne Angabe Mensch gegen drei Computer (normal)
    if (bar_) {
        bar_->set_view_team(game_.local_team());
        bar_->sync(game_);  // Zeilen der Statz-Seite mit den Gruntz des Levelstarts
    }
    area_ = game_.rules().area();
    totals_ = count_level_totals(level_);
    set_camera(level_.start_x - play_w() / 2, level_.start_y - view_h / 2);
    if (game_.is_battle()) {
        // Battlez-Karten haben keinen Startpunkt: die Kamera beginnt bei den eigenen Gruntz.
        for (const GruntInfo& g : game_.grunts())
            if (g.team == game_.local_team()) {
                set_camera(g.tile.x * Game::kTileSize - play_w() / 2, g.tile.y * Game::kTileSize - view_h / 2);
                break;
            }
    }
    log_line("Level %s: \"%s\", Gebiet %d, %zu Grunts, %d Münzen, %d Geheimbuchstaben, %zu Objekte animiert",
             level_path.c_str(), level_.name.c_str(), area_, game_.grunts().size(), totals_.coins, totals_.letters,
             view_->animated_objects());

    // Forts: Heimatfort (H) und Tab; in Battlez zuerst das eigene, sonst in Levelreihenfolge.
    for (int pass = 0; pass < 2; ++pass)
        for (const WwdObject& o : level_.main_plane().objects)
            if (o.logic == "ExitTrigger" && ((o.smarts == game_.local_team()) == (pass == 0)))
                forts_.push_back(tile_at(o.x, o.y));
    if (sink_) {
        // Levelmusik: Intro einmal, dann Thema (audio/sound_table.h, Dizgruntled Game.ts getMap).
        // Eigene Level haben keinen Archivpfad: Musik der ersten Stufe ihres Gebiets (eigene Wahl).
        LevelMusic m = level_music_for_path(level_path);
        if (m.theme.empty()) m = level_music(area_, (area_ - 1) * 4 + 1);
        sink_->music(m.intro, m.theme);
        level_intro_ = m.intro;
        level_theme_ = m.theme;
    }
    // Ambient-Geräusche (GlobalAmbientSound): Dizgruntled logic/buildLogic.ts, controllers/SoundController.ts,
    // views/SoundView.ts. move_rect.left/top = Spielzeit min/max, right/bottom = Pause min/max; Pause 0 =
    // Dauerschleife.
    for (const WwdObject& o : level_.main_plane().objects) {
        if (o.logic != "GlobalAmbientSound") continue;
        Ambient a;
        a.path = ambient_sound_path(area_, o.sound);
        if (a.path.empty()) continue;
        a.volume = ambient_volume(o.damage);
        a.rect = WwdRect{o.min_x, o.min_y, o.max_x, o.max_y};
        a.play_min = o.move_rect.left;
        a.play_max = o.move_rect.top;
        a.pause_min = o.move_rect.right;
        a.pause_max = o.move_rect.bottom;
        a.loop = a.pause_min == 0;
        a.paused = !a.loop;
        ambient_.push_back(a);
    }
    start_ambient();
    update_poses();
    scroll_back();  // erstes Bild: Startlage der Ebene "Back"
}

// Eine Dauerschleife mit Rechteck fordert das Original nur an, solange die Mitte des Spielfelds darin liegt (rechter
// und unterer Rand ausgeschlossen), und stoppt sie beim Verlassen; ohne Rechteck läuft sie immer. Gemessen an den
// Tonanforderungen des laufenden Originals (docs/original-vergleich.md, Karte 3521).
void LevelPlay::update_ambient_loop(Ambient& a, int mid_x, int mid_y) {
    const WwdRect& r = a.rect;
    const bool audible = r.right <= r.left || r.bottom <= r.top ||
                         (mid_x >= r.left && mid_x < r.right && mid_y >= r.top && mid_y < r.bottom);
    const float volume = ambient_rect_volume(a.volume, r, mid_x, mid_y);
    if (audible && !a.on) {
        a.handle = sink_->play(a.path, volume, 0.0f, true);
    } else if (!audible && a.on) {
        if (a.handle) sink_->stop(a.handle);
        a.handle = 0;
    } else if (a.handle) {
        sink_->set_volume(a.handle, volume);
    }
    a.on = audible;
}

// Dauerschleifen (neu) starten und die Pausen der übrigen ab der Levelzeit planen: beim Laden und nach jedem Sprung.
void LevelPlay::start_ambient() {
    for (Ambient& a : ambient_) {
        a.on = false;
        a.handle = 0;
        if (a.loop) {
            if (sink_) update_ambient_loop(a, cam_x() + play_w() / 2, cam_y() + view_h_ / 2);
        } else {
            const int32_t span = (std::max)(0, a.pause_max - a.pause_min);
            a.paused = true;
            a.next_ms = int32_t(game_.time_ms()) + a.pause_min + int32_t(span > 0 ? random() % uint32_t(span + 1) : 0);
        }
    }
}

LevelPlay::~LevelPlay() {
    if (hook_ && hook_started_) hook_->level_left(*this);
    if (!sink_) return;
    for (const Ambient& a : ambient_)
        if (a.handle) sink_->stop(a.handle);
    for (const auto& g : grunt_sounds_)
        if (g.second.voice) sink_->stop(g.second.voice);
}

uint32_t LevelPlay::random() {
    // xorshift32, fester Anfangswert: zwei Läufe mit denselben Eingaben klingen gleich.
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return rng_;
}

namespace {
// Kamera auf das Level begrenzen. Ist das Bild größer als das Level (großes Fenster, kleines Level), steht das Level
// mittig, die Kamera ist dann negativ (Klicks daneben treffen keine gültige Kachel).
double clamp_camera(double v, int level_size, int view_size) {
    // NOLINTNEXTLINE(bugprone-integer-division): ganze Pixel, die Kamera steht nie auf halben
    if (level_size <= view_size) return double((level_size - view_size) / 2);
    return (std::max)(0.0, (std::min)(v, double(level_size - view_size)));
}
}  // namespace

void LevelPlay::set_camera(int x, int y) {
    cam_x_ = clamp_camera(x, view_->width(), play_w());
    cam_y_ = clamp_camera(y, view_->height(), view_h_);
}

void LevelPlay::set_view_size(int w, int h) {
    if (w == view_w_ && h == view_h_) return;
    const int mid_x = cam_x() + play_w() / 2, mid_y = cam_y() + view_h_ / 2;
    view_w_ = w;
    view_h_ = h;
    if (bar_) bar_->set_view(w, h);
    set_camera(mid_x - play_w() / 2, mid_y - h / 2);
}

void LevelPlay::set_bar_pos(SideBar::Pos pos) {
    if (!bar_ || bar_->pos() == pos) return;
    const int mid_x = cam_x() + play_w() / 2;
    bar_->set_pos(pos);
    set_camera(mid_x - play_w() / 2, cam_y());
    action_grunt_ = 0;
    pointer_.reset();  // eine gedrückte Taste ist nach dem Umbau kein Befehl
}

bool LevelPlay::in_play(int x, int y) const {
    return x >= play_x() && x < play_x() + play_w() && y >= 0 && y < view_h_ && (!bar_ || bar_->side_tab_at(x, y) < 0);
}

int32_t LevelPlay::own_grunt_at(int wx, int wy) const {
    // Wie Game::select_at: die Kachel, auf der er gezeichnet ist, oder die, die er belegt.
    const TilePos t = tile_at(wx, wy);
    GruntInfo g;
    if (const int32_t id = game_.grunt_at(t))
        if (game_.grunt(id, g) && g.team == game_.local_team() && g.alive) return id;
    for (const GruntPose& p : poses_)
        if (tile_at(p.x, p.y) == t && game_.grunt(p.id, g) && g.team == game_.local_team() && g.alive) return p.id;
    return 0;
}

void LevelPlay::start_grunt_cam(int32_t grunt_id) {
    follow_id_ = grunt_id;
    follow_ms_ = ui_ms_;
    for (const GruntPose& p : poses_)
        if (p.id == grunt_id) set_camera(p.x - play_w() / 2, p.y - view_h_ / 2);
}

// Linksklick auf eine Statz-Zeile oder einen Side Tab: auswählen und zentrieren, Doppelklick dazu die Grunt-Kamera
// (FUN_00505930; die Hilfe nennt das Auswählen nicht). Jedes andere Zentrieren beendet die Kamera (FUN_004d5f30).
void LevelPlay::grunt_clicked(const SideBar::GruntClick& c) {
    GruntInfo g;
    if (!game_.grunt(c.id, g)) return;
    const bool own = g.team == game_.local_team() && g.alive;
    // In der Pause nur schauen: ein Auswahlbefehl gehört nicht in den Stand einer stehenden Zeit.
    if (c.select && own && !paused_) game_.select(c.id);
    for (const GruntPose& p : poses_)
        if (p.id == c.id) center_on(p.x, p.y);
    if (c.cam && own) start_grunt_cam(c.id);
}

void LevelPlay::start_hook() {
    if (!hook_ || hook_started_) return;
    hook_started_ = true;
    hook_->level_started(*this, hook_resumed_);
}

void LevelPlay::step_hook(const std::vector<int>& keys) {
    if (!hook_) return;
    std::vector<GameEvent> events;
    events.swap(hook_events_);
    hook_->step(*this, events, keys);
}

void LevelPlay::update(int ms, const LevelInput& in) {
    ms = (std::max)(0, ms);
    start_hook();
    ui_ms_ += ms;
    last_pointer_ = in.pointer;
    frame_sounds_.clear();
    if (!help_text_.empty()) {
        // Hilfetext offen: Spiel steht, ein Klick schließt ihn (erst nach dem Loslassen der Taste, die ihn auslöste).
        if (!in.pointer.left && !in.pointer.right)
            help_armed_ = true;
        else if (help_armed_)
            close_help();
        return;
    }
    // Scrollen: Tasten oder Maus am Bildrand.
    const double step = scroll_speed_ * ms / 1000.0;
    const PointerInput& p = in.pointer;
    const bool edge = in.edge_scroll && p.x >= 0 && p.y >= 0;
    double cx = cam_x_, cy = cam_y_;
    if (in.scroll_left || (edge && p.x < kEdge)) cx -= step;
    if (in.scroll_right || (edge && p.x >= view_w_ - kEdge)) cx += step;
    if (in.scroll_up || (edge && p.y < kEdge)) cy -= step;
    if (in.scroll_down || (edge && p.y >= view_h_ - kEdge)) cy += step;
    if (cx != cam_x_ || cy != cam_y_) follow_id_ = 0;  // wer scrollt, beendet die Grunt-Kamera (vermutet)
    cam_x_ = clamp_camera(cx, view_->width(), play_w());
    cam_y_ = clamp_camera(cy, view_->height(), view_h_);

    handle_keys(in);
    handle_pointer(in);
    advance(ms);
    follow_grunt();
    scroll_back();
    step_hook(in.keys);
}

// In der Bildmitte (±15 %) läuft der Grunt frei, erst außerhalb zieht die Kamera mit abklingendem Tempo nach. Ein
// Wechsel des Grunts gilt frühestens nach 1,5 s, damit das Bild bei Befehlen an zwei Gruntz nicht hin und her fährt.
void LevelPlay::ease_camera(int ms) {
    const auto pose_of = [this](int32_t id) {
        return std::find_if(poses_.begin(), poses_.end(), [id](const GruntPose& p) { return p.id == id; });
    };
    ease_ms_ += ms;
    const std::vector<int32_t> sel = game_.selection();
    if (!sel.empty() && sel.front() != ease_id_ && (ease_ms_ >= 1500 || pose_of(ease_id_) == poses_.end())) {
        ease_id_ = sel.front();
        ease_ms_ = 0;
    }
    const auto p = pose_of(ease_id_);
    if (p == poses_.end()) return;  // gefallen oder im Fort: das Bild bleibt stehen
    const double part = 1.0 - std::exp(-ms / 300.0);
    const auto pull = [part](double off, double zone) { return (off - std::clamp(off, -zone, zone)) * part; };
    cam_x_ = clamp_camera(cam_x_ + pull(p->x - (cam_x_ + play_w() / 2.0), play_w() * 0.15), view_->width(), play_w());
    cam_y_ = clamp_camera(cam_y_ + pull(p->y - (cam_y_ + view_h_ / 2.0), view_h_ * 0.15), view_->height(), view_h_);
}

// Grunt-Kamera (FUN_004787a0): der Hauptschirm folgt dem Grunt. Sie endet, wenn er nicht mehr gewählt ist oder
// verschwindet (FUN_00478300, FUN_00478130). Im Netzspiel kommt die Auswahl erst mit einem späteren Zug an.
void LevelPlay::follow_grunt() {
    if (!follow_id_) return;
    const std::vector<int32_t> sel = game_.selection();
    if ((ticker_ && ui_ms_ - follow_ms_ <= 600) || std::find(sel.begin(), sel.end(), follow_id_) != sel.end())
        for (const GruntPose& p : poses_)
            if (p.id == follow_id_) {
                set_camera(p.x - play_w() / 2, p.y - view_h_ / 2);
                return;
            }
    follow_id_ = 0;
}

void LevelPlay::advance(int ms) {
    if (ticker_)
        ticker_(ms);
    else
        game_.tick(uint32_t(ms));
    update_curses();
    settle();
    grunt_animation_sounds();
    object_animation_sounds();
    update_ambient();
}

void LevelPlay::idle_step(int ms) {
    ui_ms_ += (std::max)(0, ms);
    frame_sounds_.clear();
    advance((std::max)(0, ms));
    follow_grunt();
    scroll_back();
}

void LevelPlay::set_team_name(int team, const std::string& name) {
    if (team >= 0 && team < 4 && !name.empty()) team_names_[team] = name;
}

void LevelPlay::set_notice(const std::string& text, int ms) {
    notice_ = text;
    notice_until_ms_ = int64_t(game_.time_ms()) + ms;
}

// Flüche (docs/module-battlez.md): solange einer läuft, spielt CURSE.XMI; danach kommt die Levelmusik zurück.
void LevelPlay::update_curses() {
    if (!game_.is_battle() || !sink_) return;
    bool any = false;
    for (int k = 0; k < 4; ++k) any |= game_.curse_remaining(game_.local_team(), k) > 0;
    if (any == curse_music_) return;
    curse_music_ = any;
    if (any)
        sink_->music("", music::kCurse);
    else
        sink_->music(level_intro_, level_theme_);
}

// Darstellung der Flüche auf dem Spielfeld: Wackeln (Versatz bis 6 Pixel, alle 45 ms neu), Schwarzbild (nur Gruntz und
// Gegenstände bleiben sichtbar), Minikamera (nur ein Ausschnitt von 192 x 192 Pixeln, FUN_004d8a30: Halbmaß 0x60).
void LevelPlay::draw_curses(Surface& target) {
    const int pw = play_w(), left = play_x();
    if (game_.curse_remaining(game_.local_team(), Game::MiniCam) > 0) {
        const int bw = (std::min)(192, pw), bh = (std::min)(192, view_h_);
        const int x0 = left + (pw - bw) / 2, y0 = (view_h_ - bh) / 2;
        const uint32_t black = rgb(0, 0, 0);
        target.fill_rect(left, 0, pw, y0, black);
        target.fill_rect(left, y0 + bh, pw, view_h_ - y0 - bh, black);
        target.fill_rect(left, y0, x0 - left, bh, black);
        target.fill_rect(x0 + bw, y0, left + pw - x0 - bw, bh, black);
    }
    if (game_.curse_remaining(game_.local_team(), Game::BlackScreen) > 0) {
        struct Box {
            int x, y, w, h;
        };
        std::vector<Box> keep;
        keep.reserve(poses_.size() + game_.items().size());
        for (const GruntPose& p : poses_) keep.push_back(Box{p.x - screen_left() - 24, p.y - cam_y() - 56, 48, 72});
        for (const Game::Item& it : game_.items())
            keep.push_back(
                Box{it.tile.x * Game::kTileSize - screen_left(), it.tile.y * Game::kTileSize - cam_y(), 32, 32});
        std::vector<std::vector<uint32_t>> saved;
        for (Box& b : keep) {
            const int x0 = (std::max)(left, b.x), y0 = (std::max)(0, b.y), x1 = (std::min)(left + pw, b.x + b.w),
                      y1 = (std::min)(view_h_, b.y + b.h);
            b = Box{x0, y0, (std::max)(0, x1 - x0), (std::max)(0, y1 - y0)};
            std::vector<uint32_t> px;
            for (int y = y0; y < y0 + b.h; ++y)
                for (int x = x0; x < x0 + b.w; ++x)
                    px.push_back(target.pixels()[size_t(y) * size_t(target.width()) + size_t(x)]);
            saved.push_back(std::move(px));
        }
        target.fill_rect(left, 0, pw, view_h_, rgb(0, 0, 0));
        for (size_t i = 0; i < keep.size(); ++i) {
            const Box& b = keep[i];
            for (int y = 0; y < b.h; ++y)
                for (int x = 0; x < b.w; ++x)
                    target.pixels()[size_t(b.y + y) * size_t(target.width()) + size_t(b.x + x)] =
                        saved[i][size_t(y) * size_t(b.w) + size_t(x)];
        }
    }
}

// Tastenbelegung nach der Hilfe "Hot Keyz" (Karte 3442, 3512). Nicht umgesetzt: Enter (Chat, nur im Netzspiel).
// Alt+F4 erledigt Windows. Für [ ] - + prüft das Original die Zeichen aus WM_CHAR (FUN_004cbb20: '[' ']' '-' '+' '='),
// das tut hier Window::take_keys; BracketLeft bis Plus stehen für diese Zeichen.
void LevelPlay::handle_keys(const LevelInput& in) {
    static const int kGrab[12] = {key::Num1, key::Num4,      key::Num7, key::NumLock, key::Num2, key::Num5,
                                  key::Num8, key::NumDivide, key::Num3, key::Num6,    key::Num9, key::NumMultiply};
    for (const int k : in.keys) {
        if (in.ctrl) {
            if (k == 'M')
                requests_.push_back("music");
            else if (k == 'S')
                requests_.push_back("sfx");
            else if (k == 'V')
                requests_.push_back("voice");
            else if (k == 'C') {
                // Zentrieren wie C; die Grunt-Kamera nur bei genau einem gewählten Grunt (FUN_0047ce60).
                center_on_selection();
                const std::vector<int32_t> sel = game_.selection();
                if (sel.size() == 1) start_grunt_cam(sel.front());
            } else if (k == key::Space) {
                map_points_.emplace_back(cam_x() + play_w() / 2, cam_y() + view_h_ / 2);
                map_point_ = int(map_points_.size()) - 1;
            } else if (k >= '1' && k <= '9')
                assign_group(k - '0');
            continue;
        }
        if (k == 'A' && bar_)
            bar_->set_tab(SideBar::Tab::Gruntz);
        else if (k == 'S' && bar_)
            bar_->set_tab(SideBar::Tab::Resource);
        else if (k == 'D' && bar_)
            bar_->set_tab(SideBar::Tab::Statz);
        else if (k == 'F' && bar_ && game_.is_battle())
            bar_->set_tab(SideBar::Tab::Multiplayer);
        else if (k == 'G' && bar_)
            bar_->set_tab(SideBar::Tab::Game);
        else if (k == 'H' && !forts_.empty()) {
            fort_index_ = 0;
            center_on(tile_center(forts_[0].x), tile_center(forts_[0].y));
        } else if (k == key::Tab && !forts_.empty()) {
            const int n = int(forts_.size());
            fort_index_ = (fort_index_ + (in.pointer.shift ? n - 1 : 1) + n) % n;
            center_on(tile_center(forts_[size_t(fort_index_)].x), tile_center(forts_[size_t(fort_index_)].y));
        } else if (k == key::Space && !map_points_.empty()) {
            const int n = int(map_points_.size());
            map_point_ = (map_point_ + (in.pointer.shift ? n - 1 : 1) + n) % n;
            center_on(map_points_[size_t(map_point_)].first, map_points_[size_t(map_point_)].second);
        } else if (k == key::Back && map_point_ >= 0 && map_point_ < int(map_points_.size())) {
            map_points_.erase(map_points_.begin() + map_point_);
            map_point_ = map_points_.empty() ? -1 : map_point_ % int(map_points_.size());
        } else if (k == 'C') {
            center_on_selection();
        } else if (k == key::BracketLeft)
            set_bar_pos(SideBar::Pos::Left);
        else if (k == key::BracketRight)
            set_bar_pos(SideBar::Pos::Right);
        else if (k == key::Minus || k == key::NumSubtract)
            set_bar_pos(SideBar::Pos::Hidden);
        else if (k == key::Plus || k == key::NumAdd) {
            if (bar_ && bar_->pos() == SideBar::Pos::Hidden) set_bar_pos(bar_->restore_pos());
        } else if (k == 'Z')
            game_.stop_selection();
        else if (k == key::F1)
            requests_.push_back("help");
        else if (k == key::F2 || k == key::F5)
            requests_.push_back("save");
        else if (k == key::F3 || k == key::F8)
            requests_.push_back("load");
        else if (k >= '1' && k <= '9')
            select_group(k - '0');
        else if (k == key::Num0) {
            if (game_.cooked_grunts() > 0) {
                grab_baked_ = true;
                grab_slot_ = grab_oven_ = -1;
            }
        } else if (k == key::NumDecimal) {
            if (grab_slot_ >= 0) game_.discard_slot(grab_slot_);
            grab_slot_ = -1;
        } else {
            for (int i = 0; i < 12; ++i)
                if (k == kGrab[i]) {
                    const std::vector<std::string> slots = game_.machine_slots();
                    // Wie beim Ziehen mit der Maus: erst, wenn der Chip auf seinem Platz liegt (1000 ms nach dem
                    // Einfallen).
                    if (!slots[size_t(i)].empty() && game_.time_ms() - game_.machine_slot_time(i) >= 1000) {
                        grab_slot_ = i;
                        grab_baked_ = false;
                    }
                }
        }
    }
}

void LevelPlay::settle() {
    apply_changes();
    handle_events();
    update_poses();
    if (help_due_ms_ >= 0 && int64_t(game_.time_ms()) >= help_due_ms_) {
        help_due_ms_ = -1;
        help_text_ = help_pending_;
        help_armed_ = false;
        log_line("Hilfebuch: %zu Zeichen", help_text_.size());
    }
    if (checkpoint_pending_) {
        checkpoint_pending_ = false;
        save_checkpoint();
    }
}

void LevelPlay::save_checkpoint() {
    checkpoint_.game = game_.snapshot();
    checkpoint_.view = std::make_unique<LevelView>(*view_);
    checkpoint_.cam_x = cam_x_;
    checkpoint_.cam_y = cam_y_;
    checkpoint_.deaths = deaths_;
    log_line("Kontrollpunkt gesichert (Levelzeit %u ms)", game_.time_ms());
}

SaveGame LevelPlay::save_state() const {
    SaveGame s;
    s.level_path = path_;
    s.time_ms = game_.time_ms();
    s.cam_x = cam_x();
    s.cam_y = cam_y();
    s.easy = game_.easy();
    s.mods = mods_;
    s.commands = game_.commands();
    return s;
}

void LevelPlay::restore_from(const SaveGame& s) {
    SoundSink* sink = sink_;
    sink_ = nullptr;  // stumm nachspielen
    auto advance_to = [&](uint32_t t) {
        while (game_.time_ms() < t) {
            game_.tick((std::min)(100u, t - game_.time_ms()));
            settle();
        }
    };
    for (const GameCommand& c : s.commands) {
        advance_to(c.time_ms);
        game_.apply(c);
    }
    advance_to(s.time_ms);
    sink_ = sink;
    // Sprung: Geräusche ab der neuen Levelzeit neu planen, sonst kommen alle aufgelaufenen auf einmal.
    for (Ambient& a : ambient_) {
        if (a.handle && sink_) sink_->stop(a.handle);
        a.handle = 0;
    }
    start_ambient();
    help_text_.clear();
    help_due_ms_ = -1;
    pickup_anim_.clear();
    grunt_sounds_.clear();
    set_camera(s.cam_x, s.cam_y);
    update_poses();
    hook_resumed_ = true;
    log_line("Spielstand geladen: %zu Befehle, Levelzeit %u ms", s.commands.size(), game_.time_ms());
}

void LevelPlay::show_target(int wx, int wy, bool use_tool) {
    // Zielmarke auf der Kachel jedes Befehls an die Auswahl, auch wenn keiner hinkommt (Dizgruntled
    // game/CommandController.ts issueCommand). Farben von dort, am Original nicht geprüft: rot Gegner, blau Werkzeug,
    // grün Laufen (pink Spielzeug gibt es hier noch nicht).
    if (game_.selection().empty() || game_.state() != GameState::Running) return;
    const TilePos t = tile_at(wx, wy);
    if (game_.tile(t) < 0) return;
    GruntInfo g;
    const int32_t id = game_.grunt_at(t);
    const bool enemy = id && game_.grunt(id, g) && g.team != game_.local_team() && g.alive;
    view_->add_effect(kTargetAni, kTargetImages, tile_center(t.x), tile_center(t.y), int32_t(game_.time_ms()),
                      enemy      ? "#AA0000"
                      : use_tool ? "#0066FF"
                                 : "#00AA00");
}

SideBar::Action LevelPlay::bar_input(const PointerInput& p, int ms) {
    last_pointer_ = p;
    if (!bar_) return SideBar::Action::None;
    bar_ms_ += (std::max)(0, ms);
    // Gedrückt auf der Minimap: Ausschnitt dorthin (mittig), auch beim Ziehen.
    MinimapRect m;
    if (p.left && minimap_rect(m) && p.x >= m.x && p.y >= m.y && p.x < m.x + m.w && p.y < m.y + m.h &&
        bar_->dragging() < 0 && !grab_dragging_)
        center_on(int((p.x - m.x) / m.scale * 32), int((p.y - m.y) / m.scale * 32));
    const SideBar::Action a = bar_->update(p, bar_x(), game_, bar_ms_);
    static const char* const kNames[] = {"", "Pause", "Quit", "Save", "Load", "Optionz", "Help", "Destruct"};
    if (a != SideBar::Action::None) log_line("Seitenleiste: %s", kNames[int(a)]);
    // Statz-Zeilen, Side Tabz, Pfeile und die Knöpfe zur Lage der Leiste (Hilfe "The Interface").
    if (bar_->take_cam_stop()) follow_id_ = 0;
    if (SideBar::GruntClick c; bar_->take_click(c)) grunt_clicked(c);
    if (bar_->take_toggle_sound() && sink_) sink_->play(kSideTabSound, 1.0f, 0.0f, false);
    if (SideBar::Pos pos{}; bar_->take_pos(pos)) set_bar_pos(pos);
    // Chip aus der Maschine auf einen eigenen, ruhenden Grunt gezogen (Dizgruntled InputController.pickupChip).
    int slot = 0, x = 0, y = 0;
    if (bar_->take_drop(slot, x, y) && help_text_.empty()) {
        const std::string item = game_.machine_slots()[size_t(slot)];
        if (x >= play_x() && x < play_x() + play_w()) {
            int wx = 0, wy = 0;
            to_world(x, y, wx, wy);
            const int32_t id = game_.grunt_at(tile_at(wx, wy));
            log_line("Seitenleiste: %s auf Grunt %d %s", item.c_str(), id,
                     id && game_.give_slot(slot, id) ? "gegeben" : "nicht möglich");
        } else if (bar_->shredder_at(x, y) && game_.discard_slot(slot)) {
            // Spielhilfe "The Shredderz": Chip anfassen und in den Schredder fallen lassen.
            log_line("Seitenleiste: %s geschreddert", item.c_str());
        }
    }
    // Grunt aus dem Ofen (Spielhilfe "The Gruntz Page"): anfassen und auf einen eigenen Erschaffungspunkt setzen. Mit
    // gedrückter Taste ins Spielfeld gezogen setzt das Loslassen ihn ab oder legt ihn zurück; in der Leiste losgelassen
    // bleibt er am Zeiger, und der nächste Klick im Spielfeld setzt ihn ab (Dizgruntled InputController.dragGrunt).
    if (grab_dragging_ && !p.left) {
        grab_dragging_ = false;
        if (p.x >= play_x() && p.x < play_x() + play_w()) {
            int wx = 0, wy = 0;
            to_world(p.x, p.y, wx, wy);
            if (help_text_.empty() && game_.creation_pad(tile_at(wx, wy)))
                game_.drop_cooked_grunt(tile_at(wx, wy), grab_oven_);
            grab_baked_ = false;
        }
    }
    int oven = 0;
    if (bar_->take_oven(oven)) {
        grab_baked_ = grab_dragging_ = true;
        grab_oven_ = oven;
        grab_slot_ = -1;
        armed_ = Armed::None;
        action_grunt_ = 0;
    }
    return a;
}

namespace {
const char kActionBar[] = "GAME/IMAGEZ/ACTIONOPTIONZMENUBAR";
// Felder im Bild (72x47, ausgemessen): Werkzeug bei (12, 14), Spielzeug bei (40, 14), je 24x24 wie die Chips.
constexpr int kActionW = 72, kActionH = 47, kSlotY = 14, kSlotSize = 24, kToolSlotX = 12, kToySlotX = 40;

std::string chip_path(const char* set, const std::string& item) {
    char name[16];
    std::snprintf(name, sizeof(name), "/FRAME%03d", int(pickup_index(item)));
    return std::string("GAME/IMAGEZ/INGAMEICONZ/") + set + name;
}
}  // namespace

bool LevelPlay::can_act_at(int x, int y, Game::Aim aim) const {
    if (!in_play(x, y)) return false;
    const std::vector<int32_t> sel = game_.selection();
    if (sel.size() != 1) return false;  // Spielhilfe: ohne einen einzelnen Grunt die Hand
    int wx = 0, wy = 0;
    to_world(x, y, wx, wy);
    return game_.can_act(sel.front(), tile_at(wx, wy), aim);
}

std::string LevelPlay::item_cursor(const std::string& item) const {
    if (item.empty()) return std::string();
    std::string name = item;
    if (name.compare(0, 9, "WARPSTONE") == 0) name = "WARPSTONE";
    if (name.compare(0, 4, "TOOB") == 0) name = "TOOB";
    const std::string dir = "GAME/IMAGEZ/CURSORZ/" + name;
    if (data_.has_directory(dir + "Z")) return dir + "Z";
    return data_.has_directory(dir) ? dir : std::string();
}

std::string LevelPlay::cursor_set() const {
    std::string hand = "GAME/IMAGEZ/CURSORZ/POINTER";  // nicht const: wird beim Zurückgeben verschoben
    const std::vector<int32_t> sel = game_.selection();
    GruntInfo g;
    if (dialog_open_ || sel.size() != 1 || !game_.grunt(sel.front(), g)) return hand;
    const int bx = last_pointer_.x - box_x_, by = last_pointer_.y - box_y_;
    if (action_grunt_ && bx >= 0 && bx < kActionW && by >= 0 && by < kActionH) return hand;
    std::string dir;
    if (armed_ == Armed::Toy)
        dir = item_cursor(g.toy);
    else if (armed_ == Armed::Tool || can_act_at(last_pointer_.x, last_pointer_.y, Game::Aim::Pointer))
        dir = item_cursor(g.tool);
    return dir.empty() ? hand : dir;
}

bool LevelPlay::cursor_animates() const {
    if (cursor_set() == "GAME/IMAGEZ/CURSORZ/POINTER") return false;
    const Game::Aim aim = armed_ == Armed::Toy    ? Game::Aim::Toy
                          : armed_ == Armed::Tool ? Game::Aim::Tool
                                                  : Game::Aim::Pointer;
    return can_act_at(last_pointer_.x, last_pointer_.y, aim);
}

bool LevelPlay::close_overlay() {
    if (!help_text_.empty()) {
        close_help();
        return true;
    }
    if (action_grunt_ || armed_ != Armed::None || grab_slot_ >= 0 || grab_baked_) {
        action_grunt_ = 0;
        armed_ = Armed::None;
        grab_slot_ = -1;
        grab_baked_ = grab_dragging_ = false;
        return true;
    }
    return false;
}

const std::vector<int32_t>& LevelPlay::group(int n) const {
    static const std::vector<int32_t> none;
    const auto it = groups_.find(n);
    return it == groups_.end() ? none : it->second;
}

void LevelPlay::center_on(int wx, int wy) {
    follow_id_ = 0;
    set_camera(wx - play_w() / 2, wy - view_h_ / 2);
}

void LevelPlay::center_on_selection() {
    long sx = 0, sy = 0;
    int n = 0;
    const std::vector<int32_t> sel = game_.selection();
    for (const GruntPose& p : poses_)
        if (std::find(sel.begin(), sel.end(), p.id) != sel.end()) {
            sx += p.x;
            sy += p.y;
            ++n;
        }
    if (n) center_on(int(sx / n), int(sy / n));
}

// Strg+Ziffer: die Auswahl wird Gruppe n (ersetzt die alte); ein Grunt darf in mehreren Gruppen sein.
void LevelPlay::assign_group(int n) {
    const std::vector<int32_t> sel = game_.selection();
    if (sel.empty()) return;
    groups_[n] = sel;
    refresh_group_display();
}

void LevelPlay::refresh_group_display() {
    if (!bar_) return;
    std::map<int32_t, uint16_t> masks;
    for (const auto& g : groups_)
        for (const int32_t id : g.second) masks[id] |= uint16_t(1u << (g.first - 1));
    for (const int32_t id : grouped_)
        if (!masks.count(id)) bar_->set_group_mask(id, 0);
    grouped_.clear();
    for (const auto& m : masks) {
        bar_->set_group_mask(m.first, m.second);
        grouped_.insert(m.first);
    }
}

// Ziffer: Gruppe wählen (Hilfe "Select Assigned Group"); ist sie schon gewählt, zentriert dieselbe Taste den Schirm
// auf sie ("# again: Center on Assigned Group").
void LevelPlay::select_group(int n) {
    std::vector<int32_t> ids;
    for (const int32_t id : group(n)) {
        GruntInfo g;
        if (game_.grunt(id, g) && g.alive) ids.push_back(id);
    }
    if (ids.empty()) return;
    std::vector<int32_t> cur = game_.selection();
    std::vector<int32_t> a = ids;
    std::sort(a.begin(), a.end());
    std::sort(cur.begin(), cur.end());
    if (a == cur) {
        long sx = 0, sy = 0;
        int k = 0;
        for (const GruntPose& p : poses_)
            if (std::find(ids.begin(), ids.end(), p.id) != ids.end()) {
                sx += p.x;
                sy += p.y;
                ++k;
            }
        if (k) center_on(int(sx / k), int(sy / k));
        return;
    }
    game_.clear_selection();
    for (const int32_t id : ids) game_.select(id, true);
}

bool LevelPlay::action_box_click(int x, int y) {
    const int32_t id = action_grunt_;
    action_grunt_ = 0;
    GruntInfo g;
    if (!game_.grunt(id, g) || !g.alive) return true;
    const int lx = x - box_x_, ly = y - box_y_;
    if (ly < kSlotY || ly >= kSlotY + kSlotSize) return lx >= 0 && lx < kActionW && ly >= 0 && ly < kActionH;
    if (lx >= kToolSlotX && lx < kToolSlotX + kSlotSize && !g.tool.empty())
        use_slot(Armed::Tool, g);
    else if (lx >= kToySlotX && lx < kToySlotX + kSlotSize && !g.toy.empty())
        use_slot(Armed::Toy, g);
    return true;
}

void LevelPlay::use_slot(Armed slot, const GruntInfo& g) {
    armed_ = Armed::None;
    if (slot == Armed::Tool && g.tool == "WAND") {
        game_.command_cast();  // Spielhilfe "Magic Wandz": der Klick auf das Symbol zaubert
    } else if (slot == Armed::Toy && g.toy == "SCROLL") {
        // "To cast a spell, use the action optionz and LEFT-CLICK on the scroll icon" (Hilfetext): sofort.
        game_.command_toy(tile_center(g.tile.x), tile_center(g.tile.y));
    } else {
        armed_ = slot;
        armed_grunt_ = g.id;
        armed_ms_ = ui_ms_;
    }
}

void LevelPlay::draw_action_box(Surface& target) {
    GruntInfo g;
    if (!action_grunt_ || !game_.grunt(action_grunt_, g)) return;
    if (const Sprite* s = sprites_.frame(kActionBar, 1)) target.blit(*s, box_x_, box_y_);
    // Unter der Maus der helle Chip (HIGHCHIPZ), sonst NORMCHIPZ; ohne Gegenstand bleibt "NO TOOL" bzw. "NO TOY".
    const int mx = last_pointer_.x - box_x_, my = last_pointer_.y - box_y_;
    auto chip = [&](const std::string& item, int sx) {
        if (item.empty()) return;
        const bool hot = mx >= sx && mx < sx + kSlotSize && my >= kSlotY && my < kSlotY + kSlotSize;
        if (const Sprite* s = sprites_.frame(chip_path(hot ? "HIGHCHIPZ" : "NORMCHIPZ", item), 1))
            target.blit(*s, box_x_ + sx, box_y_ + kSlotY);
    };
    chip(g.tool, kToolSlotX);
    chip(g.toy, kToySlotX);
}

void LevelPlay::handle_pointer(const LevelInput& in) {
    // T und Y (Hilfetext: Abkürzung für Rechtsklick und Wahl von Werkzeug bzw. Spielzeug), nur bei genau einem Grunt.
    const bool tool_press = in.tool_key && !tool_key_was_, toy_press = in.toy_key && !toy_key_was_;
    tool_key_was_ = in.tool_key;
    toy_key_was_ = in.toy_key;
    if (tool_press || toy_press) {
        GruntInfo g;
        const std::vector<int32_t> sel = game_.selection();
        if (sel.size() == 1 && game_.grunt(sel.front(), g)) {
            const Armed want = tool_press ? Armed::Tool : Armed::Toy;
            const bool has = tool_press ? !g.tool.empty() : !g.toy.empty();
            if (has && armed_ != want)
                use_slot(want, g);
            else
                armed_ = Armed::None;
        }
    }
    if (armed_ != Armed::None && (!ticker_ || ui_ms_ - armed_ms_ > 600)) {
        const std::vector<int32_t> sel = game_.selection();
        if (sel.size() != 1 || sel.front() != armed_grunt_) armed_ = Armed::None;
    }
    PointerInput p = in.pointer;
    // Über der Seitenleiste oder beim Ziehen eines Chips oder Grunts: kein Befehl ins Spielfeld. Ein Drücken auf einen
    // Side Tab oder das eingeklappte Bild gehört bis zum Loslassen der Leiste.
    const bool on_bar = bar_shown() && p.x >= bar_x() && p.x < bar_x() + SideBar::kWidth;
    if (on_bar || (bar_ && bar_->dragging() >= 0) || grab_dragging_) p.left = p.right = false;
    if (bar_ && bar_->holds_left()) p.left = false;
    if (bar_ && bar_->holds_right()) p.right = false;
    for (const PointerAction& a : pointer_.update(p)) {
        int wx0 = 0, wy0 = 0, wx1 = 0, wy1 = 0;
        to_world(a.x0, a.y0, wx0, wy0);
        to_world(a.x1, a.y1, wx1, wy1);
        switch (a.kind) {
            case PointerAction::Kind::Click:
                if (action_grunt_ && action_box_click(a.x0, a.y0)) break;
                if (grab_slot_ >= 0 || grab_baked_) {
                    // Per Ziffernblock gegriffen: der nächste Klick gibt den Gegenstand dem Grunt bzw. setzt den
                    // gebackenen Grunt ab.
                    const int32_t id = game_.grunt_at(tile_at(wx0, wy0));
                    if (grab_slot_ >= 0 && id && game_.give_slot(grab_slot_, id))
                        grab_slot_ = -1;
                    else if (grab_baked_ && game_.drop_cooked_grunt(tile_at(wx0, wy0), grab_oven_))
                        grab_baked_ = false;
                    break;
                }
                if (a.ctrl) {
                    // Strg+Linksklick: Grunt an- oder abwählen.
                    const int32_t id = game_.grunt_at(tile_at(wx0, wy0));
                    if (id) {
                        const std::vector<int32_t> sel = game_.selection();
                        if (std::find(sel.begin(), sel.end(), id) != sel.end())
                            game_.deselect(id);
                        else
                            game_.select(id, true);
                    }
                    break;
                }
                if (armed_ != Armed::None) {
                    // Spielhilfe "Dynamic Mouse Pointer": klicken lässt sich, wenn sich das Symbol bewegt. Sonst bleibt
                    // die Vormerkung (Rechtsklick oder Esc hebt sie auf), ein anderer eigener Grunt wird gewählt
                    // (vermutet).
                    const bool toy = armed_ == Armed::Toy;
                    if (can_act_at(a.x0, a.y0, toy ? Game::Aim::Toy : Game::Aim::Tool)) {
                        armed_ = Armed::None;
                        if (toy)
                            game_.command_toy(wx0, wy0);
                        else
                            game_.command_use(wx0, wy0);
                        show_target(wx0, wy0, true);
                    } else if (game_.select_at(wx0, wy0, a.shift)) {
                        armed_ = Armed::None;
                    }
                    break;
                }
                // Doppelklick auf einen eigenen Grunt öffnet bzw. schließt seinen Side Tab (Hilfe "Side Tabz"). Der
                // zweite Klick wählt nicht noch einmal.
                if (bar_ && !a.shift && click_grunt_ && ui_ms_ - click_ms_ <= kDoubleClickMs &&
                    std::abs(a.x0 - click_x_) <= PointerTracker::kDragThreshold &&
                    std::abs(a.y0 - click_y_) <= PointerTracker::kDragThreshold) {
                    bar_->toggle_side_tab(bar_->statz_row_of(click_grunt_), game_);
                    if (bar_->take_toggle_sound() && sink_) sink_->play(kSideTabSound, 1.0f, 0.0f, false);
                    click_grunt_ = 0;
                    break;
                }
                click_grunt_ = own_grunt_at(wx0, wy0);
                click_x_ = a.x0;
                click_y_ = a.y0;
                click_ms_ = ui_ms_;
                // Linksklick wählt einen eigenen Grunt. Sonst benutzt er das Werkzeug nur, wenn der Zeiger es zeigt;
                // ohne Werkzeugsymbol laufen die gewählten Gruntz hin (die Hilfe nennt dafür die rechte Taste).
                if (!game_.select_at(wx0, wy0, a.shift)) {
                    const bool use = can_act_at(a.x0, a.y0, Game::Aim::Pointer);
                    const TilePos t = tile_at(wx0, wy0);
                    if (!use && game_.cooked_grunts() > 0 && game_.creation_pad(t)) {
                        // Spielhilfe "Hot Keyz": Doppelklick auf einen blinkenden Erschaffungspunkt setzt dort einen
                        // Grunt ab. Der erste Klick schickt deshalb niemanden hin (vermutet), sonst träfe der Abwurf
                        // ihn.
                        if (t == pad_tile_ && ui_ms_ - pad_click_ms_ <= kDoubleClickMs) {
                            game_.drop_cooked_grunt(t);
                            pad_click_ms_ = -1000000;
                        } else {
                            pad_tile_ = t;
                            pad_click_ms_ = ui_ms_;
                        }
                        break;
                    }
                    if (use)
                        game_.command_use(wx0, wy0);
                    else
                        game_.command_move(wx0, wy0);
                    show_target(wx0, wy0, use);
                }
                break;
            case PointerAction::Kind::Box:
                game_.select_rect(wx0, wy0, wx1, wy1, a.shift);
                break;
            case PointerAction::Kind::RightClick: {
                if (action_grunt_ || armed_ != Armed::None || grab_slot_ >= 0 || grab_baked_) {
                    action_grunt_ = 0;
                    armed_ = Armed::None;
                    grab_slot_ = -1;
                    grab_baked_ = false;
                    break;
                }
                // Rechtsklick auf einen eigenen Grunt: Action Optionz über ihm (nur mit Seitenleiste, also im echten
                // Spiel).
                GruntInfo g;
                const int32_t id = bar_ ? game_.grunt_at(tile_at(wx0, wy0)) : 0;
                if (id && game_.grunt(id, g) && g.team == game_.local_team() && g.alive) {
                    game_.select(id);
                    action_grunt_ = id;
                    box_x_ = (std::max)(play_x(), (std::min)(play_x() + play_w() - kActionW, a.x0 - kActionW / 2));
                    box_y_ = (std::max)(0, (std::min)(view_h_ - kActionH, a.y0 - kActionH - 24));
                    break;
                }
                game_.command_move(wx0, wy0);
                show_target(wx0, wy0, false);
                break;
            }
        }
    }
}

void LevelPlay::apply_changes() {
    // Mehrere Änderungen derselben Kachel in einem Bild der Reihe nach (docs/module-game.md).
    for (const TileChange& c : game_.take_tile_changes()) view_->set_tile(c.x, c.y, c.tile);
    for (const ObjectChange& c : game_.take_object_changes()) {
        if (c.only_team >= 0 && c.only_team != game_.local_team()) continue;
        if (c.kind == ObjectChange::Kind::Moved) {
            view_->move_item(c.item_id, c.x, c.y);
        } else if (c.kind == ObjectChange::Kind::Recolor) {
            if (c.wwd_index >= 0)
                view_->set_object_look(c.wwd_index, c.image_set, c.color);
            else
                view_->set_item_look(c.item_id, c.image_set, c.ani, c.color);
        } else if (c.kind == ObjectChange::Kind::PlayExtra) {
            view_->play_extra(c.wwd_index, c.image_set, c.ani, c.color, int32_t(game_.time_ms()));
        } else if (c.kind == ObjectChange::Kind::Added) {
            view_->add_item(c.item_id, c.image_set, c.x, c.y, c.ani, c.color, c.layer);
        } else if (c.wwd_index >= 0) {
            view_->set_object_hidden(c.wwd_index, true);
        } else {
            view_->remove_item(c.item_id);
        }
    }
}

void LevelPlay::play_at(const std::string& path, int x, int y, uint32_t late_ms) {
    if (!sink_ || path.empty()) return;
    // Derselbe Ton nur einmal je Bild: die Logik meldet z. B. GAUNTLETZGRUNT/USEGAUNTLETSWING selbst, und ITEM.ANI
    // trägt ihn im ersten Bild als Ereignis (belegt im Log); beides käme im selben Schritt.
    std::string key = normalize_rez_path(path);
    if (key.size() < 4 || key.compare(key.size() - 4, 4, ".WAV") != 0) key += ".WAV";
    if (!frame_sounds_.insert(key).second) return;
    float volume = 0, pan = 0;
    sound_position(x, y, screen_left(), cam_y(), view_w_, view_h_, volume, pan);
    if (volume < 0.01f) return;
    if (const uint32_t pause = sound_min_interval_ms(key)) {
        const int64_t due = int64_t(game_.time_ms()) - late_ms;
        const auto last = sound_started_.find(key);
        // A jump back in time (checkpoint) opens the gate again; late_ms alone can only go back by kPassStartMs.
        if (last != sound_started_.end() && due + kPassStartMs >= last->second && due - last->second < pause) return;
        sound_started_[key] = due;
    }
    sink_->play(path, volume, pan, false);
}

void LevelPlay::handle_events() {
    for (const GameEvent& e : game_.take_events()) {
        if (e.only_team >= 0 && e.only_team != game_.local_team()) continue;  // Antwort an ein anderes Team
        if (hook_ && hook_started_) hook_events_.push_back(e);
        switch (e.kind) {
            case GameEventKind::Sound:
                play_at(e.sound, e.x, e.y);
                break;
            case GameEventKind::Voice: {
                if (!sink_ || e.sound.empty()) break;
                // Höchstens eine Stimme je Grunt: die neue ersetzt die alte (Dizgruntled speak).
                GruntSound& gs = grunt_sounds_[e.grunt_id];
                if (gs.voice) sink_->stop(gs.voice);
                float volume = 0, pan = 0;
                sound_position(e.x, e.y, screen_left(), cam_y(), view_w_, view_h_, volume, pan);
                GruntInfo info;
                if (game_.grunt(e.grunt_id, info) && info.team == game_.local_team())
                    volume = (std::max)(volume, kVoiceMinVolume);
                gs.voice = volume >= 0.01f ? sink_->play(e.sound, volume, pan, false) : 0;
                break;
            }
            case GameEventKind::Animation:
                if (!view_->add_effect(e.animation, e.images, e.x, e.y, int32_t(e.time_ms), std::string(), e.on_top))
                    log_line("Effekt nicht ladbar: %s (%s)", e.animation.c_str(), e.images.c_str());
                break;
            case GameEventKind::Conquered: {
                // detail "<Verlierer> <Sieger>": Meldung FUN_0043f510.
                const int loser = e.detail.size() >= 1 ? e.detail[0] - '0' : 0;
                const int winner = e.detail.size() >= 3 ? e.detail[2] - '0' : 0;
                if (loser >= 0 && loser < 4 && winner >= 0 && winner < 4) {
                    notice_ = team_names_[loser] + " was conquered by " + team_names_[winner] + "!";
                    notice_until_ms_ = int64_t(e.time_ms) + 5000;
                }
                break;
            }
            case GameEventKind::Help:
                // Ein Hilfetext hält das Spiel an, das geht im Netzspiel nicht.
                help_pending_ =
                    ticker_ ? std::string() : help_string(uint32_t(std::strtoul(e.detail.c_str(), nullptr, 10)));
                if (!help_pending_.empty()) help_due_ms_ = int64_t(e.time_ms) + kHelpDelayMs;
                // fall through: Aufhebe-Animation wie bei Pickup
            case GameEventKind::Pickup:
                // Aufhebe-Animation GRUNTZ/ANIZ/PICKUPS/<NAME> steht im Ereignis, nicht in der Pose (siehe
                // update_poses).
                if (!e.animation.empty()) pickup_anim_[e.grunt_id] = last_component(e.animation);
                break;
            case GameEventKind::Death: {
                GruntInfo info;
                if (game_.grunt(e.grunt_id, info) && info.team == game_.local_team()) ++deaths_;
                break;
            }
            case GameEventKind::SecretLevel:
                secret_level_ = e.detail;
                break;
            case GameEventKind::Checkpoint:
                checkpoint_pending_ = true;  // gesichert am Ende des Schritts, wenn auch die Ansicht nachgezogen ist
                break;
            default:
                break;
        }
    }
}

void LevelPlay::update_poses() {
    poses_ = game_.poses();
    for (GruntPose& p : poses_) {
        auto it = pickup_anim_.find(p.id);
        if (it == pickup_anim_.end()) continue;
        if (p.action != GruntAction::Item) {
            pickup_anim_.erase(it);
            continue;
        }
        // Darstellung wählt für Item GRUNTZ/ANIZ/PICKUPS/<tool> (anim/grunt_anim.cpp); die Logik meldet den Gegenstand
        // im Pickup-Ereignis. tool trägt deshalb für die Dauer des Aufhebens den Namen der Aufhebe-Animation
        // (COIN, GAUNTLETZ, HELPBOX ...), wie Dizgruntled views/GruntView.ts (Fall Pickup).
        p.tool = it->second;
    }
}

const LevelPlay::AniInfo& LevelPlay::ani_info(const std::string& path) {
    auto it = anis_.find(path);
    if (it != anis_.end()) return it->second;
    AniInfo info;
    if (const RezEntry* e = data_.find(path)) {
        try {
            info.anim = Animation::decode(data_.data(*e));
            info.timing = frame_timings(info.anim);
            info.ok = !info.timing.empty();
        } catch (const std::exception& ex) {
            log_line("ANI %s unlesbar: %s", path.c_str(), ex.what());
        }
    }
    return anis_.emplace(path, std::move(info)).first->second;
}

void LevelPlay::grunt_animation_sounds() {
    // Töne aus den ANI-Ereignissen (Schritte, Werkzeug, Augenzwinkern), belegt in docs/module-audio.md: beim Wechsel
    // auf ein Bild mit Ereignis einen der genannten Töne abspielen (mehrere Namen: zufällig einer, vermutet).
    for (const GruntPose& p : poses_) {
        const GruntRenderer::Resolved& r = view_->grunts().resolve(p);
        if (!r.clip) continue;
        const AniInfo& info = ani_info(r.ani);
        if (!info.ok) continue;
        const int frame = frame_at_time(info.timing, p.action_time_ms, r.mode);
        GruntSound& gs = grunt_sounds_[p.id];
        if (gs.ani != r.ani) {
            gs.ani = r.ani;
            gs.frame = -1;
        }
        if (frame == gs.frame) continue;
        gs.frame = frame;
        if (frame < 0 || size_t(frame) >= info.anim.frames.size()) continue;
        const std::string& event = info.anim.frames[size_t(frame)].event;
        if (event.empty()) continue;
        const std::vector<std::string> sounds = animation_event_sounds(event, area_);
        if (sounds.empty()) continue;
        ++animation_sounds_;
        if (logged_events_.insert(r.ani + "|" + event).second)
            log_line("ANI-Ereignis %s Bild %d: %s", r.ani.c_str(), frame, event.c_str());
        play_at(sounds[random() % sounds.size()], p.x, p.y);
    }
}

void LevelPlay::object_animation_sounds() {
    // Wie bei den Grunts: Ereignis im Bild der ANI eines Levelobjekts oder Effekts (Fackeln, Fallen, Felsbruch ...)
    // spielt seinen Ton; nur für Objekte im Bild und eine Kachel darum (play_at dämpft nach Abstand).
    const int m = 2 * Game::kTileSize;
    for (const LevelView::AnimatedObject& o :
         view_->animated_in(screen_left() - m, cam_y() - m, screen_left() + view_w_ + m, cam_y() + view_h_ + m,
                            int32_t(game_.time_ms()))) {
        const AniInfo& info = ani_info(o.ani);
        if (!info.ok) continue;
        const int frame = frame_at_time(info.timing, o.local_ms, o.mode);
        // The pass counts too: an ANI with a single picture asks again with every pass (RAINCLOUD.ANI every 5 s), and
        // only at its start, so an object that comes into view in between is silent until the next one.
        const int total = (std::max)(1, total_duration_ms(info.timing));
        const int pass = o.mode == PlayMode::Loop ? o.local_ms / total : 0;
        if (o.mode == PlayMode::Loop && info.timing.size() == 1 && o.local_ms % total >= kPassStartMs) continue;
        SeenFrame& seen = object_frames_[o.key];
        if (seen.ani != o.ani) seen = {o.ani, -1, 0};
        if (frame == seen.frame && pass == seen.pass) continue;
        seen.frame = frame;
        seen.pass = pass;
        if (frame < 0 || size_t(frame) >= info.anim.frames.size()) continue;
        const std::string& event = info.anim.frames[size_t(frame)].event;
        if (event.empty()) continue;
        const std::vector<std::string> sounds = animation_event_sounds(event, area_);
        if (sounds.empty()) continue;
        ++animation_sounds_;
        ++object_sounds_;
        if (logged_events_.insert(o.ani + "|" + event).second)
            log_line("ANI-Ereignis %s Bild %d: %s", o.ani.c_str(), frame, event.c_str());
        // Counted from the start of the pass: PLANEHAZARDFLY has a pass and an interval of 5 s, so the uneven length of
        // the frames would drop every other start.
        const int late = info.timing.size() == 1 && o.mode == PlayMode::Loop ? o.local_ms % total : 0;
        play_at(sounds[random() % sounds.size()], o.x, o.y, uint32_t(late));
    }
}

void LevelPlay::update_ambient() {
    if (!sink_) return;
    const int mid_x = cam_x() + play_w() / 2, mid_y = cam_y() + view_h_ / 2;  // Mitte des Spielfelds
    const int32_t now = int32_t(game_.time_ms());
    for (Ambient& a : ambient_) {
        if (a.loop) {
            update_ambient_loop(a, mid_x, mid_y);
            continue;
        }
        const float volume = ambient_rect_volume(a.volume, a.rect, mid_x, mid_y);
        if (now < a.next_ms) continue;
        if (a.paused) {
            // SoundView: beim Fortsetzen einmal abspielen, dann nach der Spielzeit wieder Pause.
            if (volume >= 0.01f) sink_->play(a.path, volume, 0.0f, false);
            a.paused = false;
            const int32_t span = (std::max)(0, a.play_max - a.play_min);
            a.next_ms = now + a.play_min + int32_t(span > 0 ? random() % uint32_t(span + 1) : 0);
        } else {
            a.paused = true;
            const int32_t span = (std::max)(0, a.pause_max - a.pause_min);
            a.next_ms = now + (std::max)(1, a.pause_min + int32_t(span > 0 ? random() % uint32_t(span + 1) : 0));
        }
    }
}

void LevelPlay::draw(Surface& target) {
    target.clear(rgb(0, 0, 0));
    int shake_x = 0, shake_y = 0;
    if (game_.curse_remaining(game_.local_team(), Game::ScreenShake) > 0) {
        // Zufälliger Versatz bis 6 Pixel, alle 45 ms neu (FUN_004ec2f0(30000, 6, 6, 0, 45)); aus der Levelzeit
        // abgeleitet.
        const uint32_t n = (game_.time_ms() / 45u) * 2654435761u;
        shake_x = int((n >> 8) % 13u) - 6;
        shake_y = int((n >> 16) % 13u) - 6;
    }
    view_->set_play_area(play_x(), play_w());
    view_->draw(target, screen_left() + shake_x, cam_y() + shake_y, int32_t(game_.time_ms()), poses_);
    if (game_.is_battle()) draw_curses(target);
    draw_notice(target);
    draw_range_line(target);
    if (hook_) hook_->draw(*this, target);
    if (pointer_.dragging()) {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        pointer_.drag_rect(x0, y0, x1, y1);
        if (x0 > x1) std::swap(x0, x1);
        if (y0 > y1) std::swap(y0, y1);
        const uint32_t c = rgb(255, 255, 255);
        target.fill_rect(x0, y0, x1 - x0 + 1, 1, c);
        target.fill_rect(x0, y1, x1 - x0 + 1, 1, c);
        target.fill_rect(x0, y0, 1, y1 - y0 + 1, c);
        target.fill_rect(x1, y0, 1, y1 - y0 + 1, c);
    }
    draw_action_box(target);
    if (!help_text_.empty()) draw_help(target);
    if (paused_) draw_pause(target);
    if (!bar_) {
        if (dialog_open_) draw_quit_dialog(target);
        return;
    }
    draw_grunt_cam(target);
    if (bar_shown()) {
        // Warpsteine der Leiste: Stufe im Gebiet - 1 (vier Level je Gebiet; Dizgruntled zählt die im Level gefundenen
        // dazu, die gibt es hier noch nicht). Training zählt seine Stage ebenso (am Original gesehen, Karte 3521).
        int level_no = 0;
        const size_t at = path_.rfind("LEVEL"), training = path_.rfind("/TRAINING");
        if (at != std::string::npos) level_no = std::atoi(path_.c_str() + at + 5);
        if (training != std::string::npos) level_no = std::atoi(path_.c_str() + training + 9);
        bar_->set_carried_oven(grab_baked_, grab_oven_);
        bar_->draw(target, bar_x(), game_, level_no > 0 ? (level_no - 1) % 4 : 0);
        bar_->draw_side_tabs(target, game_);
        draw_minimap(target);
    } else {
        bar_->draw_restore(target);
    }
    if (dialog_open_) draw_quit_dialog(target);
    draw_cursor(target);
}

void LevelPlay::draw_grunt_cam(Surface& target) {
    if (!follow_id_) return;
    if (const Sprite* s = sprites_.frame(kCameraSprite, 1)) {
        const bool right_bar = bar_shown() && bar_->pos() == SideBar::Pos::Right;
        target.blit_anchored(*s, view_w_ - (right_bar ? kCameraRightBar : kCameraEdge), view_h_ - kCameraEdge);
    }
}

// Eigener Mauszeiger (der System-Zeiger ist im Level aus, Window::set_system_cursor). 32x32 ohne Versatz im PID;
// Klickpunkt links oben wie bei Windows-Zeigern (vermutet, die Fingerspitze der Hand liegt dort, am Original nicht
// gemessen). Die Hand steht still, das Werkzeugsymbol läuft durch seine Bilder, wenn man dort klicken kann.
void LevelPlay::draw_cursor(Surface& target) {
    if (last_pointer_.x < 0 || last_pointer_.y < 0) return;
    auto frame_of = [&](const std::string& dir) {
        const int n = int(data_.list(dir).size());
        return n > 0 ? 1 + int(ui_ms_ / kCursorFrameMs % n) : 1;
    };
    if (bar_->dragging() >= 0 || grab_slot_ >= 0) {
        // Gezogener (oder per Ziffernblock gegriffener) Chip hängt mittig am Zeiger.
        const std::string item = game_.machine_slots()[size_t(bar_->dragging() >= 0 ? bar_->dragging() : grab_slot_)];
        if (const Sprite* s = sprites_.frame(SideBar::chip_set(item), 1))
            target.blit_anchored(*s, last_pointer_.x, last_pointer_.y);
    } else if (grab_baked_) {
        // Der gegriffene Grunt zappelt am Zeiger (Dizgruntled dragGrunt: CURSORZ/FLAILINGGRUNT).
        const std::string dir = "GAME/IMAGEZ/CURSORZ/FLAILINGGRUNT";
        if (const Sprite* s = sprites_.frame(dir, frame_of(dir), team_color_name(game_.local_team())))
            target.blit_anchored(*s, last_pointer_.x, last_pointer_.y);
    } else {
        const std::string dir = cursor_set();
        if (const Sprite* s = sprites_.frame(dir, cursor_animates() ? frame_of(dir) : 1))
            target.blit(*s, last_pointer_.x, last_pointer_.y);
    }
}

// Spielhilfe "Weapon Range Line": bei vorgemerkter Fernwaffe eine Linie vom Grunt zum Zeiger, rot, wenn er dorthin
// schießen kann, sonst dunkelgrau (Farbwerte und Breite vermutet).
void LevelPlay::draw_range_line(Surface& target) {
    const std::vector<int32_t> sel = game_.selection();
    const int mx = last_pointer_.x, my = last_pointer_.y;
    if (armed_ != Armed::Tool || dialog_open_ || sel.size() != 1 || game_.tool_range(sel.front()) <= 0) return;
    if (!in_play(mx, my)) return;
    const uint32_t color = can_act_at(mx, my, Game::Aim::Tool) ? rgb(255, 0, 0) : rgb(72, 72, 72);
    for (const GruntPose& p : poses_) {
        if (p.id != sel.front()) continue;
        const int x0 = p.x - screen_left(), y0 = p.y - cam_y();
        const int steps = (std::max)(1, (std::max)(std::abs(mx - x0), std::abs(my - y0)));
        for (int i = 0; i <= steps; ++i) {
            const int x = x0 + (mx - x0) * i / steps, y = y0 + (my - y0) * i / steps;
            const int from = (std::max)(x, play_x()), w = (std::min)(x + 2, play_x() + play_w()) - from;
            if (w > 0) target.fill_rect(from, y, w, 2, color);
        }
    }
}

bool LevelPlay::own_grunt_screen(int n, int& x, int& y) const {
    std::vector<int32_t> ids;
    for (const GruntInfo& g : game_.grunts())
        if (g.team == game_.local_team() && g.alive) ids.push_back(g.id);
    std::sort(ids.begin(), ids.end());
    if (n < 1 || size_t(n) > ids.size()) return false;
    for (const GruntPose& p : poses_) {
        if (p.id != ids[size_t(n - 1)]) continue;
        x = p.x - screen_left();
        y = p.y - cam_y();
        return true;
    }
    return false;
}

void LevelPlay::tile_screen(int tx, int ty, int& x, int& y) const {
    x = tile_center(tx) - screen_left();
    y = tile_center(ty) - cam_y();
}

bool LevelPlay::restore_checkpoint() {
    if (!checkpoint_.game) return false;
    game_.restore(checkpoint_.game);
    view_ = std::make_unique<LevelView>(*checkpoint_.view);
    cam_x_ = checkpoint_.cam_x;
    cam_y_ = checkpoint_.cam_y;
    deaths_ = checkpoint_.deaths;
    if (sink_) sink_->stop_all();
    grunt_sounds_.clear();
    pickup_anim_.clear();
    for (Ambient& a : ambient_) a.handle = 0;
    start_ambient();  // stop_all hat auch die Dauerschleifen beendet
    update_poses();
    hook_started_ = false;  // for a mod the level starts again from here
    hook_resumed_ = true;
    hook_events_.clear();
    log_line("zurück zum Kontrollpunkt (Levelzeit %u ms)", game_.time_ms());
    return true;
}

void LevelPlay::ensure_notice_font() {
    load_texts();
}

void LevelPlay::draw_notice(Surface& target) {
    if (!notice_.empty() && int64_t(game_.time_ms()) >= notice_until_ms_) notice_.clear();
    if (notice_.empty() && status_.empty()) return;
    ensure_notice_font();
    if (!help_font_) return;
    const int mid = play_x() + play_w() / 2;
    if (!notice_.empty()) help_font_->draw_centered(target, mid, 14, notice_, rgb(255, 216, 0), 2);
    if (!status_.empty())
        help_font_->draw_centered(target, mid, 20 + help_font_->height(), status_, rgb(255, 255, 255), 2);
}

void LevelPlay::load_texts() {
    if (exe_read_) return;
    exe_read_ = true;
    const std::string dir = data_.folder();
    exe_ = read_game_exe(dir);
    try {
        help_font_ = std::make_unique<BitmapFont>(BitmapFont::load(path_join(dir, "SMALL.FNT")));
        big_font_ = std::make_unique<BitmapFont>(BitmapFont::load(path_join(dir, "MEDIUM.FNT")));
    } catch (const std::exception& ex) {
        log_line("Schrift für Texte im Level fehlt: %s", ex.what());
    }
}

void LevelPlay::draw_pause(Surface& target) {
    load_texts();
    const std::string text = game_text(data_, exe_, 33068);  // "Game Paused"
    if (big_font_ && !text.empty()) {
        draw_prompt_line(target, *big_font_, text, play_x() + (play_w() - big_font_->text_width(text)) / 2,
                         (view_h_ - big_font_->height()) / 2 - 1);
        return;
    }
    // Ohne Exe: der Schriftzug "PAUSED" aus dem Archiv.
    if (const Sprite* p = sprites_.image("GAME/IMAGEZ/MESSAGEZ/PAUSE2.PID"))
        target.blit(*p, play_x() + (play_w() - p->width) / 2, (view_h_ - p->height) / 2);
}

namespace {
// Rückfrage (STATUSBAR/TABZ/DIALOG): Kasten 188x121 mit Text, darin Yes und No 52x24, am Original gemessen.
const char kDialog[] = "GAME/IMAGEZ/STATUSBAR/TABZ/DIALOG/";
constexpr int kDialogW = 188, kDialogH = 121, kDialogButtonY = 77, kYesX = 25, kNoX = 107, kDialogButtonW = 52,
              kDialogButtonH = 24;

bool in_dialog_button(int x, int y, int bx) {
    return x >= bx && x < bx + kDialogButtonW && y >= kDialogButtonY && y < kDialogButtonY + kDialogButtonH;
}
}  // namespace

void LevelPlay::dialog_origin(int& x, int& y) const {
    x = play_x() + (play_w() - kDialogW) / 2 - 1;
    y = (view_h_ - kDialogH) / 2;
}

void LevelPlay::open_quit_dialog(const PointerInput& p) {
    dialog_open_ = true;
    dialog_was_left_ = p.left;
    last_pointer_ = p;
}

void LevelPlay::close_quit_dialog() {
    dialog_open_ = false;
    pointer_.reset();  // der Klick auf Yes oder No ist kein Befehl
}

LevelPlay::Answer LevelPlay::quit_dialog_input(const PointerInput& p) {
    last_pointer_ = p;
    const bool press = p.left && !dialog_was_left_;
    dialog_was_left_ = p.left;
    if (!dialog_open_ || !press) return Answer::None;
    int ox = 0, oy = 0;
    dialog_origin(ox, oy);
    if (in_dialog_button(p.x - ox, p.y - oy, kYesX)) return Answer::Yes;
    if (in_dialog_button(p.x - ox, p.y - oy, kNoX)) return Answer::No;
    return Answer::None;
}

bool LevelPlay::quit_dialog_button(const std::string& name, int& x, int& y) const {
    if (!dialog_open_ || (name != "YES" && name != "NO")) return false;
    dialog_origin(x, y);
    x += (name == "YES" ? kYesX : kNoX) + kDialogButtonW / 2;
    y += kDialogButtonY + kDialogButtonH / 2;
    return true;
}

void LevelPlay::draw_quit_dialog(Surface& target) {
    int ox = 0, oy = 0;
    dialog_origin(ox, oy);
    const std::string dir = kDialog;
    if (const Sprite* s = sprites_.frame(dir + "AREYOUSURE", 1)) target.blit(*s, ox, oy);
    const int mx = last_pointer_.x - ox, my = last_pointer_.y - oy;
    if (const Sprite* s = sprites_.frame(dir + "YES", in_dialog_button(mx, my, kYesX) ? 2 : 1))
        target.blit(*s, ox + kYesX, oy + kDialogButtonY);
    if (const Sprite* s = sprites_.frame(dir + "NO", in_dialog_button(mx, my, kNoX) ? 2 : 1))
        target.blit(*s, ox + kNoX, oy + kDialogButtonY);
}

std::string LevelPlay::help_string(uint32_t id) {
    load_texts();
    const std::string text = game_text(data_, exe_, id);
    if (text.empty()) log_line("Hilfetext %u fehlt in Gruntz.exe", id);
    return text;
}

void LevelPlay::close_help() {
    if (help_text_.empty()) return;
    help_text_.clear();
    pointer_.reset();  // der schließende Klick ist kein Befehl
}

void LevelPlay::draw_help(Surface& target) {
    // Eigene Gestaltung (das Aussehen im Original ist nicht geprüft): Spielfeld halb abgedunkelt, Text in SMALL.FNT
    // gelb und mittig, umbrochen auf die Spielfeldbreite.
    const int w = play_w(), h = target.height(), left = play_x();
    uint32_t* px = target.pixels();
    for (int y = 0; y < h; ++y)
        for (int x = left; x < left + w && x < target.width(); ++x)
            px[y * target.width() + x] = (px[y * target.width() + x] >> 1) & 0x7F7F7F;
    if (!help_font_) return;
    const std::vector<std::string> lines = wrap_text(*help_font_, help_text_, (std::max)(100, w - 60));
    const int lh = help_font_->height();
    int y = (h - int(lines.size()) * lh) / 2;
    for (const std::string& l : lines) {
        help_font_->draw_centered(target, left + w / 2, y, l, rgb(255, 216, 0), 2);
        y += lh;
    }
}

bool LevelPlay::minimap_rect(MinimapRect& m) const {
    // Rechteck des Originals (FUN_004a3810 und seine Aufrufer): x 500 bis 620 bei 640 Breite, y 5 bis 125. Ganze Pixel
    // je Kachel, höchstens 3, darin mittig. Karten über 121 Kacheln (gibt es nicht) würden verkleinert.
    if (!bar_shown() || bar_->tab() == SideBar::Tab::Game) return false;
    constexpr int kBox = 121, kBoxX = 20, kBoxY = 5;
    const int tw = level_.main_plane().tiles_x, th = level_.main_plane().tiles_y;
    if (tw <= 0 || th <= 0) return false;
    const int whole = (std::min)(3, (std::min)(kBox / tw, kBox / th));
    m.scale = whole >= 1 ? double(whole) : (std::min)(double(kBox) / tw, double(kBox) / th);
    m.w = int(tw * m.scale);
    m.h = int(th * m.scale);
    m.x = bar_x() + kBoxX + kBox / 2 - m.w / 2;
    m.y = kBoxY + kBox / 2 - m.h / 2;
    return true;
}

void LevelPlay::draw_minimap(Surface& target) {
    // Übersichtskarte (Karte 3465): jede Kachel in der festen Farbe ihres Gebiets, gelesen an bekannten Stellen der
    // Gruntz.exe 1.01 (assets/exe_minimap.h, Karte 3493), sonst in der mittleren Farbe ihres Bilds.
    // Gruntz als Kachel in der Teamfarbe, weißer Rahmen um die sichtbaren Kacheln.
    MinimapRect m;
    if (!minimap_rect(m)) return;
    const double s = m.scale;
    const int mw = m.w, mh = m.h, ox = m.x, oy = m.y;
    const int tw = level_.main_plane().tiles_x, th = level_.main_plane().tiles_y;
    uint32_t* px = target.pixels();
    const int W = target.width(), H = target.height();
    if (!minimap_palette_) {
        load_texts();  // liest auch die Exe
        minimap_palette_ = exe_minimap_colors(exe_, area_);
        if (minimap_palette_->empty())
            log_line("Übersichtskarte: keine Farben aus Gruntz.exe 1.01, mittlere Kachelfarbe");
    }
    const std::vector<uint32_t>& palette = *minimap_palette_;
    for (int y = 0; y < mh; ++y) {
        const int ty = int(y / s);
        for (int x = 0; x < mw; ++x) {
            const int sx = ox + x, sy = oy + y;
            if (sx < 0 || sy < 0 || sx >= W || sy >= H) continue;
            const int32_t t = view_->tile(int(x / s), ty);
            px[sy * W + sx] = palette.empty()                        ? view_->tile_color(t)
                              : t >= 0 && size_t(t) < palette.size() ? palette[size_t(t)]
                                                                     : 0;
        }
    }
    const int cell = (std::max)(1, int(s));
    auto tile_box = [&](int tx, int ty, uint32_t c) {
        if (tx >= 0 && ty >= 0 && tx < tw && ty < th)
            target.fill_rect(ox + int(tx * s), oy + int(ty * s), cell, cell, c);
    };
    // Die Fläche 3 x 3 unter dem Fort bleibt im Original schwarz (an Level 1 gesehen).
    for (const TilePos& f : forts_)
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) tile_box(f.x + dx, f.y + dy, rgb(0, 0, 0));
    const std::vector<int32_t> sel = game_.selection();
    for (const GruntPose& p : poses_) {
        GruntInfo g;
        if (game_.grunt(p.id, g) && g.alive)
            tile_box(g.tile.x, g.tile.y,
                     minimap_grunt_color(p.color, std::find(sel.begin(), sel.end(), p.id) != sel.end()));
    }
    // Rahmen um alle angeschnittenen Kacheln, auf die Karte begrenzt.
    const int left_tile = (std::max)(0, cam_x() / Game::kTileSize), top_tile = (std::max)(0, cam_y() / Game::kTileSize);
    const int right_tile = (std::min)(tw - 1, (cam_x() + play_w() - 1) / Game::kTileSize);
    const int bottom_tile = (std::min)(th - 1, (cam_y() + view_h_ - 1) / Game::kTileSize);
    const int rx = ox + int(left_tile * s), ry = oy + int(top_tile * s);
    const int rw = (std::max)(2, ox + int(right_tile * s) + cell - rx),
              rh = (std::max)(2, oy + int(bottom_tile * s) + cell - ry);
    const uint32_t white = rgb(255, 255, 255);
    target.fill_rect(rx, ry, rw, 1, white);
    target.fill_rect(rx, ry + rh - 1, rw, 1, white);
    target.fill_rect(rx, ry, 1, rh, white);
    target.fill_rect(rx + rw - 1, ry, 1, rh, white);
}

BootyStats LevelPlay::booty() const {
    BootyStats b;
    b.level_path = path_;
    b.time_ms = int(game_.time_ms());
    b.coins = game_.coins();
    b.coins_total = totals_.coins;
    const Game::QuestStats q = game_.quest_stats();
    b.secrets = q.secrets;
    b.secrets_total = q.secrets_total;
    b.letters = game_.secret_letters();
    b.letters_total = totals_.letters;
    b.survivors = q.survivors;
    b.tools = q.tools;
    b.toys = q.toys;
    b.powerups = q.powerups;
    b.deaths = deaths_;
    if (game_.is_battle()) {
        b.battle = true;
        b.local_team = game_.local_team();
        for (int t = 0; t < 4; ++t) b.names[t] = team_names_[t];
        for (int t = 0; t < 4; ++t) {
            const Game::BattleTeamInfo i = game_.battle_team(t);
            BootyStats::TeamStats& s = b.teams[t];
            s.in_game = i.in_game;
            s.winner = game_.winner() == t && i.difficulty < 0;
            s.forts = i.forts;
            s.kills = i.kills;
            s.gruntz = i.made;
            s.tools = i.tools;
            s.toys = i.toys;
            s.powerups = i.powerups;
            s.curses = i.curses;
        }
    }
    return b;
}

}  // namespace gruntz
