#pragma once
// Background mode for test runs, see re/background.h. Here: GRUNTZ_BACKGROUND=1 or -background; gruntz.exe then sets
// the variable itself (set_background_mode) so child processes inherit it, -shot, -quit and -script do too.
// gruntz.ini is neither read nor written.
#include "re/background.h"

#include <cstdlib>

namespace gruntz {

inline bool background_mode() {
    return re::background_mode("GRUNTZ_BACKGROUND");
}

// Switch it on for this process and its children.
inline void set_background_mode() {
#ifdef _WIN32
    _putenv_s("GRUNTZ_BACKGROUND", "1");
#else
    setenv("GRUNTZ_BACKGROUND", "1", 1);
#endif
}

}  // namespace gruntz
