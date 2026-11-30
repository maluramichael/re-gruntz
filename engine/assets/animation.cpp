#include "assets/animation.h"

#include <stdexcept>

namespace gruntz {
namespace {
constexpr size_t kHeaderSize = 32;
constexpr size_t kFrameSize = 20;
constexpr uint16_t kFrameHasEvent = 2;
constexpr uint32_t kMaxFrames = 10000;
}  // namespace

Animation Animation::decode(ByteView data) {
    const uint32_t frame_count = data.read<uint32_t>(0x0c);
    const uint32_t path_length = data.read<uint32_t>(0x10);
    if (frame_count > kMaxFrames) throw std::runtime_error("ANI: unplausible Bildanzahl");
    ByteReader r(data, kHeaderSize);
    Animation a;
    a.image_set = r.chars(path_length);
    a.frames.reserve(frame_count);
    for (uint32_t i = 0; i < frame_count; ++i) {
        const size_t start = r.pos();
        AnimationFrame f;
        f.flags = r.u16();
        r.seek(start + 8);
        f.image = r.u16();
        f.duration_ms = r.u16();
        r.seek(start + kFrameSize);
        if (f.flags & kFrameHasEvent) f.event = r.cstring();
        a.frames.push_back(std::move(f));
    }
    return a;
}

int Animation::total_duration_ms() const {
    int sum = 0;
    for (const AnimationFrame& f : frames) sum += f.duration_ms;
    return sum;
}

}  // namespace gruntz
