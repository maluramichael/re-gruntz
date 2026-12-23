// Prüfung der Spielfassung für das Setup (setup/game_check.h, docs/installer.md, Karte 3353).
#include <windows.h>

#include <cstdio>
#include <string>

#include "check.h"
#include "core/display_ini.h"
#include "game_check.h"

using namespace gruntz::setup;
using gruntz::test::check;

namespace {
std::wstring widen(const std::string& s) {
    return std::wstring(s.begin(), s.end());
}
}  // namespace

// SHA256 über CryptoAPI: bekannter Prüfwert für "abc" (FIPS 180-2), leerer Ordner zählt als fehlend.
GRUNTZ_TEST(setup_sha256_and_missing) {
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    const std::string path = std::string(tmp) + "re-gruntz-sha-test.txt";
    FILE* f = std::fopen(path.c_str(), "wb");
    check(f != nullptr, "Testdatei anlegen: " + path);
    if (!f) return;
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
// Startet eine Exe neben gruntz_test.exe (tools/build.ps1 legt Setup und Launcher dorthin) und liefert den Exitcode,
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
    // tools/check.ps1 runs the tests at BelowNormal priority: on a saturated machine a child that needs 1 s when idle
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

// Extras | Launcher (launcher/, docs/launcher.md): gruntz.ini überlebt den Weg Launcher -> Datei -> Engine
// (core/display_ini), der Launcher öffnet und schließt sich im Hintergrundmodus (Exit 0) und verweigert Play ohne
// Spieldaten (Exit 3, anvil). Mit Spieldaten startet Play die Engine (Exit 0, die Engine beendet sich nach 2 s selbst).
GRUNTZ_TEST(launcher_settings_and_play) {
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    const std::string ini = std::string(tmp) + "re-gruntz-display-test.ini";
    gruntz::DisplaySettings out;
    out.mode = "borderless";
    out.fullscreen_mode = "fullscreen";
    out.integer_scale = false;
    out.blur_borders = false;
    gruntz::DisplaySettings in;
    const bool written = write_display_ini(ini, out);
    read_display_ini(ini, in);
    DeleteFileA(ini.c_str());
    check(written && in.mode == "borderless" && in.fullscreen_mode == "fullscreen" && !in.integer_scale &&
              !in.blur_borders,
          "gruntz.ini: alle vier Anzeigewerte kommen so zurück, wie sie geschrieben wurden");
    check(run_beside("re-gruntz-launcher.exe", "-background -quit 1") == 0,
          "Launcher öffnet und schließt sich (Exit 0)");
    const std::string empty = std::string(tmp) + "re-gruntz-launcher-test";
    CreateDirectoryA(empty.c_str(), nullptr);
    check(run_beside("re-gruntz-launcher.exe", "-background -play -data \"" + empty + "\"") == 3,
          "Play ohne Spieldaten: Exit 3");
    RemoveDirectoryA(empty.c_str());
}

// The window draws itself to a picture without being shown.
GRUNTZ_TEST(launcher_window_takes_its_picture) {
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    const std::string png = std::string(tmp) + "re-gruntz-launcher-window.png";
    DeleteFileA(png.c_str());
    check(run_beside("re-gruntz-launcher.exe", "-background -tab picture -shot \"" + png + "\"") == 0, "Exit 0");
    WIN32_FILE_ATTRIBUTE_DATA file = {};
    check(GetFileAttributesExA(png.c_str(), GetFileExInfoStandard, &file) && file.nFileSizeLow > 20000,
          "a picture of the window");
    DeleteFileA(png.c_str());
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

GRUNTZ_TEST_DATA(launcher_play_starts_engine) {
    char full[MAX_PATH] = {};
    GetFullPathNameA(game_dir.c_str(), MAX_PATH, full, nullptr);
    check(run_beside("re-gruntz-launcher.exe", "-background -play -data \"" + std::string(full) + "\"") == 0,
          "Play mit Spieldaten startet die Engine (Exit 0)");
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
