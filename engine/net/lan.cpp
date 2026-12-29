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
constexpr int kForgetAfterMs = 12000;  // a poor Wi-Fi loses everything for up to 10 s
constexpr size_t kMaxAskers = 16;
constexpr size_t kMaxGames = 32;  // anyone in the network can answer
constexpr int kMaxPacketsPerUpdate = 64;
constexpr uint32_t kThisComputer = 0x7f000001u;

uint32_t random_number() {
    return uint32_t(std::random_device{}());
}

std::string player_of(const std::string& session_name) {
    return session_name.substr(0, session_name.find(','));
}

}  // namespace

bool same_game(const LanSearch::Game& game, const ListingEntry& listed) {
    return game.lobby_id == listed.id && game.entry.game_version == listed.game_version &&
           player_of(game.entry.name) == player_of(listed.name);
}

std::unique_ptr<LanHost> LanHost::open(uint16_t port, std::string& error) {
    std::unique_ptr<UdpSocket> socket = udp_open(port, Reach::Network, error);
    if (!socket) return nullptr;
    return std::unique_ptr<LanHost>(new LanHost(std::move(socket)));
}

LanHost::LanHost(std::unique_ptr<UdpSocket> socket) : socket_(std::move(socket)), token_(random_number()) {}

LanHost::~LanHost() {
    for (const Asker& a : askers_) socket_->send_to(a.addr, encode_listing(a.nonce, ListingMsg()));
}

void LanHost::remember(const Asker& asker) {
    askers_.erase(std::remove_if(askers_.begin(), askers_.end(),
                                 [&asker](const Asker& a) {
                                     return a.addr.ip == asker.addr.ip && a.addr.port == asker.addr.port;
                                 }),
                  askers_.end());
    if (askers_.size() >= kMaxAskers) askers_.erase(askers_.begin());
    askers_.push_back(asker);
}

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
        remember({packet->addr, header.nonce});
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

void LanSearch::update(int ms, const std::vector<ListingEntry>& listed) {
    now_ += (std::max)(0, ms);
    for (int i = 0; i < kMaxPacketsPerUpdate; ++i) {
        const std::optional<Datagram> packet = socket_->receive();
        if (!packet) break;
        take(*packet);
    }
    for (size_t i = games_.size(); i-- > 0;) {
        const Game& game = games_[i];
        if (now_ - heard_[i].at >= kForgetAfterMs &&
            std::none_of(listed.begin(), listed.end(), [&game](const ListingEntry& e) { return same_game(game, e); }))
            forget(i);
    }
    if (now_ < next_question_) return;
    next_question_ = now_ + kAskEveryMs;
    const Bytes question = encode_list(nonce_, 0);
    for (const NetAddress& to : everyone_) socket_->send_to(to, question);
    for (const Heard& host : heard_) socket_->send_to(host.from, question);
}

void LanSearch::forget(size_t index) {
    games_.erase(games_.begin() + std::ptrdiff_t(index));
    heard_.erase(heard_.begin() + std::ptrdiff_t(index));
}

void LanSearch::take(const Datagram& answer) {
    ByteReader reader(answer.data.data(), answer.data.size());
    LobbyHeader header;
    if (!read_lobby_header(reader, &header) || header.type != LobbyMsg::Listing || header.nonce != nonce_) return;
    ListingMsg msg;
    if (!decode_listing(reader, &msg)) return;
    if (msg.entries.empty()) {  // the host has closed its game
        for (size_t i = heard_.size(); i-- > 0;)
            if (heard_[i].from.ip == answer.addr.ip && heard_[i].from.port == answer.addr.port) forget(i);
        return;
    }
    if (msg.entries.size() != 1) return;
    ListingEntry e = std::move(msg.entries.front());
    if (tcp_port_of(e.game_version) == 0 || protocol_of(e.game_version) != kProtocolVersion) return;

    const uint32_t token = e.ip;
    const auto known = std::find_if(heard_.begin(), heard_.end(), [token](const Heard& h) { return h.token == token; });
    const size_t at = size_t(known - heard_.begin());
    if (known == heard_.end()) {
        if (games_.size() >= kMaxGames) return;
        games_.emplace_back();
        games_.back().entry.id = next_id_++;
        heard_.push_back({token, {}, 0});
    }
    Game& game = games_[at];
    game.lobby_id = e.id;
    e.id = game.entry.id;
    e.ip = answer.addr.ip;
    e.name = clean_session_name(e.name);
    game.entry = std::move(e);
    heard_[at].from = answer.addr;
    heard_[at].at = now_;
}

}  // namespace gruntz::net
