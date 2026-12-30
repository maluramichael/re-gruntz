#include "flow/chat.h"

#include <algorithm>
#include <exception>
#include <vector>

#include "assets/rez_archive.h"
#include "core/file.h"
#include "core/log.h"
#include "frontend/font.h"
#include "gfx/surface.h"

namespace gruntz {

namespace {

// The oldest line goes after 5 s, after 3 s while four or more stand there (0x00421cd0, called with 5000 and 3000).
constexpr int kLineMs = 5000, kCrowdedLineMs = 3000;
constexpr size_t kCrowded = 4;
constexpr int kCaretMs = 200;  // on and off, 0x00421e70

// The box (0x00420f50, 0x00420540): its picture has two sizes, the second one is for the folded side bar.
const char kBoxPicture[] = "GAME/IMAGEZ/CHATBOX";
constexpr int kBoxHeight = 66, kPictureMidY = 32;
constexpr int kBoxWidth = 480, kWideBoxWidth = 640;
constexpr int kTextX = 76, kTextMidY = 49;
constexpr int kTextWidth = 379, kWideTextWidth = 539;
// Its outline for the mouse: the round picture on the left and the bar (0x00421150).
constexpr int kKnobSize = 64, kBarHeight = 32;

// Colours of the four teams for text (0x004222b0): orange, green, blue, red.
uint32_t seat_color(int seat) {
    switch (seat) {
        case 0:
            return rgb(255, 128, 0);
        case 1:
            return rgb(0, 255, 0);
        case 2:
            return rgb(0, 0, 255);
        case 3:
            return rgb(255, 0, 0);
        default:
            return rgb(255, 255, 255);
    }
}

bool wide_box(const ChatArea& a) {
    return a.folded && a.w >= kWideBoxWidth;
}

// The end of a text that is too long for the field.
std::string tail(const BitmapFont& font, std::string text, int width) {
    while (!text.empty() && font.text_width(text) > width) text.erase(text.begin());
    return text;
}

}  // namespace

Chat::Chat(const GameData& data) : data_(data), sprites_(data) {}

Chat::~Chat() = default;

void Chat::open() {
    open_ = true;
    typed_.clear();
    caret_ms_ = 0;
}

void Chat::close() {
    open_ = false;
    typed_.clear();
}

std::string Chat::type(const std::string& text, size_t backspaces, bool enter) {
    if (!open_) return {};
    typed_ += text.substr(0, kMaxTyped - typed_.size());
    typed_.resize(typed_.size() - (std::min)(typed_.size(), backspaces));
    if (!enter || typed_.empty()) return {};
    const std::string line = typed_;
    close();
    return line;
}

void Chat::add(const std::string& name, const std::string& text, int seat) {
    if (lines_.empty()) line_ms_ = 0;
    lines_.push_back({name + ": " + text, seat});
    if (lines_.size() > kMaxLines) lines_.pop_front();
}

void Chat::update(int ms) {
    caret_ms_ = (caret_ms_ + ms) % (2 * kCaretMs);
    if (lines_.empty()) return;
    line_ms_ += ms;
    if (line_ms_ < (lines_.size() < kCrowded ? kLineMs : kCrowdedLineMs)) return;
    lines_.pop_front();
    line_ms_ = 0;
}

bool Chat::covers(const ChatArea& area, int px, int py) const {
    const int x = px - area.x, from_bottom = area.y + area.h - py;
    if (!open_ || x < 0 || from_bottom <= 0) return false;
    if (x < kKnobSize) return from_bottom <= kKnobSize;
    return x < (wide_box(area) ? kWideBoxWidth : kBoxWidth) && from_bottom <= kBarHeight;
}

void Chat::draw(Surface& target, const ChatArea& area) {
    if (font_wanted_) {
        font_wanted_ = false;
        try {
            // The original writes with Arial of 12 pixels, which not every system has.
            font_ = std::make_unique<BitmapFont>(BitmapFont::load(path_join(data_.folder(), "TINY.FNT")));
        } catch (const std::exception& ex) {
            log_line("Chat: font is missing: %s", ex.what());
        }
    }
    if (font_) draw_lines(target, area);
    if (open_) {
        draw_box(target, area);
    } else if (area.page && font_) {
        const std::string hint = "Enter: chat";
        font_->draw(target, area.x + area.w - 5 - font_->text_width(hint), area.y + area.h - 27, hint,
                    rgb(255, 255, 0));
    }
}

void Chat::draw_lines(Surface& target, const ChatArea& area) const {
    constexpr int kMargin = 4;
    int y = area.y + area.lines_top + kMargin;
    for (const Line& line : lines_)
        for (const std::string& row : wrap_text(*font_, line.text, area.w - 2 * kMargin)) {
            if (area.page) target.fill_rect(area.x, y, area.w, font_->height(), rgb(24, 16, 12));
            font_->draw_shadowed(target, area.x + kMargin, y, row, seat_color(line.seat), 1);
            y += font_->height();
        }
}

void Chat::draw_box(Surface& target, const ChatArea& area) {
    const bool wide = wide_box(area);
    const int width = wide ? kWideBoxWidth : kBoxWidth, top = area.y + area.h - kBoxHeight;
    if (const Sprite* box = sprites_.frame(kBoxPicture, wide ? 2 : 1))
        target.blit_anchored(*box, area.x + width / 2, top + kPictureMidY);
    else
        target.fill_rect(area.x, area.y + area.h - kBarHeight, (std::min)(width, area.w), kBarHeight,
                         rgb(200, 200, 200));
    if (!font_) return;
    const int room = (std::min)(wide ? kWideTextWidth : kTextWidth, area.w - kTextX);
    const std::string text = tail(*font_, typed_, room);
    font_->draw(target, area.x + kTextX, top + kTextMidY - font_->height() / 2, text, rgb(0, 0, 0));
    if (caret_ms_ < kCaretMs)
        target.fill_rect(area.x + kTextX + font_->text_width(text), top + kTextMidY - 6, 2, 12, rgb(0, 0, 0));
}

}  // namespace gruntz
