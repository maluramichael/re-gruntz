#include "core/file.h"

#ifdef _WIN32
#include "core/wide_win32.h"
#endif

namespace gruntz {

std::string native_line_ends(const std::string& text) {
#ifdef _WIN32
    std::string out;
    for (const char c : text) {
        if (c == '\n') out += '\r';
        out += c;
    }
    return out;
#else
    return text;
#endif
}

bool read_text_file(const std::string& path, std::string& text) {
    std::string bytes;
    if (!re::read_file(path, &bytes)) return false;
#ifdef _WIN32
    for (size_t at = 0; (at = bytes.find("\r\n", at)) != std::string::npos;) bytes.erase(at, 1);
#endif
    text = bytes;
    return true;
}

bool write_text_file(const std::string& path, const std::string& text) {
    return re::write_file(path, native_line_ends(text));
}

std::istringstream text_stream(const std::string& path) {
    std::string text;
    read_text_file(path, text);
    return std::istringstream(text);
}

std::string utf8_or_ansi(const std::string& bytes) {
#ifdef _WIN32
    if (narrow(wide(bytes)) != bytes) return re::from_ansi(bytes);  // not UTF-8: it does not survive the way back
#endif
    return bytes;
}

}  // namespace gruntz
