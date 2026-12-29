#pragma once
// The game's side of the lobby server (net/lobby_protocol.h, docs/module-netz.md): keeps the list of open games fresh
// and shows the own game in it. Pattern: re-nfsu engine/netrace/lobby_client.*.
//
// It never asks the server for an introduction (Join): that opens a way for UDP, and Gruntz plays over TCP, for which a
// router keeps separate ports. The host has to forward its TCP port.
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "net/lobby_protocol.h"
#include "net/udp.h"

namespace gruntz::net {

// The list names the UDP port a host reports from, but players connect over TCP. So game_version, which the server
// passes on unread, carries the TCP port (upper half) and the version of the game protocol (lower half).
constexpr uint32_t pack_game_version(uint16_t tcp_port, uint16_t protocol) {
    return uint32_t(tcp_port) << 16 | protocol;
}
constexpr uint16_t tcp_port_of(uint32_t game_version) {
    return uint16_t(game_version >> 16);
}
constexpr uint16_t protocol_of(uint32_t game_version) {
    return uint16_t(game_version & 0xffff);
}

class LobbyClient {
public:
    enum class State {
        Asking,  // no answer yet
        Online,
        Silent,  // the server does not answer, we keep asking
    };

    explicit LobbyClient(std::unique_ptr<DatagramLink> server) : server_(std::move(server)) {}
    ~LobbyClient() { withdraw(); }
    LobbyClient(const LobbyClient&) = delete;
    LobbyClient& operator=(const LobbyClient&) = delete;
    LobbyClient(LobbyClient&&) = delete;
    LobbyClient& operator=(LobbyClient&&) = delete;

    // Player: keeps the list fresh while it is on.
    void browse(bool on);
    // Games a player of this version can connect to. Names are clean, everything else is as the server sent it.
    const std::vector<ListingEntry>& games() const { return games_; }

    // Host: shows the game in the list until withdraw(). Call it again when something has changed; the key is set here.
    void offer(const SessionInfo& game);
    void withdraw();
    bool listed() const { return listed_; }
    // Number of the own game in the list, 0 while it is not listed.
    uint32_t listed_id() const { return listed_ ? id_ : 0; }

    State state() const { return state_; }
    // Once per frame, ms since the last call.
    void update(int ms);

private:
    struct Question {
        uint32_t nonce = 0;
        int64_t asked = 0;
        int tries = 0;
    };

    void handle(const Bytes& packet);
    void take_page(ByteReader& reader);
    void ask_for_page();
    void report_game();
    // The question if it is due: never asked, or without an answer for too long. Counts the try. Otherwise nullptr.
    const Question* due(std::optional<Question>& question);

    std::unique_ptr<DatagramLink> server_;
    State state_ = State::Asking;
    int64_t now_ = 0;

    bool browsing_ = false;
    std::optional<Question> page_question_;
    int64_t next_list_ = 0;
    uint16_t page_ = 0;
    std::vector<ListingEntry> gathering_, games_;

    std::optional<SessionInfo> game_;
    std::optional<Question> report_question_;
    int64_t next_report_ = 0;
    bool listed_ = false;
    uint32_t id_ = 0;
};

}  // namespace gruntz::net
