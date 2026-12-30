#include "flow/level_play.h"

#include <algorithm>
#include <cstdlib>

#include "assets/exe_strings.h"
#include "assets/rez_archive.h"
#include "core/file.h"
#include "core/log.h"
#include "game/items.h"
#include "gfx/surface.h"

namespace gruntz {

namespace {
// Bildwechsel des Mauszeigers (vermutet).
constexpr int64_t kCursorFrameMs = 100;
// Grunt-Kamera (Karte 3512): GAME/IMAGEZ/CAMERASPRITE unten rechts im Spielfeld (FUN_00478830).
const char kCameraSprite[] = "GAME/IMAGEZ/CAMERASPRITE";
constexpr int kCameraRightBar = 200, kCameraEdge = 40;
}  // namespace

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

ChatArea LevelPlay::chat_area() const {
    ChatArea a;
    a.x = play_x();
    a.w = play_w();
    a.h = view_h_;
    a.folded = !bar_shown();
    // The original writes notices and chat into one list, here the notices have their own place in the middle.
    if (help_font_ && (!notice_.empty() || !status_.empty())) a.lines_top = 20 + 2 * help_font_->height();
    return a;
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

// PlayView::FinishGame (Gruntz.exe 1.01, 0x004d6470): what Esc would close goes, the side bar comes back and shows the
// Game page.
void LevelPlay::open_lost_dialog() {
    while (close_overlay()) {
    }
    pointer_.reset();
    if (bar_) {
        if (!bar_shown()) set_bar_pos(bar_->restore_pos());
        bar_->set_tab(SideBar::Tab::Game);
        bar_->set_lost(true);
    }
    lost_dialog_.open(game_.lost_reason(), game_.is_battle(), last_pointer_);
}

LostDialog::Choice LevelPlay::lost_dialog_input(const PointerInput& p, const std::vector<int>& keys) {
    last_pointer_ = p;
    return lost_dialog_.input(p, keys, lost_dialog_area());
}

bool LevelPlay::lost_dialog_button(const std::string& name, int& x, int& y) const {
    return lost_dialog_.button_center(name, lost_dialog_area(), x, y);
}

void LevelPlay::draw_dialogs(Surface& target) {
    if (lost_dialog()) lost_dialog_.draw(target, sprites_, lost_dialog_area());
    if (dialog_open_) draw_quit_dialog(target);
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

}  // namespace gruntz
