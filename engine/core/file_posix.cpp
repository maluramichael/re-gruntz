// Dateisystem unter macOS (Teil von core/file.h, der Rest steht in file.cpp). Unter Windows: file_win32.cpp.
#include <fcntl.h>
#include <fnmatch.h>
#include <mach-o/dyld.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <dirent.h>

#include <algorithm>
#include <stdexcept>

#include "core/file.h"

namespace gruntz {

bool file_exists(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

std::vector<std::string> list_files(const std::string& dir, const std::string& pattern) {
    std::vector<std::string> out;
    DIR* d = opendir(dir.c_str());
    if (!d) return out;
    while (const dirent* e = readdir(d)) {
        // Groß und klein egal wie unter Windows ("*.wwd" findet LEVEL1.WWD).
        if (fnmatch(pattern.c_str(), e->d_name, FNM_CASEFOLD) != 0) continue;
        struct stat st;
        if (stat(path_join(dir, e->d_name).c_str(), &st) == 0 && S_ISDIR(st.st_mode)) continue;
        out.push_back(e->d_name);
    }
    closedir(d);
    std::sort(out.begin(), out.end());
    return out;
}

std::string path_join(const std::string& a, const std::string& b) {
    if (a.empty()) return b;
    if (a.back() == '/') return a + b;
    return a + "/" + b;
}

std::string exe_directory() {
    char buf[4096] = {};
    uint32_t size = sizeof(buf);
    if (_NSGetExecutablePath(buf, &size) != 0) return ".";
    char real[4096] = {};
    const std::string p = realpath(buf, real) ? std::string(real) : std::string(buf);
    const size_t cut = p.find_last_of('/');
    return cut == std::string::npos ? std::string(".") : p.substr(0, cut);
}

MappedFile::MappedFile(const std::string& path) : path_(path) {
    const int fd = open(path.c_str(), O_RDONLY);
    if (fd < 0) throw std::runtime_error("Datei nicht lesbar: " + path);
    struct stat st;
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
