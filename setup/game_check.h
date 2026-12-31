#pragma once
// Recognises the player's Gruntz installation, for the setup (docs/installer.md) and for the launcher on every system
// (docs/launcher.md). Every path is UTF-8. Tests: tests/test_game_check.cpp.
#include <string>
#include <vector>

namespace gruntz::setup {

enum class FolderState {
    Missing,  // no game data in the folder (GRUNTZ.REZ or GRUNTZ.VRZ is not there)
    Known,    // game data of a version whose hashes game_check.cpp has
    Unknown,  // game data of another version: the setup warns and installs only when asked to
};

struct FolderCheck {
    FolderState state = FolderState::Missing;
    std::string version;     // "1.01", empty if unknown
    std::string missing;     // with Missing: the first file that is not there
    std::string exe_sha256;  // of Gruntz.exe, lower case hex, empty if the file is not there
    std::string rez_sha256;  // of GRUNTZ.REZ
};

FolderCheck check_game_dir(const std::string& dir);

#ifdef _WIN32
// The first <place>\MOVIEZ\GRUNTZ.FEC there is, else GRUNTZLO.FEC, else "". Places: first roots (the game folder, the
// folder of /movies), then every CD drive, because the films are only on the CD (the original looks for them there
// under "%c:\MOVIEZ\").
std::string find_movie_source(const std::vector<std::string>& roots, bool search_cd_drives = true);
#endif

}  // namespace gruntz::setup
