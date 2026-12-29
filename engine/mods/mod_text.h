#pragma once
#include <string>
#include <vector>

namespace gruntz::mods {

// UTF-8 to Windows-1252, the code of the game's fonts: characters up to U+00FF keep their code, others become '?'.
std::string utf8_to_font_text(const std::string& utf8);

// A text file of a mod without the byte order mark. Throws when it cannot be read.
std::string read_mod_text(const std::string& path);

std::string trimmed(const std::string& s);
std::vector<std::string> lines_of(const std::string& text);

}  // namespace gruntz::mods
