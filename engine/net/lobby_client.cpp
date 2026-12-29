#include "net/lobby_client.h"

#include <algorithm>
#include <random>
#include <utility>

#include "net/protocol.h"

namespace gruntz::net {

namespace {

constexpr int kAnswerWithinMs = 1000;  // then the question is asked again
constexpr int kSilentAfter = 4;        // questions without an answer
constexpr int kSilentPauseMs = 5000;   // between two questions to a silent server
constexpr int kListEveryMs = 3000;
constexpr uint16_t kMaxPages = 64;                  // the server keeps at most 512 games, 8 on a page
constexpr int kMinRefreshS = 2, kMaxRefreshS = 20;  // limits for what the server asks for
constexpr int kMaxPacketsPerUpdate = 64;

uint32_t new_nonce() {
    return uint32_t(std::random_device{}());
}

// Only host and server know the key: who has it can remove the game from the list.
uint64_t new_key() {
    return uint64_t(new_nonce()) << 32 | new_nonce();
}

bool can_connect(const ListingEntry& e) {
    return e.ip != 0 && tcp_port_of(e.game_version) != 0 && protocol_of(e.game_version) == kProtocolVersion;
}

}  // namespace

void LobbyClient::browse(bool on) {
    if (on == browsing_) return;
    browsing_ = on;
    page_question_.reset();
    gathering_.clear();
    games_.clear();
    page_ = 0;
    next_list_ = 0;
}

void LobbyClient::offer(const SessionInfo& game) {
    const uint64_t key = game_ ? game_->key : new_key();
    game_ = game;
    game_->key = key;
    report_question_.reset();  // an answer to the old state must not hold up the new one
    next_report_ = 0;
}

void LobbyClient::withdraw() {
    // Without an answer to wait for: if it gets lost, the server forgets the game after 30 s.
    if (game_) server_->send(encode_unregister(new_nonce(), game_->key));
    game_.reset();
    report_question_.reset();
    listed_ = false;
}

void LobbyClient::update(int ms) {
    now_ += (std::max)(0, ms);
    for (int i = 0; i < kMaxPacketsPerUpdate; ++i) {
        const std::optional<Bytes> packet = server_->receive();
        if (!packet) break;
        handle(*packet);
    }
    if (browsing_ && now_ >= next_list_) ask_for_page();
    if (game_ && now_ >= next_report_) report_game();
}

const LobbyClient::Question* LobbyClient::due(std::optional<Question>& question) {
    const int pause = state_ == State::Silent ? kSilentPauseMs : kAnswerWithinMs;
    if (question && now_ - question->asked < pause) return nullptr;
    if (!question) question = Question{new_nonce(), 0, 0};
    if (question->tries >= kSilentAfter) {
        state_ = State::Silent;
        games_.clear();  // nobody knows whether they are still there
        listed_ = false;
    }
    question->asked = now_;
    ++question->tries;
    return &*question;
}

void LobbyClient::ask_for_page() {
    if (const Question* q = due(page_question_)) server_->send(encode_list(q->nonce, page_));
}

void LobbyClient::report_game() {
    if (!game_) return;
    if (const Question* q = due(report_question_)) server_->send(encode_register(q->nonce, *game_));
}

void LobbyClient::handle(const Bytes& packet) {
    ByteReader reader(packet.data(), packet.size());
    LobbyHeader header;
    if (!read_lobby_header(reader, &header)) return;
    const auto answers = [&header](const std::optional<Question>& q) { return q && q->nonce == header.nonce; };
    if (header.type == LobbyMsg::Listing && answers(page_question_)) {
        take_page(reader);
    } else if (header.type == LobbyMsg::Registered && answers(report_question_)) {
        RegisteredMsg msg;
        if (!decode_registered(reader, &msg)) return;
        state_ = State::Online;
        report_question_.reset();
        listed_ = true;
        id_ = msg.id;
        next_report_ = now_ + int64_t(std::clamp(int(msg.refresh_seconds), kMinRefreshS, kMaxRefreshS)) * 1000;
    } else if (header.type == LobbyMsg::Refused && answers(report_question_)) {
        state_ = State::Online;
        report_question_.reset();
        listed_ = false;
        next_report_ = now_ + int64_t(kMaxRefreshS) * 1000;
    }
}

void LobbyClient::take_page(ByteReader& reader) {
    ListingMsg msg;
    if (!decode_listing(reader, &msg) || msg.page != page_) return;
    state_ = State::Online;
    page_question_.reset();
    for (ListingEntry& e : msg.entries) {
        if (!can_connect(e)) continue;
        e.name = clean_session_name(e.name);
        gathering_.push_back(std::move(e));
    }
    if (++page_ < (std::min)(msg.pages, kMaxPages)) return;
    games_ = std::exchange(gathering_, {});
    page_ = 0;
    next_list_ = now_ + kListEveryMs;
}

}  // namespace gruntz::net
