// The list of open games in the session (docs/module-netz.md): shows the own open game on the lobby server, fills the
// list on the JOIN page and connects to a game of the list. Addresses of players are never shown or logged.
#include <algorithm>

#include "core/log.h"
#include "flow/net_game.h"
#include "flow/session.h"
#include "net/tcp.h"

namespace gruntz {

namespace {

std::string list_info(const OnlineLobby& online) {
    if (!online.games().empty()) return "Pick a game or type an address.";
    switch (online.state()) {
        case OnlineLobby::State::Off:
            return online.lan() ? "No game in your network yet. Type an address."
                                : "No lobby server is set. Type an address.";
        case OnlineLobby::State::Asking:
            return "Looking for open games...";
        case OnlineLobby::State::Down:
            return "The lobby server does not answer. An address still works.";
        case OnlineLobby::State::Online:
            break;
    }
    return "No open games right now.";
}

}  // namespace

void Session::update_online(int ms) {
    const bool on_join_page =
        !level_ && frontend_.state() == Frontend::State::Menu && frontend_.page() == Frontend::Page::NetJoin;
    online_.browse(on_join_page || (match_ && !host_ && match_->phase() == net::Phase::Connecting));
    online_.show(own_open_game());
    online_.update(ms);
    frontend_.set_net_games(games_view());
}

// Only until the match starts: nobody can join a running one.
std::optional<net::SessionInfo> Session::own_open_game() const {
    if (!host_ || host_port_ == 0 || host_->phase() != net::Phase::Lobby) return std::nullopt;
    const net::LobbyInfo& lobby = host_->lobby();
    const auto count = [&lobby](net::SeatKind kind) {
        return uint8_t(std::count_if(std::begin(lobby.seats), std::end(lobby.seats),
                                     [kind](const net::Seat& s) { return s.kind == kind; }));
    };
    net::SessionInfo game;
    game.players = count(net::SeatKind::Human);
    game.max_players = uint8_t(game.players + count(net::SeatKind::Open));
    game.mode = net::kModeBattlez;
    game.game_version = net::pack_game_version(host_port_, net::kProtocolVersion);
    game.name = net::clean_session_name(lobby.seats[0].name + ", " + map_title(lobby.map));
    return game;
}

std::string Session::connect_error_text(const net::ConnectError& error, const std::string& otherwise) {
    if (!error.local_network_blocked) return otherwise;
    return "macOS blocks the local network for this game. Allow it in System Settings, Privacy & Security, "
           "Local Network, then start the game again.";
}

NetGamesView Session::games_view() const {
    NetGamesView view;
    if (frontend_.page() != Frontend::Page::NetJoin) return view;
    view.info = list_info(online_);
    for (const net::ListingEntry& e : online_.games())
        view.games.push_back({e.id,
                              e.name + "  " + std::to_string(e.players) + " of " + std::to_string(e.max_players) +
                                  (e.id >= net::kFirstLanId ? "  LAN" : ""),
                              e.players < e.max_players});
    return view;
}

std::string Session::online_note() const {
    if (!host_ || host_port_ == 0 || online_.state() == OnlineLobby::State::Off) return {};
    if (online_.state() == OnlineLobby::State::Down) return "Not listed: the lobby server does not answer.";
    if (online_.state() == OnlineLobby::State::Asking) return "Adding your game to the online list...";
    if (!online_.listed()) return "Your game is not listed online.";
    return "Listed online. Forward TCP port " + std::to_string(host_port_) + " in your router.";
}

void Session::join_listed(uint32_t id) {
    const std::vector<net::ListingEntry>& games = online_.games();
    const auto game = std::find_if(games.begin(), games.end(), [id](const net::ListingEntry& e) { return e.id == id; });
    if (game == games.end()) {
        frontend_.show_join("That game is gone.");
        return;
    }
    const uint16_t port = net::tcp_port_of(game->game_version);
    net::ConnectError error;
    std::unique_ptr<net::Link> link = net::tcp_connect(net::ip_string(game->ip), port, error);
    if (!link) {
        log_line("Net: cannot join a game of the list: %s", error.text.c_str());
        frontend_.show_join(connect_error_text(error, "Cannot connect to that game."));
        return;
    }
    log_line("Net: joining a game of the list");
    join_game(std::move(link));
    // In the home network no router is in the way, so no hint about forwarding.
    if (id < net::kFirstLanId) listed_port_ = port;
}

}  // namespace gruntz
