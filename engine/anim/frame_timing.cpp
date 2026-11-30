#include "anim/frame_timing.h"

#include "assets/animation.h"

namespace gruntz {

std::vector<FrameTiming> frame_timings(const Animation& a) {
    std::vector<FrameTiming> out;
    out.reserve(a.frames.size());
    for (const AnimationFrame& f : a.frames) out.push_back({int(f.duration_ms), f.image != 0});
    return out;
}

int total_duration_ms(const std::vector<FrameTiming>& frames) {
    int sum = 0;
    for (const FrameTiming& f : frames) sum += f.duration_ms;
    return sum;
}

int frame_at_time(const std::vector<FrameTiming>& frames, int32_t time_ms, PlayMode mode) {
    if (frames.empty()) return -1;
    const int total = total_duration_ms(frames);
    int last_timed = int(frames.size()) - 1;  // letztes Bild mit Dauer > 0 (Endmarke mit Dauer 0 zählt nicht)
    while (last_timed > 0 && frames[size_t(last_timed)].duration_ms <= 0) --last_timed;
    if (total <= 0) return last_timed;

    int32_t t = time_ms < 0 ? 0 : time_ms;
    if (mode == PlayMode::Loop) {
        t %= total;
    } else if (t >= total) {
        return last_timed;
    }
    for (size_t i = 0; i < frames.size(); ++i) {
        if (t < frames[i].duration_ms) return int(i);
        t -= frames[i].duration_ms;
    }
    return int(frames.size()) - 1;  // nicht erreichbar, t < total
}

}  // namespace gruntz
