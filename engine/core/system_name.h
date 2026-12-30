#pragma once
#include <string>

namespace gruntz {

// System and architecture for the log, e.g. "Windows 10.0.19045, x86 program on 64 bit Windows", "macOS arm64".
std::string system_name();

}  // namespace gruntz
