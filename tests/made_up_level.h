#pragma once
// Small valid levels (WWD) built from numbers, see made_up_files.h.
#include <cstdint>
#include <string>
#include <vector>

#include "assets/world.h"
#include "made_up_files.h"

namespace gruntz::test {

// Positions in made_up_level().
constexpr size_t kWwdPlaneHeader = WwdLevel::kHeaderSize;
constexpr size_t kWwdTileWidth = kWwdPlaneHeader + 88;
constexpr size_t kWwdTilesX = kWwdPlaneHeader + 96, kWwdTilesY = kWwdPlaneHeader + 100;
constexpr size_t kWwdObjectCount = kWwdPlaneHeader + 128;
constexpr size_t kWwdTiles = kWwdPlaneHeader + 160;

struct MadeUpObject {
    std::string logic;
    uint32_t tile_x = 0, tile_y = 0;
    uint32_t smarts = 0;  // the team
};

// An uncompressed level in area 1, every tile can be walked on.
inline std::vector<uint8_t> made_up_level(const std::string& name, uint32_t width, uint32_t height,
                                          const std::vector<MadeUpObject>& things) {
    constexpr uint32_t kTile = 32, kFixedPart = 284, kSmarts = 68;
    const uint32_t image_sets = uint32_t(kWwdTiles) + width * height * 4;
    const uint32_t objects = image_sets + 7;
    FileBuilder list;
    for (const MadeUpObject& o : things) {
        const size_t start = list.size();
        list.u32(uint32_t(&o - things.data()) + 1).u32(0).u32(uint32_t(o.logic.size())).u32(0).u32(0);
        list.u32(o.tile_x * kTile + 16).u32(o.tile_y * kTile + 16).up_to(start + kSmarts).u32(o.smarts);
        list.up_to(start + kFixedPart).text(o.logic);
    }
    const uint32_t descriptions = objects + uint32_t(list.size());
    FileBuilder b;
    b.u32(WwdLevel::kHeaderSize).u32(0).u32(0).u32(0).cstring(name);
    b.up_to(0x1d0).cstring("\\AREA1\\TILEZ");
    b.up_to(0x2d0).u32(64).u32(64).u32(0).u32(1).u32(WwdLevel::kHeaderSize).u32(descriptions);
    b.up_to(0x374).cstring("AREA1\\IMAGEZ").up_to(0x574).cstring("LEVEL").up_to(WwdLevel::kHeaderSize);
    b.u32(160).u32(0).u32(WwdPlane::kMainPlane).u32(0).cstring("Action").up_to(kWwdPlaneHeader + 80);
    b.u32(width * kTile).u32(height * kTile).u32(kTile).u32(kTile).u32(width).u32(height).u32(0).u32(0);
    b.u32(100)
        .u32(100)
        .u32(0)
        .u32(1)
        .u32(uint32_t(things.size()))
        .u32(uint32_t(kWwdTiles))
        .u32(image_sets)
        .u32(objects);
    b.up_to(kWwdTiles);
    for (uint32_t i = 0; i < width * height; ++i) b.u32(1);
    b.cstring("ACTION");
    b.add(list.done());
    b.u32(32).u32(0).u32(1).fill(20, 0).u32(1).u32(0).u32(kTile).u32(kTile).u32(0);
    return b.done();
}

// 8 x 6 tiles with one grunt.
inline std::vector<uint8_t> made_up_level() {
    return made_up_level("Made up", 8, 6, {{"GruntStartingPoint", 2, 2}});
}

// A Battlez map for two: each team has its fort and three places for gruntz on its side.
inline std::vector<uint8_t> made_up_battle_level() {
    return made_up_level("Gruntz - Battlez 99", 90, 20,
                         {{"ExitTrigger", 3, 10, 0},
                          {"GruntCreationPoint", 6, 7, 0},
                          {"GruntCreationPoint", 6, 10, 0},
                          {"GruntCreationPoint", 6, 13, 0},
                          {"ExitTrigger", 86, 10, 1},
                          {"GruntCreationPoint", 83, 7, 1},
                          {"GruntCreationPoint", 83, 10, 1},
                          {"GruntCreationPoint", 83, 13, 1}});
}

}  // namespace gruntz::test
