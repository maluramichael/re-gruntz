#include "core/system_name.h"

namespace gruntz {

std::string system_name() {
#ifdef __APPLE__
    const std::string system = "macOS";
#else
    const std::string system = "Linux";
#endif
#if defined(__aarch64__) || defined(__arm64__)
    return system + " arm64";
#elif defined(__x86_64__)
    return system + " x86_64";
#else
    return system + " (other architecture)";
#endif
}

}  // namespace gruntz
