// Dateisystem unter macOS (Teil von core/file.h, der Rest steht in file.cpp). Unter Windows: file_win32.cpp.
#include <fcntl.h>
#include <fnmatch.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <dirent.h>

#include <algorithm>
#include <cstdlib>
#include <stdexcept>

#include "core/file.h"

namespace gruntz {
namespace {

// "/Applications/Gruntz.app" for ".../Gruntz.app/Contents/MacOS", empty outside of an app bundle.
std::string bundle_of(const std::string& exe_dir) {
    const std::string tail = ".app/Contents/MacOS";
    if (exe_dir.size() <= tail.size() || exe_dir.compare(exe_dir.size() - tail.size(), tail.size(), tail) != 0)
        return "";
    return exe_dir.substr(0, exe_dir.size() - tail.size() + 4);
}

}  // namespace

FILE* open_file(const std::string& path, const char* mode) {
    return std::fopen(path.c_str(), mode);
}

void remove_file(const std::string& path) {
    unlink(path.c_str());
}

bool file_exists(const std::string& path) {
    struct stat st = {};
    return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

bool make_directory(const std::string& dir) {
    struct stat st = {};
    return mkdir(dir.c_str(), 0777) == 0 || (stat(dir.c_str(), &st) == 0 && S_ISDIR(st.st_mode));
}

std::vector<std::string> list_files(const std::string& dir, const std::string& pattern) {
    std::vector<std::string> out;
    DIR* d = opendir(dir.c_str());
    if (!d) return out;
    while (const dirent* e = readdir(d)) {
        // Groß und klein egal wie unter Windows ("*.wwd" findet LEVEL1.WWD).
        if (fnmatch(pattern.c_str(), e->d_name, FNM_CASEFOLD) != 0) continue;
        struct stat st = {};
        if (stat(path_join(dir, e->d_name).c_str(), &st) == 0 && S_ISDIR(st.st_mode)) continue;
        out.push_back(e->d_name);
    }
    closedir(d);
    std::sort(out.begin(), out.end());
    return out;
}

bool directory_exists(const std::string& path) {
    struct stat st = {};
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

std::vector<DirEntry> list_directory(const std::string& dir) {
    std::vector<DirEntry> out;
    DIR* d = opendir(dir.c_str());
    if (!d) return out;
    while (const dirent* e = readdir(d)) {
        const std::string name = e->d_name;
        if (name != "." && name != "..") out.push_back({name, directory_exists(path_join(dir, name))});
    }
    closedir(d);
    std::sort(out.begin(), out.end(), [](const DirEntry& a, const DirEntry& b) { return a.name < b.name; });
    return out;
}

std::string path_join(const std::string& a, const std::string& b) {
    if (a.empty()) return b;
    if (a.back() == '/') return a + b;
    return a + "/" + b;
}

std::string exe_directory() {
    char buf[4096] = {};
#ifdef __APPLE__
    uint32_t size = sizeof(buf);
    if (_NSGetExecutablePath(buf, &size) != 0) return ".";
#else
    if (readlink("/proc/self/exe", buf, sizeof(buf) - 1) <= 0) return ".";
#endif
    char real[4096] = {};
    const std::string p = realpath(buf, real) ? std::string(real) : std::string(buf);
    const size_t cut = p.find_last_of('/');
    return cut == std::string::npos ? std::string(".") : p.substr(0, cut);
}

std::string program_directory_for(const std::string& exe_dir, const std::string& home) {
    const std::string bundle = bundle_of(exe_dir);
    if (bundle.empty()) return exe_dir;
    // Data next to the app win, otherwise the folder that tools/build-mac.sh -i uses.
    std::string beside = bundle.substr(0, bundle.find_last_of('/'));
    if (file_exists(path_join(beside, "GRUNTZ.REZ"))) return beside;
    return path_join(home, "Games/gruntz");
}

std::string resource_directory_for(const std::string& exe_dir) {
    const std::string bundle = bundle_of(exe_dir);
    return bundle.empty() ? exe_dir : path_join(bundle, "Contents/Resources");
}

std::string program_directory() {
    const char* home = std::getenv("HOME");
    return program_directory_for(exe_directory(), home ? home : "");
}

std::string resource_directory() {
    return resource_directory_for(exe_directory());
}

MappedFile::MappedFile(const std::string& path) : path_(path) {
    const int fd = open(path.c_str(), O_RDONLY);
    if (fd < 0) throw std::runtime_error("Datei nicht lesbar: " + path);
    struct stat st = {};
    if (fstat(fd, &st) != 0 || st.st_size < 0) {
        close(fd);
        throw std::runtime_error("Dateigröße nicht nutzbar: " + path);
    }
    size_ = static_cast<size_t>(st.st_size);
    if (size_ > 0) {
        void* p = mmap(nullptr, size_, PROT_READ, MAP_PRIVATE, fd, 0);
        if (p == MAP_FAILED) {
            close(fd);
            throw std::runtime_error("Datei nicht einblendbar: " + path);
        }
        data_ = static_cast<const uint8_t*>(p);
    }
    close(fd);  // die Einblendung bleibt gültig
}

MappedFile::~MappedFile() {
    if (data_) munmap(const_cast<uint8_t*>(data_), size_);
}

}  // namespace gruntz
