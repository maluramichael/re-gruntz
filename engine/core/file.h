#pragma once
#include <cstdint>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "re/file.h"

// Files and folders under the names of this engine, on top of anvil (re/file.h). Every path and file name is UTF-8, on
// Windows too.
namespace gruntz {

using re::file_exists;
using re::MappedFile;
using re::remove_file;

// Throws std::runtime_error with the path when the file cannot be read.
inline std::vector<uint8_t> read_file(const std::string& path) {
    return re::load_file(path);
}
// Replaces the file as a whole, creates missing folders; throws std::runtime_error with the path.
inline void write_file(const std::string& path, const std::vector<uint8_t>& data) {
    if (!re::write_file(path, data)) throw std::runtime_error("cannot write file: " + path);
}
inline std::string path_join(const std::string& dir, const std::string& name) {
    return re::join_path(dir, name);
}
inline bool directory_exists(const std::string& path) {
    return re::dir_exists(path);
}
inline bool make_directory(const std::string& dir) {
    return re::make_dirs(dir);
}
inline std::string exe_directory() {
    return re::executable_dir();
}

// text_file.cpp

// The line ends of the system for text with "\n": "\r\n" on Windows.
std::string native_line_ends(const std::string& text);
// With native line ends in the file and "\n" in memory. false when the file cannot be read or written.
bool read_text_file(const std::string& path, std::string& text);
bool write_text_file(const std::string& path, const std::string& text);
// The text of the file as a stream for a line parser; empty when the file cannot be read.
std::istringstream text_stream(const std::string& path);
// A value from a file that versions up to 0.11.0 wrote in the ANSI code page of Windows and newer ones in UTF-8.
std::string utf8_or_ansi(const std::string& bytes);

// folders.cpp

// Names of the files in dir with this ending in any case (".wwd", "" for all), sorted; empty without the folder.
std::vector<std::string> list_files(const std::string& dir, const std::string& ending);
struct DirEntry {
    std::string name;  // without the path
    bool is_directory = false;
};
// Everything in dir except "." and "..", sorted by name; empty without the folder.
std::vector<DirEntry> list_directory(const std::string& dir);

// Folder for settings, saves and the log, and the default folder of the game data. The folder of the exe, except in a
// macOS app bundle: nothing may be written there (signature, lost on update), so it is the game folder outside of it.
std::string program_directory();

// Read-only files that ship with the program (routes). The folder of the exe, in an app bundle Contents/Resources.
std::string resource_directory();

// The rules behind the two, for tests: exe_dir as from exe_directory(), home is the home folder of the user.
std::string program_directory_for(const std::string& exe_dir, const std::string& home);
std::string resource_directory_for(const std::string& exe_dir);

}  // namespace gruntz
