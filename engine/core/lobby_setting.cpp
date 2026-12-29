#include "core/lobby_setting.h"

#include <algorithm>

namespace gruntz {

namespace {

constexpr size_t kMaxHost = 253;  // longest name in the DNS

bool is_host_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-';
}

// 0: not a port.
uint16_t parse_port(const std::string& text) {
    if (text.empty() || text.size() > 5) return 0;
    if (!std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; })) return 0;
    const int port = std::stoi(text);
    return port <= 65535 ? uint16_t(port) : uint16_t(0);
}

}  // namespace

std::optional<LobbyAddress> parse_lobby(const std::string& setting) {
    if (setting == kNoLobby) return std::nullopt;
    LobbyAddress out;
    const size_t colon = setting.find(':');
    out.host = setting.substr(0, colon);
    out.port = colon == std::string::npos ? kLobbyPort : parse_port(setting.substr(colon + 1));
    const bool good = !out.host.empty() && out.host.size() <= kMaxHost && out.port != 0 &&
                      std::all_of(out.host.begin(), out.host.end(), is_host_char);
    return good ? std::optional(out) : std::nullopt;
}

bool is_lobby_setting(const std::string& setting) {
    return setting == kNoLobby || parse_lobby(setting).has_value();
}

}  // namespace gruntz
