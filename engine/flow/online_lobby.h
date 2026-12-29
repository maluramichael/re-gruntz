#pragma once
// The lobby server as the menu uses it (docs/module-netz.md): from the setting of the player to the list of open games.
// Asks the server only while the list is on screen or an own game is open, never before.
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/lobby_setting.h"
#include "net/host_lookup.h"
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
    State state() const;

    void browse(bool on) { browsing_ = on; }
    const std::vector<net::ListingEntry>& games() const;
    // Own open game, or empty when there is none (any more).
    void show(const std::optional<net::SessionInfo>& game);
    bool listed() const { return client_ && client_->listed(); }

    // Once per frame, ms since the last call.
    void update(int ms);

private:
    void connect();

    std::optional<LobbyAddress> server_;
    std::unique_ptr<net::HostLookup> lookup_;
    std::unique_ptr<net::LobbyClient> client_;
    bool failed_ = false;
    bool browsing_ = false;
    std::optional<net::SessionInfo> game_;
    bool game_changed_ = false;
};

}  // namespace gruntz
