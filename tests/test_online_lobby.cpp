// The list of open games: the client of the lobby server against the real server logic, first in memory, then two
// sessions and a server on 127.0.0.1, with and without the search in the home network. Nothing here ever asks outside.
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "core/background.h"
#include "core/file.h"
#include "core/game_options.h"
#include "flow/online_lobby.h"
#include "flow/session.h"
#include "gfx/surface.h"
#include "net/lan.h"
#include "net/lobby.h"
#include "net/lobby_client.h"
#include "net/protocol.h"
#include "net/tcp.h"
#include "net_bot.h"
#include "os_compat.h"

using namespace gruntz;
using namespace gruntz::net;
using gruntz::test::check;
using gruntz::test::kNetMap;

namespace {

constexpr bool kLoopbackOnly = true;
constexpr NetAddress kHost{(203u << 24) | (113u << 8) | 7u, 40001};
constexpr NetAddress kPlayer{(198u << 24) | (51u << 16) | (100u << 8) | 9u, 40000};
constexpr uint32_t kThisVersion = pack_game_version(28800, kProtocolVersion);

LobbyConfig generous() {
    LobbyConfig cfg;
    cfg.max_per_address = 100;
    return cfg;
}

// The server logic without a socket. down: packets get lost.
struct Server {
    LobbyRegistry registry{generous()};
    double now = 100;
    bool down = false;
    int requests = 0;
};

class MemoryLine : public DatagramLink {
public:
    MemoryLine(Server& server, NetAddress own) : server_(server), own_(own) {}
    void send(const Bytes& data) override {
        ++server_.requests;
        if (server_.down) return;
        std::vector<Datagram> out;
        server_.registry.handle(own_, data.data(), data.size(), server_.now, &out);
        for (Datagram& d : out)
            if (d.addr.ip == own_.ip) inbox_.push_back(std::move(d.data));
    }
    std::optional<Bytes> receive() override {
        if (inbox_.empty()) return std::nullopt;
        Bytes first = std::move(inbox_.front());
        inbox_.erase(inbox_.begin());
        return first;
    }

private:
    Server& server_;
    NetAddress own_;
    std::vector<Bytes> inbox_;
};

std::unique_ptr<LobbyClient> client_of(Server& server, NetAddress own) {
    return std::make_unique<LobbyClient>(std::make_unique<MemoryLine>(server, own));
}

void run(Server& server, const std::vector<LobbyClient*>& clients, int ms) {
    for (int t = 0; t < ms; t += 20) {
        server.now += 0.02;
        server.registry.expire(server.now);
        for (LobbyClient* c : clients) c->update(20);
    }
}

SessionInfo game_named(const std::string& name, uint32_t version = kThisVersion) {
    SessionInfo info;
    info.players = 1;
    info.max_players = 4;
    info.mode = kModeBattlez;
    info.game_version = version;
    info.name = name;
    return info;
}

// A lobby server on 127.0.0.1, asked from the loop of the test.
class LocalServer {
public:
    LocalServer() : socket_(udp_socket()) {
        sockaddr_in addr = {};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        const bool bound =
            socket_ != SOCKET(-1) && bind(socket_, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) == 0;
        check(bound, "a server on 127.0.0.1");
        if (!bound) return;
        size();
        getsockname(socket_, reinterpret_cast<sockaddr*>(&addr), &size_);
        port_ = ntohs(addr.sin_port);
        u_long on = 1;
        ioctlsocket(socket_, FIONBIO, &on);
    }
    ~LocalServer() {
        closesocket(socket_);
        WSACleanup();
    }
    LocalServer(const LocalServer&) = delete;
    LocalServer& operator=(const LocalServer&) = delete;
    LocalServer(LocalServer&&) = delete;
    LocalServer& operator=(LocalServer&&) = delete;

    std::string setting() const { return "127.0.0.1:" + std::to_string(port_); }
    const std::vector<LobbySession>& games() const { return registry_.sessions(); }
    // The server sees everybody under this address instead of 127.0.0.1, like the public one behind a router.
    void see_everybody_as(uint32_t ip) { seen_ip_ = ip; }

