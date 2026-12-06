#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"

namespace gruntz {

// Liest eine ganze Datei. Wirft std::runtime_error mit Pfad, wenn das nicht geht.
std::vector<uint8_t> read_file(const std::string& path);
void write_file(const std::string& path, const std::vector<uint8_t>& data);

bool file_exists(const std::string& path);
// Dateinamen (ohne Pfad) in dir, die auf pattern passen (z. B. "*.wwd"), nach Namen sortiert; leer ohne Ordner.
std::vector<std::string> list_files(const std::string& dir, const std::string& pattern);

// Verbindet zwei Pfadteile mit genau einem Backslash.
std::string path_join(const std::string& a, const std::string& b);

// Verzeichnis der laufenden Exe (ohne abschließenden Backslash).
std::string exe_directory();

// Nur lesend in den Speicher eingeblendete Datei (GRUNTZ.REZ hat 77 MB, GRUNTZ.VRZ 91 MB:
// einblenden statt einlesen, das System lädt nur die Seiten, die gebraucht werden).
class MappedFile {
public:
    explicit MappedFile(const std::string& path);
    ~MappedFile();
    MappedFile(const MappedFile&) = delete;
    MappedFile& operator=(const MappedFile&) = delete;

    ByteView view() const { return {data_, size_}; }
    const std::string& path() const { return path_; }

private:
    std::string path_;
    void* file_ = nullptr;
    void* mapping_ = nullptr;
    const uint8_t* data_ = nullptr;
    size_t size_ = 0;
};

}  // namespace gruntz
