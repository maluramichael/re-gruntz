#include "game_check.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include "re/file.h"
#include "re/sha256.h"

namespace gruntz::setup {
namespace {

// Known versions, hashes measured on 2026-12-05 with sha256sum:
// - 1.00: CD (GAME/GRUNTZ.EXE and DATA/GRUNTZ.REZ of the image, read with 7z).
// - 1.01: patch 1_Gruntz101-eng (Gruntz.exe, also GRUNTZ.ZZZ), the REZ is the one of the CD.
// Others (other languages for example) follow when somebody sends the hashes from the window of the setup.
struct KnownVersion {
    const char* name;
    const char* exe_sha256;
    const char* rez_sha256;
};
constexpr KnownVersion kKnown[] = {
    {"1.00", "6e319f07e683008e797e247d2178a306067e8a021b6f130bd517839115868bb7",
     "f5ec3c77c94c7af08cfa4ef0fffc7c42ae7578c707d25af1daa40731d2d76d92"},
    {"1.01", "ef636e84cd547efe3e835811aefa6cd20964dadb9c2b427aa13860e52b2228d4",
     "f5ec3c77c94c7af08cfa4ef0fffc7c42ae7578c707d25af1daa40731d2d76d92"},
};

// What the engine needs: the REZ always, the VRZ for the voices. Gruntz.exe counts for its hash only.
constexpr const char* kRequired[] = {"GRUNTZ.REZ", "GRUNTZ.VRZ"};

}  // namespace

FolderCheck check_game_dir(const std::string& dir) {
    FolderCheck c;
    if (dir.empty()) return c;
    for (const char* name : kRequired) {
        if (!re::file_exists(re::join_path(dir, name))) {
            c.missing = name;
            return c;
        }
    }
    c.exe_sha256 = re::sha256_file(re::join_path(dir, "Gruntz.exe"));
    c.rez_sha256 = re::sha256_file(re::join_path(dir, kRequired[0]));
    c.state = FolderState::Unknown;
    for (const KnownVersion& known : kKnown) {
        if (c.exe_sha256 == known.exe_sha256 && c.rez_sha256 == known.rez_sha256) {
            c.state = FolderState::Known;
            c.version = known.name;
        }
    }
    return c;
}

#ifdef _WIN32
std::string find_movie_source(const std::vector<std::string>& roots, bool search_cd_drives) {
    std::vector<std::string> places = roots;
    if (search_cd_drives) {
        const DWORD drives = GetLogicalDrives();
        for (int i = 0; i < 26; ++i) {
            const std::string root = std::string(1, char('A' + i)) + ":\\";
            if ((drives & (1u << i)) && GetDriveTypeA(root.c_str()) == DRIVE_CDROM) places.push_back(root);
        }
    }
    for (const char* name : {"MOVIEZ\\GRUNTZ.FEC", "MOVIEZ\\GRUNTZLO.FEC"})
        for (const std::string& place : places) {
            const std::string file = re::join_path(place, name);
            if (re::file_exists(file)) return file;
        }
    return "";
}
#endif

}  // namespace gruntz::setup
