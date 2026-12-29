#include "mods/mod_text.h"

#include <cstdint>
#include <stdexcept>

#include "core/file.h"

namespace gruntz {
namespace {

constexpr size_t kMaxTextFile = 4 << 20;

bool continues(char c) {
    return (static_cast<unsigned char>(c) & 0xc0) == 0x80;
}

}  // namespace

std::string utf8_to_font_text(const std::string& utf8) {
    std::string out;
    for (size_t i = 0; i < utf8.size();) {
        const unsigned char c = static_cast<unsigned char>(utf8[i]);
        unsigned code = c < 0x80 ? c : '?';
        size_t next = i + 1;
        while (c >= 0xc0 && next < utf8.size() && continues(utf8[next])) ++next;
        if ((c & 0xe0) == 0xc0 && next == i + 2) code = (unsigned(c & 0x1f) << 6) | unsigned(utf8[i + 1] & 0x3f);
        out += code < 0x100 ? static_cast<char>(code) : '?';
        i = next;
    }
    return out;
}

std::string read_mod_text(const std::string& path) {
    const std::vector<uint8_t> raw = read_file(path);
    if (raw.size() > kMaxTextFile) throw std::runtime_error("file too large: " + path);
    const std::string text(raw.begin(), raw.end());
    return text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? text.substr(3) : text;
}

std::string trimmed(const std::string& s) {
    const char* const blank = " \t\r\n";
    const size_t first = s.find_first_not_of(blank);
    return first == std::string::npos ? std::string() : s.substr(first, s.find_last_not_of(blank) - first + 1);
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> out;
    for (size_t start = 0; start < text.size();) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        out.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return out;
}

}  // namespace gruntz
