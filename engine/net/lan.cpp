#include "net/lan.h"

#include <algorithm>
#include <random>
#include <utility>

#include "core/background.h"
#include "net/lobby_client.h"
#include "net/protocol.h"

namespace gruntz::net {

namespace {

constexpr int kAskEveryMs = 1000;
constexpr int kForgetAfterMs = 3500;  // three questions without an answer
constexpr size_t kMaxGames = 32;      // anyone in the network can answer
constexpr int kMaxPacketsPerUpdate = 64;
constexpr uint32_t kThisComputer = 0x7f000001u;

uint32_t random_number() {
    return uint32_t(std::random_device{}());
}

}  // namespace

std::unique_ptr<LanHost> LanHost::open(uint16_t port, std::string& error) {
    std::unique_ptr<UdpSocket> socket = udp_open(port, Reach::Network, error);
    if (!socket) return nullptr;
    return std::unique_ptr<LanHost>(new LanHost(std::move(socket)));
}

LanHost::LanHost(std::unique_ptr<UdpSocket> socket) : socket_(std::move(socket)), token_(random_number()) {}

void LanHost::update(const SessionInfo& game, uint32_t lobby_id) {
    for (int i = 0; i < kMaxPacketsPerUpdate; ++i) {
        const std::optional<Datagram> packet = socket_->receive();
        if (!packet) return;
        ByteReader reader(packet->data.data(), packet->data.size());
        LobbyHeader header;
        // A question is at least as long as on the lobby server, so the answer is not worth a forged sender.
        if (packet->data.size() < kListRequestBytes || !read_lobby_header(reader, &header) ||
            header.type != LobbyMsg::List)
            continue;
        ListingEntry e;
        e.id = lobby_id;
        e.ip = token_;
        e.players = game.players;
        e.max_players = game.max_players;
        e.mode = game.mode;
        e.game_version = game.game_version;
        e.name = game.name;
        ListingMsg answer;
        answer.total = 1;
        answer.entries.push_back(std::move(e));
        socket_->send_to(packet->addr, encode_listing(header.nonce, answer));
    }
}

std::unique_ptr<LanSearch> LanSearch::open(uint16_t port, std::string& error) {
    std::unique_ptr<UdpSocket> socket = udp_open(0, Reach::Network, error);
    if (!socket) return nullptr;
    std::vector<NetAddress> everyone;
    if (background_mode())
        everyone.push_back({kThisComputer, port});
    else
        for (const uint32_t ip : broadcast_addresses()) everyone.push_back({ip, port});
    return std::unique_ptr<LanSearch>(new LanSearch(std::move(socket), std::move(everyone)));
}

LanSearch::LanSearch(std::unique_ptr<UdpSocket> socket, std::vector<NetAddress> everyone)
    : socket_(std::move(socket)), everyone_(std::move(everyone)), nonce_(random_number()) {}

void LanSearch::update(int ms) {
    now_ += (std::max)(0, ms);
    for (int i = 0; i < kMaxPacketsPerUpdate; ++i) {
        const std::optional<Datagram> packet = socket_->receive();
        if (!packet) break;
        take(*packet);
    }
    for (size_t i = games_.size(); i-- > 0;) {
        if (now_ - heard_[i].at < kForgetAfterMs) continue;
        games_.erase(games_.begin() + std::ptrdiff_t(i));
        heard_.erase(heard_.begin() + std::ptrdiff_t(i));
    }
    if (now_ < next_question_) return;
    next_question_ = now_ + kAskEveryMs;
    for (const NetAddress& to : everyone_) socket_->send_to(to, encode_list(nonce_, 0));
}

void LanSearch::take(const Datagram& answer) {
    ByteReader reader(answer.data.data(), answer.data.size());
    LobbyHeader header;
    if (!read_lobby_header(reader, &header) || header.type != LobbyMsg::Listing || header.nonce != nonce_) return;
    ListingMsg msg;
    if (!decode_listing(reader, &msg) || msg.entries.size() != 1) return;
    ListingEntry e = std::move(msg.entries.front());
    if (tcp_port_of(e.game_version) == 0 || protocol_of(e.game_version) != kProtocolVersion) return;

    const uint32_t token = e.ip;
    const auto known = std::find_if(heard_.begin(), heard_.end(), [token](const Heard& h) { return h.token == token; });
    const size_t at = size_t(known - heard_.begin());
    if (known == heard_.end()) {
        if (games_.size() >= kMaxGames) return;
        games_.emplace_back();
        games_.back().entry.id = next_id_++;
        heard_.push_back({token, 0});
    }
    Game& game = games_[at];
    game.lobby_id = e.id;
    e.id = game.entry.id;
    e.ip = answer.addr.ip;
    e.name = clean_session_name(e.name);
    game.entry = std::move(e);
    heard_[at].at = now_;
}

}  // namespace gruntz::net
