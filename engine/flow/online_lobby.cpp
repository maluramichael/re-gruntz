#include "flow/online_lobby.h"

#include "core/background.h"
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

const std::vector<net::ListingEntry>& OnlineLobby::games() const {
    static const std::vector<net::ListingEntry> kNone;
    return client_ ? client_->games() : kNone;
}

void OnlineLobby::show(const std::optional<net::SessionInfo>& game) {
    if (game.has_value() == game_.has_value() && (!game || same_game(*game, *game_))) return;
    game_ = game;
    game_changed_ = true;
}

void OnlineLobby::update(int ms) {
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
