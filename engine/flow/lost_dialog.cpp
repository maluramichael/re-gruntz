#include "flow/lost_dialog.h"

#include <algorithm>

#include "gfx/surface.h"
#include "scene/sprite_cache.h"

namespace gruntz {

namespace {
constexpr char kPictures[] = "GAME/IMAGEZ/STATUSBAR/TABZ/DIALOG";
constexpr int kMissionFailed = 2;  // picture of MISSIONSTATUS, 1 is "Mission Succeeded!"
// Upper left corners from the middle of the playfield. The sizes are those of the pictures.
constexpr int kBoxX = -142, kBoxY = -72, kStatusY = -49, kReasonX = -124, kReasonY = -17;
constexpr int kButtonY = 23, kButtonW = 112, kButtonH = 28;

struct Button {
    const char* name;
    const char* picture;
    int x;
    bool battle;
    LostDialog::Choice choice;
};
constexpr Button kButtons[] = {{"REPLAY", "/REPLAYLEVEL", -125, false, LostDialog::Choice::Replay},
                               {"QUIT", "/QUITTOMAINMENU", 0, false, LostDialog::Choice::Quit},
                               {"STATZ", "/STATZ", -57, true, LostDialog::Choice::Statz}};

// The original halves the last pixel, not the size.
int mid_x(const LostDialog::Area& a) {
    return a.x + (a.w - 1) / 2;
}
int mid_y(const LostDialog::Area& a) {
    return (a.h - 1) / 2;
}

bool hit(const Button& b, const LostDialog::Area& area, const PointerInput& p) {
    const int x = p.x - mid_x(area) - b.x, y = p.y - mid_y(area) - kButtonY;
    return x >= 0 && x < kButtonW && y >= 0 && y < kButtonH;
}
}  // namespace

void LostDialog::open(LostReason reason, bool battle, const PointerInput& p) {
    reason_ = reason;
    battle_ = battle;
    was_left_ = p.left;  // a button still held down from the level chooses nothing
    pointer_ = p;
}

LostDialog::Choice LostDialog::input(const PointerInput& p, const std::vector<int>& keys, const Area& area) {
    pointer_ = p;
    const bool press = p.left && !was_left_;
    was_left_ = p.left;
    if (!is_open()) return Choice::None;
    for (const Button& b : kButtons)
        if (press && b.battle == battle_ && hit(b, area, p)) return b.choice;
    if (battle_) return Choice::None;
    // Q and S as in the original, S has no button there either. R is the restart key of the session.
    const auto pressed = [&](int code) { return std::find(keys.begin(), keys.end(), code) != keys.end(); };
    if (pressed('Q')) return Choice::Quit;
    if (pressed('S')) return Choice::Statz;
    return Choice::None;
}

bool LostDialog::button_center(const std::string& name, const Area& area, int& x, int& y) const {
    if (!is_open()) return false;
    for (const Button& b : kButtons) {
        if (b.battle != battle_ || name != b.name) continue;
        x = mid_x(area) + b.x + kButtonW / 2;
        y = mid_y(area) + kButtonY + kButtonH / 2;
        return true;
    }
    return false;
}

void LostDialog::draw(Surface& target, SpriteCache& sprites, const Area& area) const {
    const std::string dir = kPictures;
    const auto put = [&](const std::string& set, int frame, int x, int y) {
        if (const Sprite* s = sprites.frame(set, frame)) target.blit(*s, mid_x(area) + x, mid_y(area) + y);
    };
    put(dir, 1, kBoxX, kBoxY);
    put(dir + "/MISSIONSTATUS", kMissionFailed, kBoxX, kStatusY);
    put(dir + "/REASON", int(reason_), kReasonX, kReasonY);
    for (const Button& b : kButtons)
        if (b.battle == battle_) put(dir + b.picture, hit(b, area, pointer_) ? 2 : 1, b.x, kButtonY);
}

}  // namespace gruntz