    void pump(int ms) {
        now_ += ms / 1000.0;
        registry_.expire(now_);
        char buffer[2048];
        sockaddr_in from = {};
        for (;;) {
            size();
            const auto n = recvfrom(socket_, buffer, sizeof(buffer), 0, reinterpret_cast<sockaddr*>(&from), &size_);
            if (n <= 0) return;
            const NetAddress sender{seen_ip_ ? seen_ip_ : ntohl(from.sin_addr.s_addr), ntohs(from.sin_port)};
            std::vector<Datagram> out;
            registry_.handle(sender, reinterpret_cast<const uint8_t*>(buffer), size_t(n), now_, &out);
            for (const Datagram& d : out) {
                sockaddr_in to = {};
                to.sin_family = AF_INET;
                to.sin_addr.s_addr = htonl(d.addr.ip == seen_ip_ ? INADDR_LOOPBACK : d.addr.ip);
                to.sin_port = htons(d.addr.port);
                sendto(socket_, reinterpret_cast<const char*>(d.data.data()), int(d.data.size()), 0,
                       reinterpret_cast<const sockaddr*>(&to), sizeof(to));
            }
        }
    }

private:
    static SOCKET udp_socket() {
        WSADATA data;
        WSAStartup(MAKEWORD(2, 2), &data);
        return socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    }
    void size() { size_ = sizeof(sockaddr_in); }
#ifdef _WIN32
    int size_ = 0;
#else
    socklen_t size_ = 0;
#endif
    SOCKET socket_;
    uint16_t port_ = 0;
    LobbyRegistry registry_;
    double now_ = 100;
    uint32_t seen_ip_ = 0;
};

// A UDP port of 127.0.0.1 that is free again, so tests never meet a real game or each other.
uint16_t free_port() {
    std::string error;
    const std::unique_ptr<UdpSocket> socket = udp_open(0, Reach::ThisComputer, error);
    return socket ? socket->port() : uint16_t(0);
}

struct Online {
    explicit Online(const std::string& dir) : data(dir), host(data, 640, 480, nullptr), guest(data, 640, 480, nullptr) {
        host.set_net("Ann", 0, kLoopbackOnly);
        guest.set_net("Bob", 0, kLoopbackOnly);
    }
    GameData data;
    Session host, guest;
    LocalServer server;

    template <class F>
    bool until(F done, int rounds = 3000) {
        const SessionInput idle;
        for (int i = 0; i < rounds; ++i) {
            if (done()) return true;
            server.pump(20);
            host.update(20, idle);
            guest.update(20, idle);
            Sleep(1);
        }
        return done();
    }
    // Host on a free port of 127.0.0.1.
    bool open_game() {
        std::string error;
        std::unique_ptr<TcpListener> door = TcpListener::open(0, kLoopbackOnly, error);
        return door && host.host_game(std::move(door), kNetMap);
    }
    const NetGamesView& list() { return guest.frontend().net_games(); }
};

bool click(Session& s, const std::string& id) {
    ScriptStep st;
    st.kind = ScriptStep::Kind::Button;
    st.text = id;
    SessionInput in;
    if (!s.locate(st, in.pointer.x, in.pointer.y)) return false;
    s.update(16, in);
    in.pointer.left = true;
    s.update(16, in);
    in.pointer.left = false;
    s.update(16, in);
    return true;
}

void shot(Session& s, const char* name) {
    const char* dir = std::getenv("GRUNTZ_SHOT_DIR");
    if (!dir) return;
    Surface screen(640, 480);
    s.draw(screen);
    screen.save_bmp(std::string(dir) + "/" + name);
}

}  // namespace

