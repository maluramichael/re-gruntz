#include <algorithm>

#include "core/file.h"
#include "re/strings.h"

namespace gruntz {
namespace {

// The folder in ~/Games that tools/build-mac.sh -i uses, and the file that shows the game data beside the app.
constexpr const char* kGameFolder = "gruntz";
constexpr const char* kGameFile = "GRUNTZ.REZ";

}  // namespace

std::vector<std::string> list_files(const std::string& dir, const std::string& ending) {
    std::vector<std::string> out;
    constexpr bool kFolders = false;
    for (const std::string& name : re::list_dir(dir, kFolders))
        if (name.size() >= ending.size() && re::iequals(name.substr(name.size() - ending.size()), ending))
            out.push_back(name);
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<DirEntry> list_directory(const std::string& dir) {
    std::vector<DirEntry> out;
    for (const bool folders : {false, true})
        for (const std::string& name : re::list_dir(dir, folders)) out.push_back({name, folders});
    std::sort(out.begin(), out.end(), [](const DirEntry& a, const DirEntry& b) { return a.name < b.name; });
    return out;
}

std::string program_directory_for(const std::string& exe_dir, const std::string& home) {
    return re::program_dir_for(exe_dir, home, kGameFolder, kGameFile);
}

std::string resource_directory_for(const std::string& exe_dir) {
    const std::string tail = ".app/Contents/MacOS";
    const bool bundle =
        exe_dir.size() > tail.size() && exe_dir.compare(exe_dir.size() - tail.size(), tail.size(), tail) == 0;
    return bundle ? re::join_path(re::parent_dir(exe_dir), "Resources") : exe_dir;
}

std::string program_directory() {
    return re::program_dir(kGameFolder, kGameFile);
}

std::string resource_directory() {
    return resource_directory_for(exe_directory());
}

}  // namespace gruntz
