#pragma once
// What a mod changes in a level: only the differences to the original, by tile and by value of an object, never data of
// the game itself. The text form lies in <mods>/<mod>/levels/*.diff and is written by the editor (docs/editor.md):
//   re-gruntz level diff 1
//   level AREA1/WORLDZ/LEVEL1.WWD
//   original 5f3a90c1                  checksum of the original level the editor had, another one is only a warning
//   tile 12 7 = 45                     tile of the main plane, x y = number, -1 is empty
//   object 123 x = 640                 a value (mods/object_fields.h) of the object with the id 123
//   object 123#2 smarts = 1            ids are not unique in the original levels: the second object with that id
//   remove 77
//   add 1000000                        new object, ids from kFirstNewObject on, its values follow as object lines
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "assets/world.h"

namespace gruntz {

constexpr int32_t kFirstNewObject = 1000000;  // the original levels use 1 to 36097
constexpr size_t kMaxNewObjects = 10000;      // of one mod, the largest original level has 1281 objects

struct ObjectKey {
    int32_t id = 0;
    int32_t nth = 1;  // the how manieth object with this id in the file
    bool operator<(const ObjectKey& o) const { return id != o.id ? id < o.id : nth < o.nth; }
    bool operator==(const ObjectKey& o) const { return id == o.id && nth == o.nth; }
    bool operator!=(const ObjectKey& o) const { return !(*this == o); }
};
std::string key_text(const ObjectKey& key);  // "123", "123#2"

struct ObjectDiff {
    enum class Kind { Changed, Added, Removed };
    Kind kind = Kind::Changed;
    std::map<std::string, std::string> fields;  // name -> value as field_value writes it
    bool operator==(const ObjectDiff& o) const { return kind == o.kind && fields == o.fields; }
};

struct LevelDiff {
    std::string level;                                     // archive path
    uint32_t original = 0;                                 // level_checksum of the original
    std::map<std::pair<int32_t, int32_t>, int32_t> tiles;  // (y, x) -> number
    std::map<ObjectKey, ObjectDiff> objects;

    bool empty() const { return tiles.empty() && objects.empty(); }
    bool operator==(const LevelDiff& o) const {
        return level == o.level && original == o.original && tiles == o.tiles && objects == o.objects;
    }
    bool operator!=(const LevelDiff& o) const { return !(*this == o); }
};

// The id for one more new object.
int32_t next_new_id(const LevelDiff& diff);

// Over the tiles and objects of the main plane, that is what a diff can change.
uint32_t level_checksum(const WwdLevel& level);
// 0 without a change, otherwise a number for exactly these changes. A saved game only fits the level it was played in.
uint32_t diff_fingerprint(const LevelDiff& diff);

std::string format_diff(const LevelDiff& diff);
// Throws std::runtime_error with the line when the text is no valid diff.
LevelDiff parse_diff(const std::string& text);

// Both changes together, where both change the same tile or value `top` wins. New objects of both stay apart.
LevelDiff merge_diffs(const LevelDiff& bottom, const LevelDiff& top);

// Do both change the same tile or the same value of an object, or does one remove what the other changes?
bool diffs_collide(const LevelDiff& a, const LevelDiff& b);

struct PatchedLevel {
    WwdLevel level;
    std::vector<ObjectKey> keys;  // of level.main_plane().objects, in the same order
    size_t skipped = 0;           // changes of tiles and objects that this level does not have
};
PatchedLevel apply_diff(const WwdLevel& original, const LevelDiff& diff);

}  // namespace gruntz
