#pragma once
// Befehlsfolgen für die Mehrspieler-Tests (Karte 3440): Battlez-Karte aus GAME/MULTI laden und je Zug Befehle eines
// menschlichen Teams erzeugen, fest aus Zugnummer und Spielstand, damit Läufe wiederholbar sind.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "assets/world.h"
#include "game/game.h"

namespace gruntz::test {

inline const char* const kNetMap = "GAME/MULTI/RUMBLE IN THE ROCKZ.WWD";

// Plätze 0 bis humans-1 sind Menschen, die übrigen Computer (normal).
inline Game::BattleSetup net_setup(int humans) {
    Game::BattleSetup s;
    for (int t = 0; t < 4; ++t) s.difficulty[t] = t < humans ? -1 : 1;
    return s;
}

inline TilePos net_fort(const WwdLevel& level, int team) {
    for (const WwdObject& o : level.main_plane().objects)
        if (o.logic == "ExitTrigger" && o.smarts == team) return tile_at(o.x, o.y);
    return {};
}

// Was ein Spieler des Teams in Zug turn tut: Gruntz wählen und schicken (auch gegen fremde Forts, damit es zu Kämpfen
// kommt), Rahmen ziehen, Gegenstände der Maschine vergeben, gebackene Gruntz absetzen. view zeigt dieses Team.
inline std::vector<GameCommand> net_bot(const Game& view, const WwdLevel& level, uint32_t turn) {
    std::vector<GameCommand> out;
    const int team = view.local_team();
    if (turn % 5 != uint32_t(team)) return out;
    std::vector<GruntInfo> own;
    for (const GruntInfo& g : view.grunts())
        if (g.team == team && g.alive) own.push_back(g);
    const auto add = [&](GameCommand::Kind kind, int32_t a = 0, int32_t b = 0, int32_t c = 0, int32_t d = 0) {
        GameCommand g;
        g.kind = kind;
        g.a = a;
        g.b = b;
        g.c = c;
        g.d = d;
        g.team = uint8_t(team);
        out.push_back(g);
    };
    const std::vector<std::string> slots = view.machine_slots();
    for (int i = 0; i < int(slots.size()) && !own.empty(); ++i)
        if (!slots[size_t(i)].empty()) {
            add(GameCommand::Kind::GiveSlot, i, own[(turn / 5) % own.size()].id);
            break;
        }
    if (view.cooked_grunts() > 0)
        for (const WwdObject& o : level.main_plane().objects) {
            const TilePos p = tile_at(o.x, o.y);
            if (o.logic == "GruntCreationPoint" && o.smarts == team && !view.grunt_at(p)) {
                add(GameCommand::Kind::DropGrunt, p.x, p.y, 0);
                break;
            }
        }
    if (own.empty()) return out;
    const GruntInfo& g = own[(turn / 5) % own.size()];
    if (turn % 100 == uint32_t(team) + 50)
        add(GameCommand::Kind::SelectRect, 0, 0, view.tiles_x() * 32, view.tiles_y() * 32);
    else
        add(GameCommand::Kind::Select, g.id);
    const TilePos fort = net_fort(level, (team + 1 + int(turn / 200) % 3) % 4);
    if (turn % 15 == uint32_t(team)) {
        add(GameCommand::Kind::Move, tile_center(fort.x), tile_center(fort.y));
    } else {
        const int32_t dx = int32_t((turn * 7 + uint32_t(g.id)) % 9) - 4,
                      dy = int32_t((turn * 11 + uint32_t(g.id)) % 9) - 4;
        const int32_t x = std::max(0, std::min(view.tiles_x() - 1, g.tile.x + dx));
        const int32_t y = std::max(0, std::min(view.tiles_y() - 1, g.tile.y + dy));
        add(turn % 2 ? GameCommand::Kind::Use : GameCommand::Kind::Move, tile_center(x), tile_center(y));
    }
    return out;
}

}  // namespace gruntz::test
