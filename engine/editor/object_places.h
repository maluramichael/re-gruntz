#pragma once
// Tiles that the numbers of an object name, apart from its own: where a teleporter leads, the way of a rain cloud, the
// post of a guard. Links with switches are in game/object_links.h.
#include <cstddef>
#include <string>
#include <vector>

#include "game/game.h"

namespace gruntz {

struct WwdObject;

struct ObjectPlace {
    std::string name;  // "leads to", "way 2"
    TilePos tile;
};

std::vector<ObjectPlace> object_places(const WwdObject& object);

// Does an object of this kind name tiles at all?
bool has_places(const WwdObject& object);

// Names `tile` as the place number `turn` of those the object can have, starting again after the last one. A way gets
// one more point, or loses its last one when that is `tile`. Says what was set, nothing: not possible.
std::string set_place(WwdObject& object, size_t turn, TilePos tile);

// Moves all places along, for an object that is copied to another spot. They stay inside of the level.
void shift_places(WwdObject& object, TilePos by, TilePos level_size);

}  // namespace gruntz
