#include "flow/level_play.h"

#include <algorithm>

#include "flow/keys.h"

namespace gruntz {

// Tastenbelegung nach der Hilfe "Hot Keyz" (Karte 3442, 3512). Enter (Chat, nur im Netzspiel) nimmt schon
// session_chat.cpp. Alt+F4 erledigt Windows. Für [ ] - + prüft das Original die Zeichen aus WM_CHAR (FUN_004cbb20: '['
// ']' '-' '+' '='), das tut hier Window::take_keys; BracketLeft bis Plus stehen für diese Zeichen.
void LevelPlay::handle_ctrl_key(int k) {
    if (k == 'M')
        requests_.push_back("music");
    else if (k == 'S')
        requests_.push_back("sfx");
    else if (k == 'V')
        requests_.push_back("voice");
    else if (k == 'C') {
        // Centre like C; the Grunt camera only with exactly one selected Grunt (FUN_0047ce60).
        center_on_selection();
        const std::vector<int32_t> sel = game_.selection();
        if (sel.size() == 1) start_grunt_cam(sel.front());
    } else if (k == key::Space) {
        map_points_.emplace_back(cam_x() + play_w() / 2, cam_y() + view_h_ / 2);
        map_point_ = int(map_points_.size()) - 1;
    } else if (k >= '1' && k <= '9')
        assign_group(k - '0');
}

// The number pad keys pick up the chips of the Grunt machine, slot by slot.
void LevelPlay::grab_machine_slot(int k) {
    static const int kGrab[12] = {key::Num1, key::Num4,      key::Num7, key::NumLock, key::Num2, key::Num5,
                                  key::Num8, key::NumDivide, key::Num3, key::Num6,    key::Num9, key::NumMultiply};
    for (int i = 0; i < 12; ++i)
        if (k == kGrab[i]) {
            const std::vector<std::string> slots = game_.machine_slots();
            // As when dragging with the mouse: only once the chip lies in its place (1000 ms after falling in).
            if (!slots[size_t(i)].empty() && game_.time_ms() - game_.machine_slot_time(i) >= 1000) {
                grab_slot_ = i;
                grab_baked_ = false;
            }
        }
}

void LevelPlay::handle_keys(const LevelInput& in) {
    for (const int k : in.keys) {
        if (in.ctrl) {
            handle_ctrl_key(k);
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
            grab_machine_slot(k);
        }
    }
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

}  // namespace gruntz
