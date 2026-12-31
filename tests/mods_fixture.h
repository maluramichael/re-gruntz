#pragma once
// Folders with small mods for tests/test_mods*.cpp, below the temporary folder.
#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "check.h"
#include "core/file.h"
#include "re/launcher/system.h"

namespace gruntz::test {

// Everything in it, the folder itself stays.
inline void remove_files(const std::string& dir) {
    for (const DirEntry& e : list_directory(dir)) {
        const std::string path = path_join(dir, e.name);
        if (e.is_directory) {
            remove_files(path);
            re::remove_dir(path);
        } else {
            remove_file(path);
        }
    }
}

// A mods folder without files, one per test case.
inline std::string fresh_mods(const std::string& name) {
    const std::string temp = re::launcher::env_value("TEMP");
    const std::string dir = path_join(path_join(temp, "re-gruntz-mods-test"), name);
    re::launcher::make_dirs(dir);
    remove_files(dir);
    return dir;
}

inline void write_text(const std::string& path, const std::string& text) {
    re::launcher::make_dirs(path.substr(0, path.find_last_of("/\\")));
    write_file(path, std::vector<uint8_t>(text.begin(), text.end()));
}

inline std::string read_text(const std::string& path) {
    const std::vector<uint8_t> bytes = read_file(path);
    return std::string(bytes.begin(), bytes.end());
}

// mods/<folder> with these files: path in the folder -> content.
inline void write_mod(const std::string& mods_dir, const std::string& folder,
                      const std::map<std::string, std::string>& files) {
    for (const auto& [name, text] : files) write_text(path_join(path_join(mods_dir, folder), name), text);
}

// The sources lie beside the test while it is built.
inline std::string source_file(const std::string& path) {
    std::string root = __FILE__;
    for (int up = 0; up < 2; ++up) root = root.substr(0, root.find_last_of("/\\"));
    return path_join(root, path);
}

// A text file of the repo with \n as line end: git checks it out with \r\n on Windows.
inline std::string read_source(const std::string& path) {
    std::string text = read_text(source_file(path));
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
}

}  // namespace gruntz::test
