#pragma once
// Brücke zwischen Netz und Spiel (Karte 3440): Befehle in beide Richtungen und die Spiellogik als net::Simulation.
#include <cstdint>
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

// Darf ein Netzspiel diese Karte laden? Nur Battlez-Karten aus dem eigenen Archiv, nie eine Datei von der Platte:
// der Pfad kommt vom Host.
bool net_map_allowed(const GameData& data, const std::string& path);
// Größe und Prüfsumme der eigenen Kartendatei; false, wenn net_map_allowed nein sagt.
bool net_map_identity(const GameData& data, const std::string& path, uint32_t& size, uint32_t& hash);
// "GAME/MULTI/RUMBLE IN THE ROCKZ.WWD" is RUMBLE IN THE ROCKZ.
std::string map_title(const std::string& path);

}  // namespace gruntz
