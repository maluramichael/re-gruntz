// The check of the game folder that setup and launcher share (setup/game_check.h).
#include <string>

#include "check.h"
#include "game_check.h"
#include "re/launcher/system.h"

using namespace gruntz::setup;
using gruntz::test::check;

GRUNTZ_TEST(setup_game_folder_without_data) {
    const std::string empty = re::join_path(re::launcher::env_value("TEMP"), "re-gruntz-no-game");
    re::make_dirs(empty);
    const FolderCheck c = check_game_dir(empty);
    check(c.state == FolderState::Missing && c.missing == "GRUNTZ.REZ", "folder without game data: no GRUNTZ.REZ");
}

// The local game data (1.01 from the patch) is a known version.
GRUNTZ_TEST_DATA(setup_known_version) {
    const FolderCheck c = check_game_dir(game_dir);
    check(c.state == FolderState::Known && c.version == "1.01", "Gruntz 1.01 recognised (exe " + c.exe_sha256 + ")");
}
