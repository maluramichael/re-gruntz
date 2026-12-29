// Changes that mods make to a running level (docs/modding.md). They go into the log of commands like the clicks of the
// player, so a saved game or a recording plays them again without the mod. Items travel as their pickup number
// (game/items.h).
#include "game/game.h"
#include "game/items.h"

namespace gruntz {
namespace {

constexpr int kFullHealth = 20;
constexpr int kSpells = 6;

}  // namespace

bool Game::mod_set_health(int32_t grunt_id, int health) {
    GruntInfo g;
    if (!grunt(grunt_id, g) || !g.alive || health < 1 || health > kFullHealth) return false;
    return begin_command(GameCommand::Kind::SetHealth, grunt_id, health) && set_health(grunt_id, health);
}

bool Game::mod_set_tool(int32_t grunt_id, const std::string& tool) {
    GruntInfo g;
    const int32_t number = pickup_index(tool);
    if (!grunt(grunt_id, g) || !g.alive || (!tool.empty() && !mod_may_give(tool, ItemType::Tool))) return false;
    return begin_command(GameCommand::Kind::SetTool, grunt_id, number) && give_tool(grunt_id, tool);
}

bool Game::mod_set_toy(int32_t grunt_id, const std::string& toy, int spell) {
    GruntInfo g;
    if (!grunt(grunt_id, g) || !g.alive || !mod_may_give(toy, ItemType::Toy) || spell < 0 || spell > kSpells)
        return false;
    return begin_command(GameCommand::Kind::SetToy, grunt_id, pickup_index(toy), spell) &&
           give_toy(grunt_id, toy, spell);
}

bool Game::mod_put_item(TilePos p, const std::string& item) {
    if (p.x < 0 || p.y < 0 || p.x >= tiles_x() || p.y >= tiles_y() || !mod_may_give(item, item_type(item)))
        return false;
    return begin_command(GameCommand::Kind::PutItem, p.x, p.y, pickup_index(item)) && drop_item(p, item);
}

void Game::apply_mod_command(const GameCommand& c) {
    switch (c.kind) {
        case GameCommand::Kind::SetHealth:
            mod_set_health(c.a, c.b);
            break;
        case GameCommand::Kind::SetTool:
            mod_set_tool(c.a, pickup_item(c.b));
            break;
        case GameCommand::Kind::SetToy:
            mod_set_toy(c.a, pickup_item(c.b), c.c);
            break;
        case GameCommand::Kind::PutItem:
            mod_put_item(TilePos{c.a, c.b}, pickup_item(c.c));
            break;
        default:
            break;
    }
}

}  // namespace gruntz
