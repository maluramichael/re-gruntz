#include "flow/level_play.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "assets/rez_archive.h"
#include "core/log.h"
#include "game/items.h"
#include "gfx/surface.h"

namespace gruntz {

namespace {
// Zielmarke beim Befehl (Dizgruntled game/CommandController.ts): ANI und Lichtbilder.
const char kTargetAni[] = "GAME/ANIZ/TARGETCURSOR";
const char kTargetImages[] = "GAME/IMAGEZ/LIGHTING/TARGETCURSOR";
// Zeit für den Doppelklick auf einen Erschaffungspunkt (vermutet; 500 ms ist die Vorgabe von Windows).
constexpr int64_t kDoubleClickMs = 500;
// Ton beim Öffnen und Schließen eines Side Tabs.
const char kSideTabSound[] = "GAME/SOUNDZ/STATZTABTOGGLE.WAV";
}  // namespace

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
    if (dialog_open_ || lost_dialog() || sel.size() != 1 || !game_.grunt(sel.front(), g)) return hand;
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

}  // namespace gruntz
