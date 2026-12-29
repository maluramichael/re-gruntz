#pragma once
// What the active mods lay over the game data (docs/modding.md): files that replace or add archive files, and texts
// that replace those of Gruntz.exe. Nothing in the game folder is ever written.
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "assets/rez_entry.h"
#include "core/bytes.h"
#include "core/file.h"

namespace gruntz {

struct GameOverlay {
    std::map<std::string, std::string> files;  // overlay_path() -> file on disk
    std::map<uint32_t, std::string> texts;     // number in the string table of Gruntz.exe -> text (Windows-1252)
    bool empty() const { return files.empty() && texts.empty(); }
};

// The archive path a file of a mod stands for: normalized, and a .PNG stands for the .PID of the same name.
std::string overlay_path(const std::string& relative);

// The files of an overlay, read like an archive. A file that cannot be opened is left out with a line in the log, the
// game then uses its own.
class OverlayFiles {
public:
    explicit OverlayFiles(const std::map<std::string, std::string>& files);

    const RezEntry* find(const std::string& path) const;
    bool has_directory(const std::string& path) const;
    std::vector<const RezEntry*> list(const std::string& directory) const;  // sorted by name
    bool owns(const RezEntry& e) const;
    ByteView data(const RezEntry& e) const;
    const std::vector<RezEntry>& entries() const { return entries_; }

private:
    std::vector<RezEntry> entries_;  // in the order of the paths
    std::vector<std::unique_ptr<MappedFile>> mapped_;
};

}  // namespace gruntz
