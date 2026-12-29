#pragma once
// The lobby server a player has set (options.ini "lobby_server", switch -lobby): "host", "host:port" or "none".
// Checked by the engine and by the launcher (launcher/gruntz.cpp).
#include <cstdint>
#include <optional>
#include <string>

namespace gruntz {

constexpr uint16_t kLobbyPort = 26201;  // UDP
constexpr const char* kNoLobby = "none";
constexpr const char* kDefaultLobby = "games.devnetik.de:26201";

struct LobbyAddress {
    std::string host;
    uint16_t port = 0;
};

// Empty for "none" and for text that is no server.
std::optional<LobbyAddress> parse_lobby(const std::string& setting);
bool is_lobby_setting(const std::string& setting);

}  // namespace gruntz
