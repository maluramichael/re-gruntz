// Das Setup für Windows (setup/setup.cpp, docs/installer.md, Karte 3353). Prüfung der Spielfassung:
// test_game_check.cpp.
#include <windows.h>

#include <cstdio>
#include <string>

#include "check.h"
#include "game_check.h"

using namespace gruntz::setup;
using gruntz::test::check;

namespace {
// Startet eine Exe neben gruntz_test.exe (tools/build.py legt das Setup dorthin) und liefert den Exitcode,
// -1 wenn sie nicht startet.
int run_beside(const char* name, const std::string& args) {
    char self[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    std::string exe = self;
    exe = exe.substr(0, exe.find_last_of("\\/") + 1) + name;
    std::string line = "\"" + exe + "\" " + args;
    STARTUPINFOA si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessA(exe.c_str(), &line[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return -1;
    const DWORD started = GetTickCount();
    // tools/check.py runs the tests at BelowNormal priority: on a saturated machine a child that needs 1 s when idle
    // gets no CPU for well over 30 s (KOM-5623). A child still running after 5 min hangs; end it, do not orphan it.
    if (WaitForSingleObject(pi.hProcess, 300000) != WAIT_OBJECT_0) TerminateProcess(pi.hProcess, STILL_ACTIVE);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    std::printf("     %s %s: exit %lu after %lu ms\n", name, args.c_str(), code, GetTickCount() - started);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return int(code);
}
int run_setup_quiet(const std::string& game) {
    return run_beside("re-gruntz-setup.exe", "/S /game \"" + game + "\"");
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

// Das Setup bringt LICENSE, NOTICE, THIRD_PARTY.md und die Lizenz der Schrift des Launchers mit (Karte 3639):
// Ressourcen 2002 bis 2005, nicht leer.
GRUNTZ_TEST(setup_ships_license_texts) {
    char self[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    std::string exe = self;
    exe = exe.substr(0, exe.find_last_of("\\/") + 1) + "re-gruntz-setup.exe";
    HMODULE setup = LoadLibraryExA(exe.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
    check(setup != nullptr, "re-gruntz-setup.exe liegt neben dem Test");
    if (!setup) return;
    for (int id : {2002, 2003, 2004, 2005}) {
        HRSRC res = FindResourceA(setup, MAKEINTRESOURCEA(id), MAKEINTRESOURCEA(10));  // RT_RCDATA
        check(res && SizeofResource(setup, res) > 100, "Lizenztext als Ressource " + std::to_string(id));
    }
    FreeLibrary(setup);
}

// Filme fürs Setup (Karte 3265): find_movie_source nimmt GRUNTZ.FEC vor GRUNTZLO.FEC und die Orte der Reihe nach.
GRUNTZ_TEST(setup_find_movie_source) {
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    const std::wstring a = std::wstring(tmp) + L"re-gruntz-movies-a", b = std::wstring(tmp) + L"re-gruntz-movies-b";
    for (const std::wstring& d : {a, b}) {
        CreateDirectoryW(d.c_str(), nullptr);
        CreateDirectoryW((d + L"\\MOVIEZ").c_str(), nullptr);
    }
    auto touch = [](const std::wstring& f) {
        HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    };
    check(find_movie_source({a, b}, false).empty(), "ohne Filme: leer");
    touch(b + L"\\MOVIEZ\\GRUNTZLO.FEC");
    check(find_movie_source({a, b}, false) == b + L"\\MOVIEZ\\GRUNTZLO.FEC", "nur LO in b: LO");
    touch(b + L"\\MOVIEZ\\GRUNTZ.FEC");
    check(find_movie_source({a, b}, false) == b + L"\\MOVIEZ\\GRUNTZ.FEC", "HI vor LO");
    touch(a + L"\\MOVIEZ\\GRUNTZ.FEC");
    check(find_movie_source({a, b}, false) == a + L"\\MOVIEZ\\GRUNTZ.FEC", "erster Ort zuerst");
    for (const std::wstring& d : {a, b}) {
        DeleteFileW((d + L"\\MOVIEZ\\GRUNTZ.FEC").c_str());
        DeleteFileW((d + L"\\MOVIEZ\\GRUNTZLO.FEC").c_str());
        RemoveDirectoryW((d + L"\\MOVIEZ").c_str());
        RemoveDirectoryW(d.c_str());
    }
}
