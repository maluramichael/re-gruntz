#pragma once
#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

#include "core/bytes.h"

// Every path and file name is UTF-8, on Windows too.
namespace gruntz {

// Liest eine ganze Datei. Wirft std::runtime_error mit Pfad, wenn das nicht geht.
std::vector<uint8_t> read_file(const std::string& path);
void write_file(const std::string& path, const std::vector<uint8_t>& data);

// Text mode, so Windows line ends become "\n" on read and back on write. false when the file cannot be opened or
// written.
bool read_text_file(const std::string& path, std::string& text);
bool write_text_file(const std::string& path, const std::string& text);
// The text of the file as a stream for a line parser; empty when the file cannot be opened.
std::istringstream text_stream(const std::string& path);

// fopen, for file.cpp.
FILE* open_file(const std::string& path, const char* mode);

bool file_exists(const std::string& path);
void remove_file(const std::string& path);
// Dateinamen (ohne Pfad) in dir, die auf pattern passen (z. B. "*.wwd"), nach Namen sortiert; leer ohne Ordner.
std::vector<std::string> list_files(const std::string& dir, const std::string& pattern);

// Creates the folder dir, whose parent has to exist. true when it is there afterwards.
bool make_directory(const std::string& dir);
bool directory_exists(const std::string& path);
struct DirEntry {
    std::string name;  // without the path
    bool is_directory = false;
};
// Everything in dir except "." and "..", sorted by name; empty without the folder.
std::vector<DirEntry> list_directory(const std::string& dir);

// Verbindet zwei Pfadteile mit genau einem Backslash.
std::string path_join(const std::string& a, const std::string& b);

// Verzeichnis der laufenden Exe (ohne abschließenden Backslash).
std::string exe_directory();

// Folder for settings, saves and the log, and the default folder of the game data. The folder of the exe, except in a
// macOS app bundle: nothing may be written there (signature, lost on update), so it is the game folder outside of it.
std::string program_directory();

// Read-only files that ship with the program (routes). The folder of the exe, in an app bundle Contents/Resources.
std::string resource_directory();

#ifndef _WIN32
// The rules behind the two, for tests: exe_dir as from exe_directory(), home is the home folder of the user.
std::string program_directory_for(const std::string& exe_dir, const std::string& home);
std::string resource_directory_for(const std::string& exe_dir);
#endif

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
