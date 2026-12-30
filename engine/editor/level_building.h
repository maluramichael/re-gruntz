#pragma once
// What the tools of the editor do with a level: paint tiles, place things, connect a switch. One call is one step for
// undo. An object that a tile cannot do without (a switch its TileTriggerSwitch) comes along by itself.
#include <optional>
#include <string>
#include <vector>

#include "editor/level_document.h"
#include "game/game.h"

namespace gruntz {

TilePos level_size(const LevelDocument& document);

// The first object of this kind on the tile.
std::optional<ObjectKey> object_on_tile(const LevelDocument& document, const std::string& logic, TilePos tile);

bool paint_tiles(LevelDocument& document, const std::vector<TilePos>& tiles, int32_t number);

// Decoration stands anywhere, everything else in the middle of a tile.
bool stands_free(const std::string& logic);

// A new object like `wanted` at this place in the level, in pixels. Tiles it names (editor/object_places.h) move
// along, a giant rock brings its nine tiles. Nothing: outside of the level, one of this kind is there already, or the
// mod is full.
std::optional<ObjectKey> place_object(LevelDocument& document, WwdObject wanted, int x, int y);
bool move_object(LevelDocument& document, const ObjectKey& key, int x, int y);
bool remove_object(LevelDocument& document, const ObjectKey& key);

// Links the two tiles, or takes the link away. One of them is a switch, the other one what it moves: a bridge, a
// pyramid, an arrow, the flag of a checkpoint, for a secret switch any tile. Two orange switches release each other.
struct Connection {
    bool changed = false;
    std::string message;
};
Connection connect_tiles(LevelDocument& document, TilePos a, TilePos b);

// Pairs (switch, what it moves) that this tile belongs to.
struct TileLink {
    TilePos from, to;
};
std::vector<TileLink> links_of_tile(const LevelDocument& document, TilePos tile);

}  // namespace gruntz
