#pragma once
// The list of open games as the menu uses it (docs/module-netz.md): from the lobby server the player has set and from
// the home network. Asks only while browse is on or an own game is open, never before.
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/background.h"
#include "core/lobby_setting.h"
#include "net/host_lookup.h"
#include "net/lan.h"
#include "net/lobby_client.h"

namespace gruntz {

class OnlineLobby {
public:
    enum class State {
        Off,  // no server is set
        Asking,
        Online,
        Down,  // unknown name, no socket or no answer; we keep asking
    };

    // "host[:port]" or "none" (core/lobby_setting.h). In background mode only a server on this computer counts.
    void set_server(const std::string& setting);
    State state() const;  // of the lobby server
    // UDP port of the search in the home network, 0: no search. Hidden runs only search once a test sets a port.
    void set_lan(uint16_t port);
    bool lan() const { return lan_port_ != 0; }

    // The player looks at the list, or tries a game of it: if that fails, the list is still fresh.
    void browse(bool on) { browsing_ = on; }
    // Games of the home network (ids from net::kFirstLanId on), then those of the server that are not among them.
    const std::vector<net::ListingEntry>& games() const { return games_; }
    // Own open game, or empty when there is none (any more).
    void show(const std::optional<net::SessionInfo>& game);
    bool listed() const { return client_ && client_->listed(); }
    // Of the lobby server, once it was asked; stays known while a match runs and nothing is asked.
    const std::optional<net::NetAddress>& server_address() const { return address_; }
    // Talks to the lobby server or the home network. Their timeouts count in update ms, so an unattended run must not
    // step faster than the clock meanwhile.
    bool active() const { return client_ || lan_host_ || lan_search_; }

    // Once per frame, ms since the last call.
    void update(int ms);

private:
    void connect();
    void update_server(int ms);
    void update_lan(int ms);
    void merge();

    std::optional<LobbyAddress> server_;
    std::unique_ptr<net::HostLookup> lookup_;
    std::optional<net::NetAddress> address_;
    std::unique_ptr<net::LobbyClient> client_;
    bool failed_ = false;
    bool browsing_ = false;
    std::optional<net::SessionInfo> game_;
    bool game_changed_ = false;

    uint16_t lan_port_ = background_mode() ? 0 : net::kLanPort;
    std::unique_ptr<net::LanHost> lan_host_;
    std::unique_ptr<net::LanSearch> lan_search_;
    bool lan_host_failed_ = false;
    std::vector<net::ListingEntry> games_;
};

}  // namespace gruntz