GRUNTZ_TEST(online_lobby_setting) {
    const auto plain = parse_lobby("example.org");
    const auto port = parse_lobby("192.0.2.20:4000");
    check(plain && plain->host == "example.org" && plain->port == kDefaultLobbyPort, "a name gets the default port");
    check(port && port->host == "192.0.2.20" && port->port == 4000, "host and port");
    check(is_lobby_setting(kDefaultLobby) && is_lobby_setting(kNoLobby) && !parse_lobby(kNoLobby), "default and none");
    for (const char* bad : {"", ":26201", "a b", "host:", "host:0", "host:70000", "host:1x", "host:1:2"})
        check(!is_lobby_setting(bad), std::string("refused: \"") + bad + "\"");

    const std::string file = "test-lobby-gruntz.ini";
    GameOptions o;
    check(o.lobby_server == kDefaultLobby, "a fresh installation knows the server");
    o.lobby_server = "example.org:4000";
    GameOptions back;
    check(write_game_options(file, o), "written");
    read_game_options(file, back);
    check(back == o && back.lobby_server == "example.org:4000", "gruntz.ini keeps the server");
    std::remove(file.c_str());

    const char* const before = std::getenv("GRUNTZ_BACKGROUND");
    const std::string mode = before ? before : "";
    set_background_mode();
    OnlineLobby hidden;
    hidden.set_server(kDefaultLobby);
    _putenv_s("GRUNTZ_BACKGROUND", mode.c_str());
    hidden.browse(true);
    hidden.update(20);
    check(hidden.state() == OnlineLobby::State::Off, "a hidden run asks no server outside");
}

// app/main.cpp keeps an unattended run at the clock while the list is active: its timeouts count in update ms.
GRUNTZ_TEST(online_lobby_active_only_while_asking) {
    OnlineLobby lobby;
    lobby.set_server(kNoLobby);
    lobby.set_lan(free_port());
    lobby.update(20);
    check(!lobby.active(), "nobody looks at the list: nothing to pace");
    lobby.browse(true);
    lobby.update(20);
    check(lobby.active(), "searching the home network");
    lobby.browse(false);
    lobby.update(20);
    check(!lobby.active(), "the search stops with the list");
}

GRUNTZ_TEST(online_lobby_lists_refreshes_and_withdraws) {
    Server server;
    auto host = client_of(server, kHost);
    auto player = client_of(server, kPlayer);
    host->offer(game_named("Ann"));
    player->browse(true);
    run(server, {host.get(), player.get()}, 5000);
    check(host->listed() && host->state() == LobbyClient::State::Online, "the host is listed");
    check(player->games().size() == 1 && player->games()[0].name == "Ann" && player->games()[0].ip == kHost.ip &&
              tcp_port_of(player->games()[0].game_version) == 28800,
          "the player sees it, with the TCP port");

    SessionInfo more = game_named("Ann");
    more.players = 3;
    host->offer(more);
    run(server, {host.get(), player.get()}, 4000);
    check(player->games().size() == 1 && player->games()[0].players == 3 && server.registry.sessions().size() == 1,
          "a change reaches the list, still one game");

    run(server, {host.get(), player.get()}, 60000);
    check(player->games().size() == 1, "refreshed: still there after a minute");
    host.reset();
    run(server, {player.get()}, 4000);
    check(server.registry.sessions().empty() && player->games().empty(), "gone as soon as the host leaves");

    player->browse(false);
    const int before = server.requests;
    run(server, {player.get()}, 10000);
    check(server.requests == before, "nobody looks at the list: no question");
}

GRUNTZ_TEST(online_lobby_many_games_and_other_versions) {
    Server server;
    std::vector<std::unique_ptr<LobbyClient>> hosts;
    std::vector<LobbyClient*> all;
    for (uint32_t i = 0; i < 20; ++i) {
        hosts.push_back(client_of(server, {kHost.ip + i, kHost.port}));
        hosts.back()->offer(game_named("Game " + std::to_string(i)));
        all.push_back(hosts.back().get());
    }
    auto older = client_of(server, {kHost.ip + 30, kHost.port});
    older->offer(game_named("older", pack_game_version(28800, uint16_t(kProtocolVersion - 1))));
    auto no_port = client_of(server, {kHost.ip + 31, kHost.port});
    no_port->offer(game_named("no port", pack_game_version(0, kProtocolVersion)));
    auto player = client_of(server, kPlayer);
    player->browse(true);
    all.insert(all.end(), {older.get(), no_port.get(), player.get()});
    run(server, all, 5000);
    check(server.registry.sessions().size() == 22 && player->games().size() == 20,
          "all pages, without other versions and games nobody can reach");
}

