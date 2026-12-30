#pragma once
// Brücke zwischen Netz und Spiel (Karte 3440): Befehle in beide Richtungen und die Spiellogik als net::Simulation.
#include <cstdint>
#include <optional>
#include <string>

#include "game/game.h"
#include "net/match.h"

namespace gruntz {

class GameData;

net::NetCommand to_net(const GameCommand& c);
GameCommand from_net(const net::NetCommand& c);

class NetSim : public net::Simulation {
public:
    explicit NetSim(Game& game) : game_(game) {}
    bool valid(const net::NetCommand& c) const override { return game_.valid_command(from_net(c)); }
    void apply(const net::NetCommand& c) override { game_.apply(from_net(c)); }
    void advance(int ms) override { game_.tick(uint32_t(ms)); }
    uint32_t checksum() const override { return game_.checksum(); }
    net::NetCommand leave_command(int seat) const override;

private:
    Game& game_;
};

// Is this the path of a Battlez map in the own archive? The path may come from the host.
bool net_map_allowed(const GameData& data, const std::string& path);

// The own copy of a map for a network game.
struct OwnMap {
    std::string level;  // to load it: path in the archive or file in the Custom folder
    uint32_t size = 0, hash = 0;
};
// map is a path net_map_allowed takes, or "CUSTOM/<file name>" (assets/custom_levels.h). Nothing when the own archive
// or Custom folder does not have it or when it is no map for a network game. Host and players ask the same function.
std::optional<OwnMap> own_net_map(const GameData& data, const std::string& custom_dir, const std::string& map);
// What a player has to do to get the map of the host, empty when the own copy is the same.
std::string net_map_problem(const std::optional<OwnMap>& own, const net::LobbyInfo& lobby);

// Watches in the lobby of a player whether the own map is the one of the host.
class MapWatch {
public:
    // Looks when the host has chosen another map, and from time to time while the own copy does not fit, as the player
    // may put the file there meanwhile. true when there is something new to tell the host.
    bool update(int ms, const GameData& data, const std::string& custom_dir, const net::LobbyInfo& lobby);
    const std::string& problem() const { return problem_; }

private:
    std::string map_;
    uint32_t size_ = 0, hash_ = 0;
    int since_ms_ = 0;
    std::string problem_;
};

// "GAME/MULTI/RUMBLE IN THE ROCKZ.WWD" is RUMBLE IN THE ROCKZ.
std::string map_title(const std::string& path);

}  // namespace gruntz
