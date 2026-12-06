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

namespace {
// Startet re-gruntz-setup.exe (liegt neben gruntz_test.exe, tools/build.ps1) still und liefert den Exitcode, -1 wenn
// es nicht startet.
int run_setup_quiet(const std::string& game) {
    char self[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    std::string exe = self;
    exe = exe.substr(0, exe.find_last_of("\\/") + 1) + "re-gruntz-setup.exe";
    std::string line = "\"" + exe + "\" /S /game \"" + game + "\"";
    STARTUPINFOA si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessA(exe.c_str(), &line[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return -1;
    WaitForSingleObject(pi.hProcess, 30000);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return int(code);
}
}  // namespace

// Das Setup selbst verweigert still ohne Spieldaten (3) und bei unbekannter Fassung ohne /force (2). Installiert wird
// dabei nichts; die echte Installation ist in docs/installer.md von Hand belegt (sie schriebe ins Benutzerprofil).
GRUNTZ_TEST(setup_quiet_exit_codes) {
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    const std::string dir = std::string(tmp) + "re-gruntz-setup-test";
    CreateDirectoryA(dir.c_str(), nullptr);
    check(run_setup_quiet(dir) == 3, "leerer Ordner: Exitcode 3");
    for (const char* name : {"\\GRUNTZ.REZ", "\\GRUNTZ.VRZ"}) {
        FILE* f = std::fopen((dir + name).c_str(), "wb");
        std::fputs("x", f);
        std::fclose(f);
    }
    check(run_setup_quiet(dir) == 2, "fremde Dateien: unbekannte Fassung, Exitcode 2");
    DeleteFileA((dir + "\\GRUNTZ.REZ").c_str());
    DeleteFileA((dir + "\\GRUNTZ.VRZ").c_str());
    RemoveDirectoryA(dir.c_str());
}
