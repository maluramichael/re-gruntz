// The keys of the chat in a network game (GRU-7631): Enter opens the line in the lobby and in the level, and while it
// is open nothing typed reaches the menu or the hotkeys of the level.
#include <algorithm>

#include "audio/sound_table.h"
#include "flow/keys.h"
#include "flow/session.h"

namespace gruntz {

std::optional<ChatArea> Session::chat_area() const {
    if (!match_ || !match_->can_chat() || net_finished_ || frontend_.over_level()) return std::nullopt;
    if (level_) {
        if (level_->quit_dialog()) return std::nullopt;
        return level_->chat_area();
    }
    if (frontend_.state() != Frontend::State::Menu || frontend_.page() != Frontend::Page::NetLobby) return std::nullopt;
    ChatArea page;
    page.x = (width_ - kFrontendW) / 2;
    page.y = (height_ - kFrontendH) / 2;
    page.w = kFrontendW;
    page.h = kFrontendH;
    page.page = true;
    return page;
}

SessionInput Session::take_chat_input(SessionInput in) {
    const std::optional<ChatArea> area = chat_area();
    if (!area) {
        chat_.close();
    } else if (chat_.is_open()) {
        const bool enter = std::count(in.keys.begin(), in.keys.end(), key::Enter) > 0;
        const size_t backspaces = size_t(std::count(in.keys.begin(), in.keys.end(), key::Back));
        if (chat_.covers(*area, in.pointer.x, in.pointer.y)) in.pointer.left = in.pointer.right = false;
        // With Ctrl it is a hotkey, not a character.
        const std::string line = chat_.type(in.ctrl ? std::string() : in.text, backspaces, enter);
        if (!line.empty()) match_->chat(line);
        if (in.escape) {
            chat_.close();
            input_armed_ = false;  // the same Esc must not open the question whether to quit
        }
        in.keys.clear();
        in.ctrl = in.escape = in.pause = in.restart = in.checkpoint = false;
        chat_keys_down_ = true;
    } else if (std::count(in.keys.begin(), in.keys.end(), key::Enter) > 0 && (level_ || !frontend_.picked_by_key())) {
        chat_.open();
        in.keys.clear();
    }
    // T and Y count as long as they are down: one still down from typing is none for the level.
    if (!in.tool_key && !in.toy_key && !chat_.is_open()) chat_keys_down_ = false;
    if (chat_keys_down_) in.tool_key = in.toy_key = false;
    return in;
}

void Session::take_chat_lines(int ms) {
    chat_.update(ms);
    for (const net::ChatLine& line : match_->take_chat()) {
        chat_.add(line.name, line.text, line.seat);
        // The original plays the sound for the lines of others, and only in the level (0x004b9740).
        if (sink_ && level_ && line.seat != match_->seat()) sink_->play(sound::kChat, 1.0f, 0.0f, false);
    }
}

}  // namespace gruntz
