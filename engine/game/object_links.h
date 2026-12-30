#pragma once
// Which tiles a trigger, a switch or a checkpoint flag of a level is linked with. Read by the game, written by the
// level editor.
#include <cstddef>
#include <vector>

#include "game/game.h"

namespace gruntz {

struct WwdObject;

constexpr size_t kMaxLinks = 12;

// Every value other than 0 in move_rect, hit_rect and attack_rect is x * 256 + y of a tile (Dizgruntled buildLogic.ts
// getLinks).
std::vector<TilePos> read_links(const WwdObject& object);
// false, and the object as it was, when there are too many or a tile cannot be written (0, 0 stands for "none").
bool write_links(WwdObject& object, const std::vector<TilePos>& links);

}  // namespace gruntz
