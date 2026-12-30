// Netzspiel in der Session (Karte 3440, docs/module-netz.md): HOST und JOIN, Lobby, Start, die laufende Partie und ihr
// Ende. Die Verbindung selbst ist engine/net.
#include <algorithm>
#include <cstdlib>
#include <exception>
#include <optional>

#include "assets/rez_archive.h"
#include "core/background.h"
#include "core/log.h"
#include "flow/net_game.h"
#include "flow/session.h"
#include "net/tcp.h"

namespace gruntz {

namespace {

const char* const kComputerNames[4] = {"Player", "Zed", "Serra", "Jebediah"};  // wie im Setup des Originals

std::string reason_text(net::Reason r) {
    switch (r) {
        case net::Reason::ConnectFailed:
            return "Could not connect.";
        case net::Reason::Lost:
            return "Connection lost.";
        case net::Reason::HostLeft:
            return "The host closed the game.";
        case net::Reason::Full:
            return "The game is full.";
        case net::Reason::InGame:
            return "That game has already started.";
        case net::Reason::Version:
            return "The host runs a different version.";
        case net::Reason::Kicked:
            return "The host removed you.";
        case net::Reason::Map:
            return "Your copy of the map differs.";
        case net::Reason::Desync:
            return "Out of sync. The game was ended.";
        case net::Reason::Protocol:
            return "Network error: bad data.";
        case net::Reason::Timeout:
            return "Connection timed out.";
        default:
            return std::string();
    }
}

int humans(const net::LobbyInfo& lobby) {
    return int(std::count_if(std::begin(lobby.seats), std::end(lobby.seats),
                             [](const net::Seat& s) { return s.kind == net::SeatKind::Human; }));
}

}  // namespace

void Session::set_net(const std::string& name, int port, bool loopback) {
    if (!name.empty()) {
        frontend_.set_net_name(net::clean_name(name, "Player"));
        name_from_switch_ = true;
    }
    if (port > 0 && port < 65536) net_port_ = port;
    net_loopback_ = loopback;
}

bool Session::host_game(const std::string& map) {
    std::string error;
    // Im Hintergrundmodus nie nach außen lauschen, egal was der Aufrufer sagt: sonst fragt die Windows-Firewall mit
    // einem Dialog nach.
    const bool loopback = net_loopback_ || background_mode();
    std::unique_ptr<net::TcpListener> listener = net::TcpListener::open(uint16_t(net_port_), loopback, error);
    if (!listener) {
        log_line("Netz: Host nicht möglich, Port %d: %s", net_port_, error.c_str());
        frontend_.show_multiplayer("Cannot host on port " + std::to_string(net_port_) + ".");
        return false;
    }
    log_line("Netz: lausche auf Port %d%s", net_port_, loopback ? " (nur 127.0.0.1)" : "");
    return host_game(std::move(listener), map);
}

bool Session::host_game(std::unique_ptr<net::Acceptor> door, const std::string& map) {
    close_match();
    const std::vector<std::string>& maps = frontend_.net_maps();
    const std::string path = map.empty() && !maps.empty() ? maps.front() : map;
    const std::optional<OwnMap> own = own_net_map(original_data_, frontend_.custom_dir(), path);
    if (!own) {
        log_line("Netz: keine Karte für das Netzspiel: %s", path.c_str());
        frontend_.show_multiplayer("That map is not a multiplayer map.");
        return false;
    }
    const uint16_t port = door->port();
    auto host = std::make_unique<net::MatchHost>(std::move(door), frontend_.net_name());
    host->set_map(path, own->size, own->hash);
    host->set_max_gruntz(frontend_.options().battle_max_gruntz);
    host_ = host.get();
    host_port_ = port;
    match_ = std::move(host);
    frontend_.set_net_lobby(lobby_view());
    return true;
}

bool Session::join_game(const std::string& address) {
    std::string host = address;
    int port = net_port_;
    const size_t colon = host.rfind(':');
    if (colon != std::string::npos) {
        port = std::atoi(host.c_str() + colon + 1);
        host.resize(colon);
    }
    net::ConnectError error;
    error.text = "ungültige Adresse";
    std::unique_ptr<net::Link> link;
    if (!host.empty() && port > 0 && port < 65536) link = net::tcp_connect(host, uint16_t(port), error);
    if (!link) {
        log_line("Netz: Beitritt nicht möglich: %s", error.text.c_str());
        frontend_.show_join(connect_error_text(error, "Cannot connect to that address."));
        return false;
    }
    log_line("Netz: verbinde");  // no address of a player in the log
    frontend_.set_net_address(address);
    join_game(std::move(link));
    return true;
}

void Session::join_game(std::unique_ptr<net::Link> link) {
    close_match();
    auto client = std::make_unique<net::MatchClient>(std::move(link), frontend_.net_name());
    client_ = client.get();
    match_ = std::move(client);
    frontend_.set_net_lobby(lobby_view());
}

void Session::end_report() {
    if (!host_) return;
    // level_ is still the one of the match; a decided game counts as finished even if the host leaves at once.
    const bool finished = level_ && level_->state() != GameState::Running;
    const re::match::Ending ending = host_->connection_broke() ? re::match::Ending::ConnectionLost
                                     : finished                ? re::match::Ending::Finished
                                                               : re::match::Ending::HostLeft;
    report_.end(ending, int(host_->turns_done()) * net::kTurnMs / 1000,
                report_switch_ || frontend_.options().match_report, online_.server_address());
}

void Session::close_match() {
    if (!match_) return;
    end_report();
    match_->leave();
    // Das Level darf die Verbindung nicht mehr benutzen.
    if (level_ && level_->networked()) {
        level_->set_ticker(nullptr);
        level_->game().set_command_sink(nullptr);
    }
    net_sim_.reset();
    host_ = nullptr;
    client_ = nullptr;
    map_watch_ = MapWatch();
    map_problem_.clear();
    chat_.close();
    chat_.clear_lines();
    host_port_ = listed_port_ = 0;
    match_.reset();
    perf_.no_network();
    net_finished_ = false;
}

NetLobbyView Session::lobby_view() const {
    NetLobbyView v;
    if (!match_) return v;
    const net::LobbyInfo& l = match_->lobby();
    v.host = host_ != nullptr;
    v.connecting = match_->phase() == net::Phase::Connecting;
    v.can_start = host_ && host_->can_start();
    v.max_gruntz = l.max_gruntz;
    v.map = map_title(l.map);
    std::string without_map;
    for (int i = 0; i < net::kSeats; ++i) {
        const net::Seat& s = l.seats[i];
        switch (s.kind) {
            case net::SeatKind::Human:
                v.seats[i] = s.name + (i == match_->seat() ? " - YOU" : i == 0 ? " - HOST" : "");
                if (host_ && host_->map_missing(i)) {
                    v.seats[i] += " - NO MAP";
                    without_map = s.name;
                }
                break;
            case net::SeatKind::Open:
                v.seats[i] = "OPEN";
                break;
            case net::SeatKind::None:
                v.seats[i] = "NONE";
                break;
            case net::SeatKind::Easy:
                v.seats[i] = "COMPUTER EASY";
                break;
            case net::SeatKind::Normal:
                v.seats[i] = "COMPUTER NORMAL";
                break;
            case net::SeatKind::Hard:
                v.seats[i] = "COMPUTER DIFFICULT";
                break;
        }
    }
    v.info = v.connecting            ? "Connecting..."
             : !map_problem_.empty() ? map_problem_
             : !without_map.empty()  ? without_map + " does not have this map."
             : v.host                ? "Click a seat to change or remove it."
                                     : "Waiting for the host to start.";
    v.note = online_note();
    return v;
}

void Session::net_action(const FrontendResult& r) {
    switch (r.action) {
        case FrontendResult::Action::HostGame:
            host_game(r.level_path);
            break;
        case FrontendResult::Action::JoinGame:
            join_game(r.level_path);
            break;
        case FrontendResult::Action::JoinListed:
            join_listed(r.game);
            break;
        case FrontendResult::Action::NetLeave:
            close_match();
            break;
        case FrontendResult::Action::NetStart:
            start_net_game();
            break;
        case FrontendResult::Action::NetSeat: {
            if (!host_ || r.value < 1 || r.value >= net::kSeats) break;
            const net::SeatKind kind = host_->lobby().seats[r.value].kind;
            if (kind == net::SeatKind::Human) {
                host_->kick(r.value);
                break;
            }
            // Reihum: offen, Computer leicht, normal, schwer, niemand.
            host_->set_seat(r.value, kind == net::SeatKind::Open     ? net::SeatKind::Easy
                                     : kind == net::SeatKind::Easy   ? net::SeatKind::Normal
                                     : kind == net::SeatKind::Normal ? net::SeatKind::Hard
                                     : kind == net::SeatKind::Hard   ? net::SeatKind::None
                                                                     : net::SeatKind::Open);
            break;
        }
        case FrontendResult::Action::NetMap:
            if (host_) choose_next_map();
            break;
        case FrontendResult::Action::NetMaxGruntz:
            if (host_) host_->set_max_gruntz(host_->lobby().max_gruntz % 15 + 1);
            break;
        default:
            break;
    }
}

void Session::choose_next_map() {
    const std::vector<std::string>& maps = frontend_.net_maps();
    const auto at = std::find(maps.begin(), maps.end(), host_->lobby().map);
    const size_t before = at == maps.end() ? maps.size() - 1 : size_t(at - maps.begin());
    // A file may have left the Custom folder since the list was made: go on to the next map.
    for (size_t step = 1; step <= maps.size(); ++step) {
        const std::string& map = maps[(before + step) % maps.size()];
        const std::optional<OwnMap> own = own_net_map(original_data_, frontend_.custom_dir(), map);
        if (!own) continue;
        host_->set_map(map, own->size, own->hash);
        map_problem_.clear();
        return;
    }
}

bool Session::start_net_game() {
    if (!host_) return false;
    const std::string map = host_->lobby().map;
    const std::optional<OwnMap> own = own_net_map(original_data_, frontend_.custom_dir(), map);
    if (!own) {
        map_problem_ = "This map is gone. Choose another one.";
        log_line("Net: map %s is gone", map.c_str());
        return false;
    }
    return host_->start(own->size, own->hash);
}

void Session::enter_net_level() {
    const net::LobbyInfo lobby = match_->lobby();
    // The map comes from the own archive or Custom folder and has to be the same as the host's; nothing is taken over
    // from the host.
    const std::optional<OwnMap> own = own_net_map(original_data_, frontend_.custom_dir(), lobby.map);
    map_problem_ = net_map_problem(own, lobby);
    if (!own || !map_problem_.empty()) {
        log_line("Netz: eigene Karte weicht ab oder fehlt: %s", lobby.map.c_str());
        match_->reject(net::Reason::Map);
        return;  // die Phase ist Closed, update_net meldet es
    }
    Game::BattleSetup setup;
    for (int t = 0; t < net::kSeats; ++t) {
        const net::SeatKind kind = lobby.seats[t].kind;
        setup.active[t] = kind != net::SeatKind::None && kind != net::SeatKind::Open;
        setup.difficulty[t] = kind == net::SeatKind::Human  ? -1
                              : kind == net::SeatKind::Easy ? 0
                              : kind == net::SeatKind::Hard ? 2
                                                            : 1;
        setup.max_gruntz[t] = lobby.max_gruntz;
    }
    try {
        level_.reset();
        if (sink_) sink_->stop_all();
        music_.clear();
        level_ = std::make_unique<LevelPlay>(original_data_, own->level, width_, height_, sink_, side_bar_, &setup,
                                             match_->seat());
    } catch (const std::exception& ex) {
        log_line("Netz: Karte %s nicht ladbar: %s", lobby.map.c_str(), ex.what());
        level_.reset();
        map_problem_ = "This map cannot be loaded.";
        match_->reject(net::Reason::Map);
        return;
    }
    if (bar_left_) level_->set_bar_pos(SideBar::Pos::Left);  // reine Anzeige, bleibt auf diesem Rechner
    for (int t = 0; t < net::kSeats; ++t)
        level_->set_team_name(
            t, lobby.seats[t].kind == net::SeatKind::Human ? lobby.seats[t].name : std::string(kComputerNames[t]));
    level_->set_scroll_speed(frontend_.options().scroll_speed());
    chat_.close();
    chat_.clear_lines();  // those of the lobby
    level_->set_chat(&chat_);
    net_sim_ = std::make_unique<NetSim>(level_->game());
    level_->set_ticker([this](int ms) {
        if (match_ && net_sim_) match_->run(ms, *net_sim_);
    });
    level_->game().set_command_sink([this](const GameCommand& c) {
        // Unmögliches (Klick neben das Level) gar nicht erst schicken: der Host würde dafür trennen.
        if (match_ && level_ && level_->game().valid_command(c)) match_->command(to_net(c));
    });
    ++levels_started_;
    report_.begin(humans(lobby));  // a player's session collects too, only the host sends (end_report)
    input_armed_ = false;
    escape_was_down_ = false;
    paused_ = false;
    end_timer_ms_ = -1;
    log_line("Netz: Partie auf %s, Platz %d", lobby.map.c_str(), match_->seat() + 1);
    match_->ready(level_->game().checksum());
}

std::string Session::close_text() const {
    const net::Reason reason = match_->reason();
    // The host is in the list but its port is closed: the lobby server cannot see that.
    const bool never_answered = joining() && (reason == net::Reason::ConnectFailed || reason == net::Reason::Timeout);
    if (listed_port_ != 0 && never_answered)
        return "No answer. The host has to forward TCP port " + std::to_string(listed_port_) + ".";
    if (reason == net::Reason::Map && !map_problem_.empty()) return map_problem_;
    return reason_text(reason);
}

void Session::leave_closed_match() {
    // Steht das Ergebnis schon, kommt gleich die Statistik; sonst zurück ins Menü mit dem Grund.
    if (level_ && level_->state() != GameState::Running) return;
    const std::string text = close_text();
    log_line("Netz: beendet (%s, Zug %u)", text.c_str(), match_->desync_turn());
    const bool stay_on_join = joining();
    close_match();
    if (level_) {
        level_.reset();
        if (sink_) sink_->stop_all();
        music_.clear();
        input_armed_ = false;
    }
    if (stay_on_join)
        frontend_.show_join(text);
    else
        frontend_.show_multiplayer(text);
}

void Session::report_network() {
    for (const net::Latency& l : match_->take_latencies()) {
        perf_.peer(match_->lobby().seats[l.seat].name, l.ms);
        report_.ping(l.ms);
    }
    perf_.packets(match_->messages_sent(), match_->messages_received());
}

void Session::check_own_map(int ms) {
    if (client_->phase() != net::Phase::Lobby) return;
    if (!map_watch_.update(ms, original_data_, frontend_.custom_dir(), client_->lobby())) return;
    map_problem_ = map_watch_.problem();
    client_->report_map(map_problem_.empty());
}

void Session::update_net(int ms) {
    match_->poll(ms);
    report_network();
    take_chat_lines(ms);
    for (const int seat : match_->take_left()) {
        perf_.no_network();  // the next measurements name who is still there
        const std::string name = match_->lobby().seats[seat].name;
        log_line("Netz: Platz %d ist gegangen", seat + 1);
        if (level_ && !name.empty()) level_->set_notice(name + " left the game", 5000);
    }
    if (net_finished_) {
        // Die Verbindung bleibt bis zum Verlassen der Statistik: wer langsamer ist, bekommt so noch alle Züge.
        if (frontend_.state() != Frontend::State::Booty) close_match();
        return;
    }
    if (client_) check_own_map(ms);
    if (match_->phase() == net::Phase::Starting && !level_) enter_net_level();
    if (match_->phase() == net::Phase::Closed) return leave_closed_match();
    if (!level_) {
        frontend_.set_net_lobby(lobby_view());
        return;
    }
    std::string status;
    const Game& game = level_->game();
    if (match_->phase() == net::Phase::Starting || match_->stalled_ms() > 1000) {
        const std::string who = match_->waiting_for();
        status = who.empty() ? "Waiting..." : "Waiting for " + who + "...";
    } else if (game.state() == GameState::Running && game.battle_team(game.local_team()).defeated) {
        status = "You are out. Press Esc to leave.";
    }
    level_->set_status(status);
}

}  // namespace gruntz
