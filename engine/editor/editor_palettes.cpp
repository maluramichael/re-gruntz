#include "editor/editor_palettes.h"

#include <algorithm>
#include <iterator>
#include <string>

#include "anim/grunt_anim.h"
#include "anim/object_anim.h"
#include "assets/rez_archive.h"
#include "editor/object_templates.h"
#include "game/items.h"
#include "game/tile_rules.h"
#include "scene/grunt_view.h"
#include "scene/level_view.h"
#include "scene/sprite_cache.h"

namespace gruntz {
namespace {

constexpr int kTileCell = 32, kObjectCell = 36;

struct TileGroup {
    const char* title;
    uint64_t traits;  // any of them
};
// The first one that fits, so a bridge above water is a bridge.
constexpr TileGroup kTileGroups[] = {
    {"Switchez", kTraitSwitch | kTraitLowSwitch},
    {"Pyramidz", kTraitPyramid | kTraitLowPyramid},
    {"Arrowz", kTraitArrow},
    {"Bridgez", kTraitTrigger | kTraitCrumble},
    {"Rockz and brickz", kTraitBreak | kTraitBrickz},
    {"Holez and spikez", kTraitHole | kTraitMound | kTraitPain},
    {"Deadly", kTraitDeath},
    {"Water", kTraitWater | kTraitFly},
    {"Hillz and wallz", kTraitHill | kTraitSolid | kTraitNogo},
};
constexpr size_t kGround = std::size(kTileGroups);

size_t tile_group(const TileRules& rules, int32_t number) {
    const TileGroup* const at = std::find_if(std::begin(kTileGroups), std::end(kTileGroups),
                                             [&](const TileGroup& g) { return rules.has(number, g.traits); });
    return size_t(at - std::begin(kTileGroups));
}

const Sprite* object_picture(SpriteCache& sprites, const WwdLevel& level, const WwdObject& o) {
    if (o.logic == "GruntStartingPoint") {
        // A toy cannot be seen on a grunt who does not play.
        const std::string toy = o.points ? std::string() : toy_from_index(o.damage);
        if (!toy.empty()) return sprites.frame("GAME/IMAGEZ/INGAMEICONZ/TOYZ/" + toy + "Z", 1);
        return GruntRenderer(sprites).sprite(starting_grunt_pose(o));
    }
    const std::vector<ObjectVisual> visuals = describe_object(level, o);
    if (!visuals.empty()) {
        const ObjectVisual& v = visuals.front();
        const SpriteClip* clip = v.animated ? sprites.clip(v.images, v.ani, v.color) : nullptr;
        if (clip && clip->first()) return clip->first();
        if (const Sprite* still = sprites.frame(v.images, v.still_frame, v.color)) return still;
    }
    constexpr int kFirstFrame = 1;
    return sprites.frame(level.resolve_image_set(o.image_set), kFirstFrame);  // also the marks for level builders
}

}  // namespace

TilePalette make_tile_palette(SpriteCache& sprites, const WwdLevel& level, int width) {
    constexpr int32_t kHighestTile = 999;  // three digits, 464 is the largest in the original levels
    const TileRules rules(level_area_number(level));
    const std::string folder = tile_folder(level, level.main_plane());
    std::vector<PicturePalette::Group> groups(kGround + 1);
    std::vector<std::vector<int32_t>> numbers(groups.size());
    for (size_t g = 0; g < kGround; ++g) groups[g].title = kTileGroups[g].title;
    groups[kGround].title = "Ground";
    for (int32_t n = 0; n <= kHighestTile; ++n) {
        if (!sprites.data().find(tile_file(folder, n))) continue;
        const size_t g = tile_group(rules, n);
        groups[g].items.push_back(
            {"Tile " + std::to_string(n) + ", " + rules.type_name(n), sprites.image(tile_file(folder, n))});
        numbers[g].push_back(n);
    }
    std::rotate(groups.begin(), groups.end() - 1, groups.end());
    std::rotate(numbers.begin(), numbers.end() - 1, numbers.end());
    TilePalette made{PicturePalette(groups, width, kTileCell), {}};
    for (const std::vector<int32_t>& of_group : numbers)
        made.numbers.insert(made.numbers.end(), of_group.begin(), of_group.end());
    return made;
}

ObjectPalette make_object_palette(SpriteCache& sprites, const WwdLevel& level, const std::vector<TemplateGroup>& groups,
                                  int width) {
    std::vector<PicturePalette::Group> shown;
    std::vector<WwdObject> objects;
    for (const TemplateGroup& g : groups) {
        PicturePalette::Group group{g.title, {}};
        for (const ObjectTemplate& t : g.templates) {
            group.items.push_back({t.label, object_picture(sprites, level, t.object)});
            objects.push_back(t.object);
        }
        shown.push_back(group);
    }
    return {PicturePalette(shown, width, kObjectCell), objects};
}

}  // namespace gruntz
