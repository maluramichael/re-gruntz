#include "gfx/dissolve.h"

#include <algorithm>

#include "gfx/surface.h"

namespace gruntz {

void Dissolve::apply(Surface& screen, int id, int ms) {
    const size_t n = size_t(screen.width()) * size_t(screen.height());
    uint32_t* px = screen.pixels();
    const bool same_size = last_.size() == n && width_ == screen.width();
    if (id != id_) {
        if (id >= 0 && id_ >= 0 && same_size) {
            from_ = last_;
            elapsed_ = 0;
        } else {
            elapsed_ = kMs;
        }
        id_ = id;
    }
    if (!same_size) elapsed_ = kMs;
    if (elapsed_ < kMs) {
        elapsed_ = (std::min)(kMs, elapsed_ + (std::max)(0, ms));
        // Feste Streuung je Pixel (Multiplikation nach Knuth): welche Pixel schon neu sind, wächst mit der Zeit.
        for (size_t i = 0; i < n; ++i)
            if (int((uint32_t(i) * 2654435761u >> 12) % uint32_t(kMs)) >= elapsed_) px[i] = from_[i];
    }
    width_ = screen.width();
    last_.assign(px, px + n);
}

}  // namespace gruntz