GRUNTZ_TEST(online_lobby_silent_server) {
    Server server;
    auto host = client_of(server, kHost);
    auto player = client_of(server, kPlayer);
    host->offer(game_named("Ann"));
    player->browse(true);
    run(server, {host.get(), player.get()}, 1000);
    check(player->games().size() == 1, "listed");
    server.down = true;
    run(server, {host.get(), player.get()}, 20000);
    check(player->state() == LobbyClient::State::Silent && player->games().empty(), "silent: no stale games");
    check(host->state() == LobbyClient::State::Silent && !host->listed(), "the host knows it is not listed");
    const int before = server.requests;
    run(server, {player.get()}, 20000);
    check(server.requests - before <= 5, "asks a silent server only now and then");
    server.down = false;
    run(server, {host.get(), player.get()}, 12000);
    check(host->listed() && player->games().size() == 1, "and goes on when it is back");
}

// Host and player find each other through the list, on the pages of the menu.
GRUNTZ_TEST_DATA(flow_online_lobby_join_from_list) {
    Online o(game_dir);
    o.host.set_lobby(o.server.setting());
    o.guest.set_lobby(o.server.setting());
    o.guest.set_lan(0);  // like a hidden gruntz.exe: only the lobby server asks, no search in the home network
    o.guest.jump_to("join");
    check(o.until([&] { return o.list().info == "No open games right now."; }), "empty list: " + o.list().info);
    check(o.guest.on_network() && !o.guest.match(), "asking the lobby server paces an unattended run");
    shot(o.guest, "online-join-empty.bmp");
    check(o.open_game(), "host");
    check(o.until([&] { return o.list().games.size() == 1; }), "the game appears on the JOIN page");
    if (o.list().games.empty()) return;
    const NetGamesView::Game game = o.list().games[0];
    check(game.open && game.text == "Ann, RUMBLE IN THE ROCKZ  1 of 4", "entry: " + game.text);
    check(o.until([&] { return o.host.frontend().net_lobby().note.find("Listed online. Forward TCP port") == 0; }),
          "the host reads that it is listed and what to forward: " + o.host.frontend().net_lobby().note);
    shot(o.guest, "online-join.bmp");
    shot(o.host, "online-host.bmp");

    check(click(o.guest, "GAME" + std::to_string(game.id)), "click on the game");
    check(o.until([&] { return o.guest.match() && o.guest.match()->phase() == Phase::Lobby; }), "joined from the list");
    check(o.guest.frontend().net_address().empty(), "the address of the host is not on the page");
    check(o.until([&] { return !o.server.games().empty() && o.server.games()[0].info.players == 2; }),
          "the list counts two players");
    check(o.host.start_net_game() && o.until([&] { return o.host.level() && o.guest.level(); }), "the match starts");
    check(o.until([&] { return o.server.games().empty(); }), "a running match is not in the list");
}

GRUNTZ_TEST_DATA(flow_online_lobby_leaves_the_list) {
    Online o(game_dir);
    o.host.set_lobby(o.server.setting());
    o.guest.set_lobby(o.server.setting());
    o.guest.jump_to("join");
    check(o.open_game() && o.until([&] { return o.list().games.size() == 1; }), "listed");
    check(click(o.host, "BACK") && !o.host.match(), "the host goes back");
    check(o.until([&] { return o.server.games().empty() && o.list().games.empty(); }), "the entry disappears");
}

