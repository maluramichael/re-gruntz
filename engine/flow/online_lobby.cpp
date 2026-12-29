#include "flow/online_lobby.h"

#include <algorithm>

#include "core/log.h"

namespace gruntz {

static_assert(kLobbyPort == net::kDefaultLobbyPort, "core does not know net, so the port stands in both");

namespace {

bool same_game(const net::SessionInfo& a, const net::SessionInfo& b) {
    return a.players == b.players && a.max_players == b.max_players && a.mode == b.mode &&
           a.game_version == b.game_version && a.name == b.name;
}

}  // namespace

void OnlineLobby::set_server(const std::string& setting) {
    client_.reset();
    lookup_.reset();
    failed_ = false;
    server_ = parse_lobby(setting);
    if (!is_lobby_setting(setting)) log_line("Lobby: \"%s\" is no server, playing without a list", setting.c_str());
    // Hidden and test runs ask nobody outside, whatever the caller says.
    if (server_ && background_mode() && server_->host != "127.0.0.1") server_.reset();
}

OnlineLobby::State OnlineLobby::state() const {
    if (!server_) return State::Off;
    if (failed_) return State::Down;
    if (!client_ || client_->state() == net::LobbyClient::State::Asking) return State::Asking;
    return client_->state() == net::LobbyClient::State::Online ? State::Online : State::Down;
}

void OnlineLobby::set_lan(uint16_t port) {
    lan_port_ = port;
    lan_host_.reset();
    lan_search_.reset();
    lan_host_failed_ = false;
}

void OnlineLobby::show(const std::optional<net::SessionInfo>& game) {
    if (game.has_value() == game_.has_value() && (!game || same_game(*game, *game_))) return;
    game_ = game;
    game_changed_ = true;
}

void OnlineLobby::update(int ms) {
    update_server(ms);
    update_lan(ms);
    merge();
}

void OnlineLobby::update_lan(int ms) {
    if (!game_) {
        lan_host_.reset();
        lan_host_failed_ = false;
    }
    if (!browsing_) lan_search_.reset();
    if (lan_port_ == 0) return;
    std::string error;
    if (game_ && !lan_host_ && !lan_host_failed_) {
        lan_host_ = net::LanHost::open(lan_port_, error);
        lan_host_failed_ = !lan_host_;
        if (lan_host_failed_) log_line("Lobby: not found in the home network: %s", error.c_str());
    }
    if (lan_host_) lan_host_->update(*game_, client_ ? client_->listed_id() : 0);
    if (browsing_ && !lan_search_) lan_search_ = net::LanSearch::open(lan_port_, error);
    if (lan_search_) lan_search_->update(ms);
}

void OnlineLobby::merge() {
    games_.clear();
    if (lan_search_)
        for (const net::LanSearch::Game& g : lan_search_->games()) games_.push_back(g.entry);
    if (!client_) return;
    for (const net::ListingEntry& e : client_->games()) {
        // Number, name and version: another lobby server may give the same number to another game.
        const bool here =
            lan_search_ &&
            std::any_of(lan_search_->games().begin(), lan_search_->games().end(), [&e](const net::LanSearch::Game& g) {
                return g.lobby_id == e.id && g.entry.name == e.name && g.entry.game_version == e.game_version;
            });
        if (!here) games_.push_back(e);
    }
}

void OnlineLobby::update_server(int ms) {
    if (!server_) return;
    if (!browsing_ && !game_) {
        client_.reset();  // takes the own game out of the list
        lookup_.reset();
        failed_ = false;  // the next visit tries again
        return;
    }
    if (!client_ && !failed_) connect();
    if (!client_) return;
    client_->browse(browsing_);
    if (game_changed_) {
        if (game_)
            client_->offer(*game_);
        else
            client_->withdraw();
        game_changed_ = false;
    }
    client_->update(ms);
}

void OnlineLobby::connect() {
    if (!server_) return;
    if (!lookup_) lookup_ = std::make_unique<net::HostLookup>(server_->host);
    if (!lookup_->done()) return;
    std::string error = "unknown name";
    std::unique_ptr<net::DatagramLink> line;
    if (const std::optional<uint32_t> ip = lookup_->ip()) line = net::udp_connect({*ip, server_->port}, error);
    if (!line) {
        log_line("Lobby: no way to %s: %s", server_->host.c_str(), error.c_str());
        failed_ = true;
        return;
    }
    client_ = std::make_unique<net::LobbyClient>(std::move(line));
    game_changed_ = game_.has_value();
}

}  // namespace gruntz
