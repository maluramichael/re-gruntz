// The check of the game folder that setup and launcher share (setup/game_check.h).
#include <cstdio>
#include <string>

#include "check.h"
#include "game_check.h"
#include "re/launcher/system.h"

using namespace gruntz::setup;
using namespace re::launcher;
using gruntz::test::check;

namespace {

std::wstring widen(const std::string& s) {
    return std::wstring(s.begin(), s.end());
}

std::string hash_of(const std::string& content) {
    const std::string path = join_path(env_value("TEMP"), "re-gruntz-sha-test.txt");
    check(write_file(path, content), "write " + path);
    const std::string hash = sha256_file(widen(path));
    std::remove(path.c_str());
    return hash;
}

}  // namespace

// Test values of FIPS 180-2: a short text, one that needs a second block for its length, and one longer than a read.
GRUNTZ_TEST(setup_sha256_and_missing) {
    check(hash_of("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 of abc");
    check(hash_of("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
          "SHA-256 of 56 letters");
    check(hash_of(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0",
          "SHA-256 of a million letters");
    const std::string empty = join_path(env_value("TEMP"), "re-gruntz-no-game");
    make_dirs(empty);
    check(sha256_file(widen(join_path(empty, "none"))).empty(), "no file: no hash");
    const FolderCheck c = check_game_dir(widen(empty));
    check(c.state == FolderState::Missing && c.missing == L"GRUNTZ.REZ", "folder without game data: no GRUNTZ.REZ");
}

// The local game data (1.01 from the patch) is a known version.
GRUNTZ_TEST_DATA(setup_known_version) {
    const FolderCheck c = check_game_dir(widen(game_dir));
    check(c.state == FolderState::Known && c.version == L"1.01", "Gruntz 1.01 recognised (exe " + c.exe_sha256 + ")");
}