// Without the server the menu says so, and an address still works.
GRUNTZ_TEST_DATA(flow_online_lobby_unreachable) {
    Online o(game_dir);
    const std::string nobody = [] { return LocalServer().setting(); }();  // a port that is closed again
    o.host.set_lobby(nobody);
    o.guest.set_lobby(nobody);
    o.guest.jump_to("join");
    std::string error;
    std::unique_ptr<TcpListener> door = TcpListener::open(0, kLoopbackOnly, error);
    if (!door) return check(false, error);
    const std::string address = "127.0.0.1:" + std::to_string(door->port());
    check(o.host.host_game(std::move(door), kNetMap), "host");
    check(o.until([&] { return o.list().info == "The lobby server does not answer. An address still works."; }),
          "message on the JOIN page: " + o.list().info);
    check(
        o.until([&] { return o.host.frontend().net_lobby().note == "Not listed: the lobby server does not answer."; }),
        "message for the host: " + o.host.frontend().net_lobby().note);
    shot(o.guest, "online-join-down.bmp");
    shot(o.host, "online-host-down.bmp");
    check(o.guest.join_game(address) &&
              o.until([&] { return o.guest.match() && o.guest.match()->phase() == Phase::Lobby; }),
          "joined by address");
}

// A game whose host cannot be reached: the message says what the host has to do.
GRUNTZ_TEST_DATA(flow_online_lobby_closed_port) {
    Online o(game_dir);
    o.guest.set_lobby(o.server.setting());
    std::string error;
    const uint16_t closed = [&error] {
        const auto door = TcpListener::open(0, kLoopbackOnly, error);
        return door ? door->port() : uint16_t(0);
    }();
    LobbyClient stranger(udp_connect({INADDR_LOOPBACK, uint16_t(std::stoi(o.server.setting().substr(10)))}, error));
    stranger.offer(game_named("Zed", pack_game_version(closed, kProtocolVersion)));
    o.guest.jump_to("join");
    check(o.until([&] {
        stranger.update(20);
        return o.list().games.size() == 1;
    }),
          "listed");
    if (o.list().games.empty()) return;
    check(click(o.guest, "GAME" + std::to_string(o.list().games[0].id)), "click");
    check(o.until([&] { return !o.guest.match(); }), "gives up");
    check(o.guest.frontend().net_message() ==
              "No answer. The host has to forward TCP port " + std::to_string(closed) + ".",
          "message: " + o.guest.frontend().net_message());
    const auto on_join_page = [&o] { return o.guest.frontend().page() == Frontend::Page::NetJoin; };
    check(on_join_page(), "stays on the JOIN page");
    check(o.until([&] {
        stranger.update(20);
        return o.list().games.size() == 1;
    }),
          "with the list");
    shot(o.guest, "online-join-failed.bmp");
    check(click(o.guest, "ADDRESS") && o.guest.frontend().net_message().empty() && on_join_page(),
          "the message goes away with the next click");
    check(!o.guest.join_game("127.0.0.1:0") && on_join_page() &&
              o.guest.frontend().net_message() == "Cannot connect to that address.",
          "a bad address stays on the page too");
    o.guest.frontend().show_join(
        "macOS blocks the local network for this game. Allow it in System Settings, Privacy & Security, "
        "Local Network, then start the game again.");
    shot(o.guest, "online-join-blocked.bmp");
}

