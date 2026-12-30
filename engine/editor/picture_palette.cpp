#include "editor/picture_palette.h"

#include <algorithm>

#include "frontend/font.h"
#include "gfx/surface.h"

namespace gruntz {
namespace {

constexpr int kTitleHeight = 18, kGap = 1, kMargin = 4;
constexpr uint32_t kTitleColor = rgb(255, 216, 96), kBox = rgb(44, 48, 60), kSelected = rgb(255, 255, 255);

// 0 to 255.
int opacity(const Sprite& s, size_t pixel) {
    if (!s.alpha.empty()) return s.alpha[pixel];
    return s.opaque[pixel] ? 255 : 0;
}

uint32_t mixed(uint32_t below, uint32_t above, int opacity) {
    const auto part = [&](int shift) {
        const int a = int((above >> shift) & 0xFF), b = int((below >> shift) & 0xFF);
        return uint32_t(b + (a - b) * opacity / 255) << shift;
    };
    return part(16) | part(8) | part(0);
}

struct Box {
    int x = 0, y = 0, size = 0;
};

// In the middle of the box, made smaller when it does not fit.
void draw_fitted(Surface& target, const Sprite& s, const Box& box) {
    const int longest = (std::max)(s.width, s.height);
    if (longest <= 0) return;
    const int size = (std::min)(box.size, longest);
    const int w = (std::max)(1, s.width * size / longest), h = (std::max)(1, s.height * size / longest);
    const int left = box.x + (box.size - w) / 2, top = box.y + (box.size - h) / 2;
    const bool light = s.brighten || s.darken;
    for (int y = (std::max)(0, -top); y < h && top + y < target.height(); ++y)
        for (int x = (std::max)(0, -left); x < w && left + x < target.width(); ++x) {
            const size_t from = size_t(y * s.height / h) * size_t(s.width) + size_t(x * s.width / w);
            uint32_t& to = target.pixels()[size_t(top + y) * size_t(target.width()) + size_t(left + x)];
            to = mixed(to, light ? (s.brighten ? rgb(255, 255, 255) : 0) : s.pixels[from], opacity(s, from));
        }
}

}  // namespace

PicturePalette::PicturePalette(const std::vector<Group>& groups, int width, int cell) : cell_(cell) {
    const int columns = (std::max)(1, (width - 2 * kMargin + kGap) / (cell + kGap));
    int y = 0;
    for (const Group& g : groups) {
        if (g.items.empty()) continue;
        titles_.push_back({g.title, y});
        y += kTitleHeight;
        for (size_t i = 0; i < g.items.size(); ++i) {
            const int column = int(i) % columns, row = int(i) / columns;
            cells_.push_back({g.items[i], kMargin + column * (cell + kGap), y + row * (cell + kGap)});
        }
        y += (int(g.items.size()) + columns - 1) / columns * (cell + kGap) + kMargin;
    }
    full_height_ = y;
}

std::optional<size_t> PicturePalette::at(int x, int y) const {
    const int down = y + scrolled_;
    const auto hit = std::find_if(cells_.begin(), cells_.end(), [&](const Cell& c) {
        return x >= c.x && x < c.x + cell_ && down >= c.y && down < c.y + cell_;
    });
    if (hit == cells_.end()) return std::nullopt;
    return size_t(hit - cells_.begin());
}

void PicturePalette::middle_of(size_t item, int& x, int& y) const {
    x = cells_[item].x + cell_ / 2;
    y = cells_[item].y + cell_ / 2 - scrolled_;
}

void PicturePalette::select(size_t item, int height) {
    if (item >= cells_.size()) return;
    selected_ = item;
    const int top = cells_[item].y;
    if (top < scrolled_ || top + cell_ > scrolled_ + height) scroll(top - height / 2 - scrolled_, height);
}

void PicturePalette::scroll(int pixels, int height) {
    scrolled_ = (std::max)(0, (std::min)(scrolled_ + pixels, full_height_ - height));
}

void PicturePalette::draw(Surface& target, const BitmapFont& font, const PanelArea& area) const {
    const auto seen = [&](int top, int size) { return top + size > scrolled_ && top < scrolled_ + area.height; };
    for (const Title& t : titles_)
        if (seen(t.y, kTitleHeight))
            font.draw(target, area.x + kMargin, area.y + t.y - scrolled_ + 1, t.text, kTitleColor);
    for (size_t i = 0; i < cells_.size(); ++i) {
        const Cell& c = cells_[i];
        if (!seen(c.y, cell_)) continue;
        const int left = area.x + c.x, top = area.y + c.y - scrolled_;
        if (selected_ == i) target.fill_rect(left - 2, top - 2, cell_ + 4, cell_ + 4, kSelected);
        target.fill_rect(left, top, cell_, cell_, kBox);
        if (c.item.picture) draw_fitted(target, *c.item.picture, {left, top, cell_});
    }
}

}  // namespace gruntz
