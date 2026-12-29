// The JOIN page: name, address and the list of open games. The list changes while the player looks at it, so every row
// has a fixed place, and the highlighted entry stays the same game.
#include <algorithm>
#include <cstdlib>

#include "frontend/button.h"
#include "frontend/font.h"
#include "frontend/frontend.h"

namespace gruntz {

namespace {

constexpr bool kEnabled = true;
constexpr int kFieldTop = 88, kFieldStep = 37;
constexpr int kListTop = 204, kListStep = 23;
constexpr size_t kRows = 8;  // with more games the last row is MORE
constexpr int kBackTop = 390;

size_t games_on_page(size_t total, size_t rows) {
    return total > rows ? rows - 1 : rows;
}

}  // namespace

void Frontend::set_net_games(const NetGamesView& v) {
    if (net_games_ == v) return;
    const auto id_of = [this](int index) { return index < 0 ? std::string() : buttons_[size_t(index)].id; };
    const std::string hover = id_of(hover_), pressed = id_of(pressed_);
    net_games_ = v;
    if (state_ != State::Menu || page_ != Page::NetJoin) return;
    layout_page();
    hover_ = button_index(hover);
    pressed_ = button_index(pressed);
}

int Frontend::button_index(const std::string& id) const {
    const auto at = std::find_if(buttons_.begin(), buttons_.end(), [&id](const Button& b) { return b.id == id; });
    return at == buttons_.end() || !at->enabled ? -1 : int(at - buttons_.begin());
}

void Frontend::layout_join() {
    add_text_button("NAME", "NAME: " + net_name_, kEnabled);
    add_text_button("ADDRESS", "ADDRESS: " + net_address_, kEnabled);
    add_text_button("CONNECT", "CONNECT", !net_address_.empty());
    // A long message at the bottom moves BACK up and takes the place of the last rows.
    const size_t more_lines = (std::max)(net_status_lines().size(), size_t(1)) - 1;
    const size_t rows = kRows - (std::min)(more_lines, kRows - 2);
    int y = kFieldTop;
    for (Button& b : buttons_) {
        b.r.y = y;
        y += kFieldStep;
    }

    const std::vector<NetGamesView::Game>& games = net_games_.games;
    if (net_games_first_ >= games.size()) net_games_first_ = 0;
    const size_t end = (std::min)(games.size(), net_games_first_ + games_on_page(games.size(), rows));
    y = kListTop;
    for (size_t i = net_games_first_; i < end; ++i, y += kListStep)
        add_list_button("GAME" + std::to_string(games[i].id), games[i].text, games[i].open, y);
    if (games.size() > rows) add_list_button("MORE", "MORE GAMES", kEnabled, kListTop + int(rows - 1) * kListStep);
    net_games_shown_ = end - net_games_first_;

    add_button("BACK", kEnabled);
    if (!buttons_.empty() && buttons_.back().id == "BACK")
        buttons_.back().r.y = kBackTop - int(more_lines) * kStatusLine;
    for (Button& b : buttons_) b.r.x = (kScreenW - b.r.w) / 2;
}

void Frontend::add_list_button(const std::string& id, const std::string& text, bool enabled, int y) {
    if (!font_small_) return;
    Button b;
    b.id = id;
    b.text = text;
    b.enabled = enabled;
    b.small = true;
    b.r = Rect{0, y, font_small_->text_width(text), font_small_->height()};
    buttons_.push_back(b);
}

void Frontend::click_join(const std::string& id, FrontendResult& r) {
    if (id == "CONNECT") {
        r.action = FrontendResult::Action::JoinGame;
        r.level_path = net_address_;
    } else if (id == "MORE") {
        net_games_first_ += net_games_shown_;
        net_message_.clear();
        layout_page();
    } else if (id.compare(0, 4, "GAME") == 0) {
        r.action = FrontendResult::Action::JoinListed;
        r.game = uint32_t(std::strtoul(id.c_str() + 4, nullptr, 10));
    }
}

}  // namespace gruntz
