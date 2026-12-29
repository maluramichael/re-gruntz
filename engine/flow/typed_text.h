#pragma once
#include <string>
#include <vector>

namespace gruntz {

// The characters that keys pressed in this frame (flow/keys.h) stand for in a text field: letters, digits, '.', ':',
// '-' and space. Everything else types nothing.
std::string typed_text(const std::vector<int>& keys, bool shift);

}  // namespace gruntz
