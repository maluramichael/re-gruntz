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
// The anonymous match report (flow/match_reporter.h): the names it carries and the page that explains it.
constexpr const char* kReportGame = "gruntz";  // the lobby server counts only reports of this name
constexpr const char* kReportMode = "battlez";
constexpr const char* kReportPage = "https://games.devnetik.de/match-report";

struct LobbyAddress {
    std::string host;
    uint16_t port = 0;
};

// Empty for "none" and for text that is no server.
std::optional<LobbyAddress> parse_lobby(const std::string& setting);
bool is_lobby_setting(const std::string& setting);

}  // namespace gruntz
