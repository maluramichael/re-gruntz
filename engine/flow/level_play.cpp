#include "flow/level_play.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "assets/custom_levels.h"
#include "assets/rez_archive.h"
#include "audio/sound_table.h"
#include "core/log.h"
#include "gfx/surface.h"

namespace gruntz {

namespace {
// Bildrand zum Scrollen 8 Pixel (vermutet); die Geschwindigkeit kommt aus den Optionen (vorgegeben 400 Pixel je
// Sekunde).
constexpr int kEdge = 8;
// Stimmen der eigenen Grunts sind Rückmeldung auf Befehle: nie leiser als die Hälfte (eigene Festlegung).
constexpr float kVoiceMinVolume = 0.5f;
// Hilfetext erscheint so lange nach dem Aufheben (Dizgruntled PickupController HELP_DELAY, wie kHelpDelay in game.cpp).
constexpr int64_t kHelpDelayMs = 1160;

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

}  // namespace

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
    if (game_.is_battle()) {
        battle_ =
            battle ? *battle : Game::BattleSetup{};  // Karte 3406: ohne Angabe Mensch gegen drei Computer (normal)
        game_.start_battle(*battle_);
    }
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
             level_label(data, level_path).c_str(), level_.name.c_str(), area_, game_.grunts().size(), totals_.coins,
             totals_.letters, view_->animated_objects());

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

LevelPlay::~LevelPlay() {
    if (hook_ && hook_started_) hook_->level_left(*this);
    if (!sink_) return;
    for (const Ambient& a : ambient_)
        if (a.handle) sink_->stop(a.handle);
    for (const auto& g : grunt_sounds_)
        if (g.second.voice) sink_->stop(g.second.voice);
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
    // After the sounds of this step, with the same rule as draw(). With one step per picture a drawn run keeps the same
    // effects as before. With -speed N (N steps per picture) an effect that ended within a picture is gone for its
    // remaining steps: if it scrolls into view then, the event of its last frame no longer sounds. Only sound changes.
    view_->drop_ended_effects(int32_t(game_.time_ms()));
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
    s.battle = battle_;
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

const std::vector<int32_t>& LevelPlay::group(int n) const {
    static const std::vector<int32_t> none;
    const auto it = groups_.find(n);
    return it == groups_.end() ? none : it->second;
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

// At most one voice per Grunt: the new one replaces the old one (Dizgruntled speak).
void LevelPlay::play_voice(const GameEvent& e) {
    GruntSound& gs = grunt_sounds_[e.grunt_id];
    if (gs.voice) sink_->stop(gs.voice);
    float volume = 0, pan = 0;
    sound_position(e.x, e.y, screen_left(), cam_y(), view_w_, view_h_, volume, pan);
    GruntInfo info;
    if (game_.grunt(e.grunt_id, info) && info.team == game_.local_team()) volume = (std::max)(volume, kVoiceMinVolume);
    gs.voice = volume >= 0.01f ? sink_->play(e.sound, volume, pan, false) : 0;
}

// detail "<loser> <winner>": message FUN_0043f510.
void LevelPlay::announce_conquest(const GameEvent& e) {
    const int loser = e.detail.size() >= 1 ? e.detail[0] - '0' : 0;
    const int winner = e.detail.size() >= 3 ? e.detail[2] - '0' : 0;
    if (loser < 0 || loser >= 4 || winner < 0 || winner >= 4) return;
    notice_ = team_names_[loser] + " was conquered by " + team_names_[winner] + "!";
    notice_until_ms_ = int64_t(e.time_ms) + 5000;
}

void LevelPlay::handle_events() {
    for (const GameEvent& e : game_.take_events()) {
        if (e.only_team >= 0 && e.only_team != game_.local_team()) continue;  // Antwort an ein anderes Team
        if (hook_ && hook_started_) hook_events_.push_back(e);
        switch (e.kind) {
            case GameEventKind::Sound:
                play_at(e.sound, e.x, e.y);
                break;
            case GameEventKind::Voice:
                if (sink_ && !e.sound.empty()) play_voice(e);
                break;
            case GameEventKind::Animation:
                if (!view_->add_effect(e.animation, e.images, e.x, e.y, int32_t(e.time_ms), std::string(), e.on_top))
                    log_line("Effekt nicht ladbar: %s (%s)", e.animation.c_str(), e.images.c_str());
                break;
            case GameEventKind::Conquered:
                announce_conquest(e);
                break;
            case GameEventKind::FortAlert:
                // [Warlordz] NotifyString. The voice has the same volume wherever the camera is (0x0051b9d0).
                notice_ = "ALERT - Your Fort is under attack!";
                notice_until_ms_ = int64_t(e.time_ms) + 5000;
                if (sink_) sink_->play(voice_path(Voice::FortPanic, random()), 1.0f, 0.0f, false);
                break;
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
    if (chat_) chat_->draw(target, chat_area());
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
        draw_dialogs(target);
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
    draw_dialogs(target);
    draw_cursor(target);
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
    lost_dialog_.close();
    if (bar_) bar_->set_lost(false);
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
    b.tools_total = totals_.tools;
    b.toys = q.toys;
    b.toys_total = totals_.toys;
    b.powerups = q.powerups;
    b.powerups_total = totals_.powerups;
    b.won = state() == GameState::Won;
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
