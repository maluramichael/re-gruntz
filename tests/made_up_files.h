#pragma once
// Small valid files in the formats of the game, built from numbers, so that tests without game data have something to
// read and to damage. The layouts are described at the readers in engine/.
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "assets/world.h"

namespace gruntz::test {

class FileBuilder {
public:
    FileBuilder& u8(uint32_t v) { return put(v, 1); }
    FileBuilder& u16(uint32_t v) { return put(v, 2); }
    FileBuilder& u32(uint32_t v) { return put(v, 4); }
    FileBuilder& be16(uint32_t v) { return u8(v >> 8).u8(v); }
    FileBuilder& be32(uint32_t v) { return be16(v >> 16).be16(v); }
    FileBuilder& text(const std::string& s) {
        bytes_.insert(bytes_.end(), s.begin(), s.end());
        return *this;
    }
    FileBuilder& cstring(const std::string& s) { return text(s).u8(0); }
    FileBuilder& fill(size_t count, uint8_t value) {
        bytes_.insert(bytes_.end(), count, value);
        return *this;
    }
    FileBuilder& add(const std::vector<uint8_t>& more) {
        bytes_.insert(bytes_.end(), more.begin(), more.end());
        return *this;
    }
    // Zeros up to the position `end`.
    FileBuilder& up_to(size_t end) { return fill(end - bytes_.size(), 0); }
    FileBuilder& set_u32(size_t at, uint32_t v) {
        std::memcpy(bytes_.data() + at, &v, sizeof(v));
        return *this;
    }
    size_t size() const { return bytes_.size(); }
    std::vector<uint8_t> done() const { return bytes_; }

private:
    FileBuilder& put(uint32_t v, int width) {
        for (int i = 0; i < width; ++i) bytes_.push_back(uint8_t(v >> (8 * i)));
        return *this;
    }
    std::vector<uint8_t> bytes_;
};

// RIFF chunk (little-endian size) and IFF chunk (big-endian size), both padded to an even length.
inline std::vector<uint8_t> riff_chunk(const std::string& id, const std::vector<uint8_t>& body) {
    return FileBuilder().text(id).u32(uint32_t(body.size())).add(body).fill(body.size() % 2, 0).done();
}
inline std::vector<uint8_t> iff_chunk(const std::string& id, const std::vector<uint8_t>& body) {
    return FileBuilder().text(id).be32(uint32_t(body.size())).add(body).fill(body.size() % 2, 0).done();
}

// Positions in made_up_level().
constexpr size_t kWwdPlaneHeader = WwdLevel::kHeaderSize;
constexpr size_t kWwdTileWidth = kWwdPlaneHeader + 88;
constexpr size_t kWwdTilesX = kWwdPlaneHeader + 96, kWwdTilesY = kWwdPlaneHeader + 100;
constexpr size_t kWwdObjectCount = kWwdPlaneHeader + 128;
constexpr size_t kWwdTiles = kWwdPlaneHeader + 160;

// An uncompressed level of 8 x 6 tiles in area 1 with one grunt.
inline std::vector<uint8_t> made_up_level() {
    constexpr uint32_t kWidth = 8, kHeight = 6, kTile = 32;
    const uint32_t image_sets = uint32_t(kWwdTiles) + kWidth * kHeight * 4;
    const uint32_t objects = image_sets + 7;
    const std::string logic = "GruntStartingPoint";
    const uint32_t descriptions = objects + 284 + uint32_t(logic.size());
    FileBuilder b;
    b.u32(WwdLevel::kHeaderSize).u32(0).u32(0).u32(0).cstring("Made up");
    b.up_to(0x1d0).cstring("\\AREA1\\TILEZ");
    b.up_to(0x2d0).u32(64).u32(64).u32(0).u32(1).u32(WwdLevel::kHeaderSize).u32(descriptions);
    b.up_to(0x374).cstring("AREA1\\IMAGEZ").up_to(0x574).cstring("LEVEL").up_to(WwdLevel::kHeaderSize);
    b.u32(160).u32(0).u32(WwdPlane::kMainPlane).u32(0).cstring("Action").up_to(kWwdPlaneHeader + 80);
    b.u32(kWidth * kTile).u32(kHeight * kTile).u32(kTile).u32(kTile).u32(kWidth).u32(kHeight).u32(0).u32(0);
    b.u32(100).u32(100).u32(0).u32(1).u32(1).u32(uint32_t(kWwdTiles)).u32(image_sets).u32(objects);
    b.up_to(kWwdTiles);
    for (uint32_t i = 0; i < kWidth * kHeight; ++i) b.u32(1);
    b.cstring("ACTION");
    b.u32(1).u32(0).u32(uint32_t(logic.size())).u32(0).u32(0).u32(80).u32(80);
    b.up_to(objects + 284).text(logic);
    b.u32(32).u32(0).u32(1).fill(20, 0).u32(1).u32(0).u32(kTile).u32(kTile).u32(0);
    return b.done();
}

inline std::vector<uint8_t> made_up_pid(uint32_t flags) {
    FileBuilder b;
    b.u32(10).u32(flags).u32(16).u32(4).u32(0).u32(0).u32(0).u32(0);
    for (int row = 0; row < 4; ++row) {
        if (flags & 32)
            b.u8(128 + 8).u8(8).fill(8, 7);
        else
            b.u8(192 + 8).u8(5).fill(8, 7);
    }
    if (flags & 128) b.fill(768, 0x55);
    return b.done();
}

inline std::vector<uint8_t> made_up_pcx(uint32_t planes) {
    constexpr uint32_t kSide = 16;
    FileBuilder b;
    b.u8(10).u8(5).u8(1).u8(8).u16(0).u16(0).u16(kSide - 1).u16(kSide - 1);
    b.up_to(0x41).u8(planes).u16(kSide).up_to(128);
    for (uint32_t line = 0; line < kSide * planes; ++line) b.u8(0xc0 + kSide).u8(line);
    if (planes == 1) b.u8(0x0c).fill(768, 0x33);
    return b.done();
}

inline std::vector<uint8_t> made_up_font() {
    FileBuilder b;
    b.u32(128);
    for (uint32_t i = 0; i < 128; ++i) b.u32(3).u32(4).fill(12, uint8_t(i * 2));
    return b.done();
}

inline std::vector<uint8_t> made_up_animation() {
    const std::string images = "GAME_IMAGEZ_COIN";
    FileBuilder b;
    b.up_to(12).u32(4).u32(uint32_t(images.size())).up_to(32).text(images);
    for (uint32_t i = 0; i < 4; ++i) {
        const bool event = i == 2;
        b.u16(event ? 2 : 0).fill(6, 0).u16(i + 1).u16(100).fill(8, 0);
        if (event) b.cstring("GAME_COIN");
    }
    return b.done();
}

inline std::vector<uint8_t> made_up_wave(uint32_t bits, uint32_t channels) {
    const std::vector<uint8_t> format = FileBuilder().u16(1).u16(channels).u32(22050).u32(0).u16(0).u16(bits).done();
    const std::vector<uint8_t> chunks = FileBuilder()
                                            .text("WAVE")
                                            .add(riff_chunk("fmt ", format))
                                            .add(riff_chunk("data", std::vector<uint8_t>(64, 0x40)))
                                            .done();
    return riff_chunk("RIFF", chunks);
}

// One piece of XMI music with a note, a tempo and the given events in front of the end mark.
inline std::vector<uint8_t> made_up_music(const std::vector<uint8_t>& events) {
    const std::vector<uint8_t> evnt = FileBuilder()
                                          .u8(0xc0)
                                          .u8(5)
                                          .u8(0xff)
                                          .u8(0x51)
                                          .u8(3)
                                          .u8(7)
                                          .u8(0xa1)
                                          .u8(0x20)
                                          .u8(0x90)
                                          .u8(60)
                                          .u8(100)
                                          .u8(20)
                                          .add(events)
                                          .u8(30)
                                          .u8(0xff)
                                          .u8(0x2f)
                                          .u8(0)
                                          .done();
    const std::vector<uint8_t> form = iff_chunk("FORM", FileBuilder().text("XMID").add(iff_chunk("EVNT", evnt)).done());
    const std::vector<uint8_t> info = iff_chunk("INFO", FileBuilder().u16(1).done());
    return FileBuilder()
        .add(iff_chunk("FORM", FileBuilder().text("XDIR").add(info).done()))
        .add(iff_chunk("CAT ", FileBuilder().text("XMID").add(form).done()))
        .done();
}

// One looped wave of a sound bank (DLS) with the given sample rate and loop.
struct MadeUpWave {
    uint32_t rate = 22050, loop_start = 0, loop_length = 32;
};
inline std::vector<uint8_t> made_up_sound_bank(const MadeUpWave& wave) {
    const auto list = [](const std::string& kind, const std::vector<uint8_t>& body) {
        return riff_chunk("LIST", FileBuilder().text(kind).add(body).done());
    };
    const std::vector<uint8_t> sample_info = FileBuilder()
                                                 .u32(20)
                                                 .u16(60)
                                                 .u16(0)
                                                 .u32(0)
                                                 .u32(0)
                                                 .u32(1)
                                                 .u32(16)
                                                 .u32(0)
                                                 .u32(wave.loop_start)
                                                 .u32(wave.loop_length)
                                                 .done();
    const std::vector<uint8_t> format = FileBuilder().u16(1).u16(1).u32(wave.rate).u32(0).u16(2).u16(16).done();
    const std::vector<uint8_t> articulation =
        FileBuilder().u32(8).u32(1).u16(0).u16(0).u16(0x206).u16(0).u32(0x80000000u).done();
    const std::vector<uint8_t> region =
        FileBuilder()
            .add(riff_chunk("rgnh", FileBuilder().u16(0).u16(127).u16(0).u16(127).u16(0).u16(0).done()))
            .add(riff_chunk("wsmp", sample_info))
            .add(riff_chunk("wlnk", FileBuilder().fill(12, 0).done()))
            .add(list("lart", riff_chunk("art1", articulation)))
            .done();
    const std::vector<uint8_t> instrument = FileBuilder()
                                                .add(riff_chunk("insh", FileBuilder().u32(1).u32(0).u32(0).done()))
                                                .add(list("lrgn", list("rgn ", region)))
                                                .done();
    const std::vector<uint8_t> pool = list(
        "wave",
        FileBuilder().add(riff_chunk("fmt ", format)).add(riff_chunk("data", std::vector<uint8_t>(64, 0x20))).done());
    return riff_chunk("RIFF", FileBuilder()
                                  .text("DLS ")
                                  .add(list("lins", list("ins ", instrument)))
                                  .add(riff_chunk("ptbl", FileBuilder().u32(8).u32(1).u32(0).done()))
                                  .add(list("wvpl", pool))
                                  .done());
}

// A Smacker film of 8 x 8 pixels with 8 bit sound. The four trees are missing (one zero bit each), so every block is
// one of two colours. Each frame has a palette block, a sound block and 8 bytes of picture.
constexpr size_t kSmkFrames = 12, kSmkRate = 16, kSmkTreesSize = 52, kSmkSound = 72, kSmkFrameSizes = 104;
constexpr uint32_t kSmkSoundPresent = 0x40000000u, kSmkSoundPacked = 0x80000000u;
inline std::vector<uint8_t> made_up_film(uint32_t frames, uint32_t sound_flags) {
    const std::vector<uint8_t> frame = FileBuilder()
                                           .u8(2)
                                           .fill(7, 0x81)
                                           .u32(12)
                                           .u32(sound_flags & kSmkSoundPacked ? 16 : 0x40404040u)
                                           .u32(0x1f)
                                           .fill(8, 0)
                                           .done();
    FileBuilder b;
    b.text("SMK2").u32(8).u32(8).u32(frames).u32(100).u32(0);
    b.up_to(kSmkTreesSize).u32(4).up_to(kSmkSound).u32(sound_flags | 22050).up_to(kSmkFrameSizes);
    for (uint32_t i = 0; i < frames; ++i) b.u32(uint32_t(frame.size()));
    b.fill(frames, 3).u32(0);
    for (uint32_t i = 0; i < frames; ++i) b.add(frame);
    return b.done();
}

// A REZ archive: header, the files, then the directories with the root at the end.
struct RezBuilder {
    static std::vector<uint8_t> file_entry(uint32_t offset, uint32_t size, const std::string& name) {
        return FileBuilder().u32(0).u32(offset).u32(size).u32(0).u32(1).u32(0x504944).u32(0).cstring(name).u8(0).done();
    }
    static std::vector<uint8_t> folder_entry(uint32_t offset, uint32_t size, const std::string& name) {
        return FileBuilder().u32(1).u32(offset).u32(size).u32(0).cstring(name).done();
    }
    static std::vector<uint8_t> archive(const std::vector<uint8_t>& content, const std::vector<uint8_t>& root) {
        const uint32_t root_offset = uint32_t(kStart + content.size());
        return FileBuilder()
            .fill(127, ' ')
            .u32(1)
            .u32(root_offset)
            .u32(uint32_t(root.size()))
            .up_to(kStart)
            .add(content)
            .add(root)
            .done();
    }
    static constexpr size_t kStart = 168;
};

inline std::vector<uint8_t> made_up_archive() {
    const uint32_t start = uint32_t(RezBuilder::kStart);
    const std::vector<uint8_t> folder = RezBuilder::file_entry(start, 16, "001");
    const std::vector<uint8_t> content = FileBuilder().fill(16, 1).add(folder).done();
    const std::vector<uint8_t> root = FileBuilder()
                                          .add(RezBuilder::folder_entry(start + 16, uint32_t(folder.size()), "AREA1"))
                                          .add(RezBuilder::file_entry(start, 8, "TITLE"))
                                          .done();
    return RezBuilder::archive(content, root);
}

}  // namespace gruntz::test