// More games than rows: MORE turns the page, and the highlighted entry stays the same when the list changes.
GRUNTZ_TEST_DATA(flow_online_lobby_long_list) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.jump_to("join");
    NetGamesView view;
    for (uint32_t i = 1; i <= 10; ++i)
        view.games.push_back({i, "Player number " + std::to_string(i) + ", COUNTERTOP CAT  1 of 4", i != 2});
    view.info = "Pick a game or type an address.";
    Frontend& f = s.frontend();
    f.set_net_games(view);
    const auto shown = [&f] {
        std::string out;
        for (const Frontend::ButtonInfo& b : f.buttons())
            if (b.id.compare(0, 4, "GAME") == 0) out += b.id.substr(4) + (b.enabled ? " " : "- ");
        return out;
    };
    check(shown() == "1 2- 3 4 5 6 7 ", "first page, a full game cannot be chosen: " + shown());
    shot(s, "online-join-many.bmp");
    int x = 0, y = 0;
    FrontendInput in;
    const auto press = [&](const std::string& id) {
        f.button_center(id, in.mouse_x, in.mouse_y);
        f.update(16, in);
        in.mouse_left = true;
        f.update(16, in);
        in.mouse_left = false;
        return f.update(16, in);
    };
    f.update(16, in);
    press("MORE");
    check(shown() == "8 9 10 ", "second page: " + shown());
    press("MORE");
    check(shown() == "1 2- 3 4 5 6 7 ", "and back to the first");
    f.button_center("GAME4", in.mouse_x, in.mouse_y);
    f.update(16, in);
    view.games.erase(view.games.begin());
    f.set_net_games(view);
    FrontendInput enter = in;
    enter.enter = true;
    const FrontendResult r = f.update(16, enter);
    check(r.action == FrontendResult::Action::JoinListed && r.game == 4, "the highlighted game stays the same");
    check(f.button_center("ADDRESS", x, y) && f.button_center("CONNECT", x, y), "the address field stays");
}

GRUNTZ_TEST_DATA(flow_lan_join_without_lobby_server) {
    Online o(game_dir);
    const uint16_t lan = free_port();
    for (Session* s : {&o.host, &o.guest}) {
        s->set_lobby(kNoLobby);
        s->set_lan(lan);
    }
    o.guest.jump_to("join");
    check(o.until([&] { return o.list().info == "No game in your network yet. Type an address."; }),
          "empty list: " + o.list().info);
    check(o.guest.on_network() && !o.guest.match(), "searching the home network paces an unattended run");
    check(o.open_game() && o.until([&] { return o.list().games.size() == 1; }), "found in the home network");
    if (o.list().games.empty()) return;
    const NetGamesView::Game game = o.list().games[0];
    check(game.open && game.text == "Ann, RUMBLE IN THE ROCKZ  1 of 4  LAN", "entry: " + game.text);
    shot(o.guest, "online-join-lan.bmp");
    check(click(o.guest, "GAME" + std::to_string(game.id)), "click on the game");
    check(o.until([&] { return o.guest.match() && o.guest.match()->phase() == Phase::Lobby; }), "joined from the list");

    check(click(o.guest, "BACK") && !o.guest.match(), "the guest leaves again");
    o.guest.jump_to("join");
    check(o.until([&] { return o.list().games.size() == 1; }), "found again");
    check(click(o.host, "BACK") && !o.host.match(), "the host goes back");
    check(o.until([&] { return o.list().games.empty(); }), "the entry disappears");
}

GRUNTZ_TEST_DATA(flow_lan_and_lobby_server_list_once) {
    Online o(game_dir);
    const uint16_t lan = free_port();
    o.server.see_everybody_as(kHost.ip);  // nobody can connect to the listed address
    for (Session* s : {&o.host, &o.guest}) {
        s->set_lobby(o.server.setting());
        s->set_lan(lan);
    }
    o.guest.jump_to("join");
    check(o.open_game() && o.until([&] { return o.host.frontend().net_lobby().note.find("Listed online") == 0; }),
          "on the server");
    // Longer than the list of the server and the search take to ask again.
    o.until([] { return false; }, 400);
    check(o.list().games.size() == 1, "listed once: " + std::to_string(o.list().games.size()));
    if (o.list().games.size() != 1) return;
    check(o.list().games[0].id >= kFirstLanId, "the entry of the home network");
    check(click(o.guest, "GAME" + std::to_string(o.list().games[0].id)), "click on the game");
    check(o.until([&] { return o.guest.match() && o.guest.match()->phase() == Phase::Lobby; }),
          "joined over the local address");
}
