// Prüfung der Spielfassung für das Setup (setup/game_check.h, docs/installer.md, Karte 3353).
#include <windows.h>

#include <cstdio>
#include <string>

#include "check.h"
#include "game_check.h"

using namespace gruntz::setup;
using gruntz::test::check;

namespace {
std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }
}  // namespace

// SHA256 über CryptoAPI: bekannter Prüfwert für "abc" (FIPS 180-2), leerer Ordner zählt als fehlend.
GRUNTZ_TEST(setup_sha256_and_missing) {
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    const std::string path = std::string(tmp) + "re-gruntz-sha-test.txt";
    FILE* f = std::fopen(path.c_str(), "wb");
    std::fputs("abc", f);
    std::fclose(f);
    const std::string h = sha256_file(widen(path));
    DeleteFileA(path.c_str());
    check(h == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA256(abc) (" + h + ")");
    const FolderCheck c = check_game_dir(widen(std::string(tmp)));
    check(c.state == FolderState::Missing && c.missing == L"GRUNTZ.REZ", "Ordner ohne Spieldaten: GRUNTZ.REZ fehlt");
}

// Die lokalen Spieldaten (1.01 aus dem Patch) werden als bekannte Fassung erkannt.
GRUNTZ_TEST_DATA(setup_known_version) {
    const FolderCheck c = check_game_dir(widen(game_dir));
    check(c.state == FolderState::Known && c.version == L"1.01", "Gruntz 1.01 erkannt (exe " + c.exe_sha256 + ")");
}
