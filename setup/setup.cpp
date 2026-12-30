// re-gruntz-setup.exe: installiert re-gruntz für Tester ohne Build-Umgebung (docs/installer.md, Karte 3353).
// Nach re-sacredgold setup/setup.cpp. Bringt Engine und Launcher (launcher/, docs/launcher.md) als RCDATA mit.
//   re-gruntz-setup.exe                                        Fenster: Gruntz-Ordner wählen, Installieren,
//   Deinstallieren re-gruntz-setup.exe /S /game <ordner> [/desktop] [/force] [/movies <ordner>]
//                                                              still installieren (/force: auch unbekannte Fassung,
//                                                              /movies: Ordner mit MOVIEZ\GRUNTZ.FEC statt der CD)
//   re-gruntz-setup.exe /S /uninstall                          still deinstallieren
// Exitcodes still: 0 ok, 1 Fehler, 2 unbekannte Fassung ohne /force, 3 keine Spieldaten im Ordner.
// Installiert wird nur für den angemeldeten Benutzer nach %LOCALAPPDATA%\Programs\re-gruntz, ohne Adminrechte:
// re-gruntz.exe schreibt gruntz.log und gruntz.ini neben sich (nur ohne Schreibrecht in den Benutzerordner). Der Ordner
// des Spiels wird nur gelesen, er darf auch unter Program Files liegen. Protokoll: %TEMP%\re-gruntz-setup.log. Keine
// Händler-Registry (GOG/Steam): die Kennungen von Gruntz sind nicht geprüft, vorbelegt wird nur aus dem eigenen
// Apps-Eintrag.
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "game_check.h"
#include "resource.h"

#ifndef REGRUNTZ_VERSION
#define REGRUNTZ_VERSION "dev"
#endif

using namespace gruntz::setup;

namespace {

const wchar_t kUninstallKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\re-gruntz";
const wchar_t kExeName[] = L"re-gruntz.exe";
const wchar_t kSetupName[] = L"re-gruntz-setup.exe";
const wchar_t kLinkName[] = L"re-gruntz.lnk";  // zeigt auf den Launcher (docs/launcher.md)
const wchar_t kLauncherName[] = L"re-gruntz-launcher.exe";
const wchar_t kDirectLinkName[] = L"re-gruntz (direct).lnk";  // Engine ohne Launcher, mit -data
const wchar_t kTitle[] = L"re-gruntz Setup";
// The number setup/CMakeLists.txt gives the licence of the launcher's font.
constexpr int kFontLicense = 2005;

const struct {
    int id;
    const wchar_t* name;
} kLicenseFiles[] = {{IDR_LICENSE, L"LICENSE.txt"},
                     {IDR_NOTICE, L"NOTICE.txt"},
                     {IDR_THIRD_PARTY, L"THIRD_PARTY.txt"},
                     {kFontLicense, L"OFL-Archivo.txt"}};

std::wstring widen(const char* s) {
    std::wstring w;
    while (*s) w += wchar_t(static_cast<unsigned char>(*s++));
    return w;
}

void note(const std::wstring& line) {
    wchar_t tmp[MAX_PATH];
    if (!GetTempPathW(MAX_PATH, tmp)) return;
    FILE* f = _wfopen((std::wstring(tmp) + L"re-gruntz-setup.log").c_str(), L"a, ccs=UTF-8");
    if (!f) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fwprintf(f, L"%04u-%02u-%02u %02u:%02u:%02u %ls\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
             line.c_str());
    fclose(f);
}

std::wstring folder(int csidl) {
    wchar_t buf[MAX_PATH] = {};
    if (FAILED(SHGetFolderPathW(nullptr, csidl | CSIDL_FLAG_CREATE, nullptr, SHGFP_TYPE_CURRENT, buf))) return L"";
    return buf;
}

std::wstring install_dir() {
    return folder(CSIDL_LOCAL_APPDATA) + L"\\Programs\\re-gruntz";
}
std::wstring start_menu_dir() {
    return folder(CSIDL_PROGRAMS) + L"\\re-gruntz";
}
std::wstring desktop_link() {
    return folder(CSIDL_DESKTOPDIRECTORY) + L"\\" + kLinkName;
}

std::wstring self_path() {
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return buf;
}

bool exists(const std::wstring& p) {
    return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// Ordner für -data "<ordner>": ein Backslash vor dem schließenden Anführungszeichen würde es maskieren.
std::wstring data_arg(std::wstring dir) {
    if (!dir.empty() && dir.back() == L'\\') dir += L'.';
    return L"-data \"" + dir + L"\"";
}

std::wstring trimmed(std::wstring s) {
    while (!s.empty() && (s.back() == L' ' || s.back() == L'"')) s.pop_back();
    while (!s.empty() && (s.front() == L' ' || s.front() == L'"')) s.erase(0, 1);
    return s;
}

std::wstring reg_get(const wchar_t* name) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kUninstallKey, 0, KEY_READ, &key) != ERROR_SUCCESS) return L"";
    wchar_t buf[MAX_PATH] = {};
    DWORD size = sizeof(buf) - sizeof(wchar_t), type = 0;
    LONG r = RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<BYTE*>(buf), &size);
    RegCloseKey(key);
    return r == ERROR_SUCCESS && type == REG_SZ ? buf : L"";
}

bool write_payload(int id, const std::wstring& path) {
    HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));  // RT_RCDATA
    HGLOBAL h = res ? LoadResource(nullptr, res) : nullptr;
    const void* data = h ? LockResource(h) : nullptr;
    DWORD size = res ? SizeofResource(nullptr, res) : 0;
    if (!data || !size) return false;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(f, data, size, &written, nullptr) && written == size;
    CloseHandle(f);
    return ok;
}

bool make_link(const std::wstring& lnk, const std::wstring& target, const std::wstring& args,
               const std::wstring& workdir) {
    IShellLinkW* sl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW,
                                reinterpret_cast<void**>(&sl))))
        return false;
    sl->SetPath(target.c_str());
    sl->SetArguments(args.c_str());
    sl->SetWorkingDirectory(workdir.c_str());
    sl->SetIconLocation(target.c_str(), 0);  // eigenes Icon (app/gruntz.ico, Ressource 1 der Engine)
    sl->SetDescription(L"Gruntz with the re-gruntz engine");
    IPersistFile* pf = nullptr;
    const bool ok = SUCCEEDED(sl->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&pf))) &&
                    SUCCEEDED(pf->Save(lnk.c_str(), TRUE));
    if (pf) pf->Release();
    sl->Release();
    return ok;
}

void reg_set(HKEY key, const wchar_t* name, const std::wstring& value) {
    RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                   // NOLINTNEXTLINE(bugprone-misplaced-widening-cast): size_t hat hier 32 Bit, Registry-Texte sind kurz
                   DWORD((value.size() + 1) * sizeof(wchar_t)));
}

void reg_set(HKEY key, const wchar_t* name, DWORD value) {
    RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof(value));
}

// Ordner mit MOVIEZ\ aus /movies (stille Installation, Tests); leer: Spielordner und CD-Laufwerke.
std::wstring g_movies;

// Filme (Karte 3265, docs/module-movies.md): GRUNTZ.FEC (sonst GRUNTZLO.FEC) von der CD bzw. aus /movies oder dem
// Spielordner nach <dir>\MOVIEZ, wo die Engine sie neben sich findet. Fehlen sie, läuft alles ohne Filme weiter.
void copy_movies(const std::wstring& game, const std::wstring& dir) {
    std::vector<std::wstring> roots;
    if (!g_movies.empty()) roots.push_back(g_movies);
    roots.push_back(game);
    const std::wstring src = find_movie_source(roots);
    if (src.empty()) {
        note(L"keine Filme gefunden (MOVIEZ\\GRUNTZ.FEC auf der CD); ohne Filme installiert");
        return;
    }
    const std::wstring movies = dir + L"\\MOVIEZ";
    CreateDirectoryW(movies.c_str(), nullptr);
    const std::wstring dest = movies + src.substr(src.find_last_of(L'\\'));
    note(L"Filme: " + src + L" -> " + dest);
    if (!CopyFileW(src.c_str(), dest.c_str(), FALSE))
        note(L"Filme nicht kopiert, Fehler " + std::to_wstring(GetLastError()));
}

// Installiert re-gruntz für den Spielordner game. Fehlertext in err.
bool install(const std::wstring& game, bool desktop, std::wstring& err) {
    const std::wstring dir = install_dir();
    note(L"Installieren nach " + dir + L", Spiel " + game);
    if (SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr) != ERROR_SUCCESS && !exists(dir)) {
        err = L"Could not create " + dir + L".";
        return false;
    }
    const std::wstring exe = dir + L"\\" + kExeName;
    if (!write_payload(IDR_PAYLOAD, exe)) {
        err = L"Could not write " + exe + L". Is re-gruntz still running? Close it and try again.";
        return false;
    }
    const std::wstring launcher = dir + L"\\" + kLauncherName;
    if (!write_payload(IDR_LAUNCHER, launcher)) {
        err = L"Could not write " + launcher + L". Is the launcher still running? Close it and try again.";
        return false;
    }
    for (const auto& file : kLicenseFiles) {
        const std::wstring path = dir + L"\\" + file.name;
        if (!write_payload(file.id, path)) {
            err = L"Could not write " + path + L".";
            return false;
        }
    }
    copy_movies(game, dir);
    // Kopie des Setups zum Deinstallieren (Apps-Eintrag). Läuft das Setup schon von dort, bleibt es.
    const std::wstring setup = dir + L"\\" + kSetupName;
    if (lstrcmpiW(self_path().c_str(), setup.c_str()) != 0 && !CopyFileW(self_path().c_str(), setup.c_str(), FALSE)) {
        err = L"Could not write " + setup + L".";
        return false;
    }
    const std::wstring args = data_arg(game);
    const std::wstring menu = start_menu_dir();
    SHCreateDirectoryExW(nullptr, menu.c_str(), nullptr);
    // Startmenü und Desktop zeigen auf den Launcher (ohne Argumente: er liest GruntzDir aus dem Apps-Eintrag und merkt
    // sich einen anders gewählten Ordner selbst), "re-gruntz (direct)" startet die Engine mit -data.
    if (!make_link(menu + L"\\" + kLinkName, launcher, L"", dir) ||
        !make_link(menu + L"\\" + kDirectLinkName, exe, args, dir)) {
        err = L"Could not create the Start menu shortcuts.";
        return false;
    }
    if (desktop && !make_link(desktop_link(), launcher, L"", dir)) {
        err = L"Could not create the desktop shortcut.";
        return false;
    }
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kUninstallKey, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) ==
        ERROR_SUCCESS) {
        reg_set(key, L"DisplayName", L"re-gruntz");
        reg_set(key, L"DisplayVersion", widen(REGRUNTZ_VERSION));
        reg_set(key, L"Publisher", L"re-gruntz");
        reg_set(key, L"DisplayIcon", exe);
        reg_set(key, L"InstallLocation", dir);
        reg_set(key, L"UninstallString", L"\"" + setup + L"\" /uninstall");
        reg_set(key, L"QuietUninstallString", L"\"" + setup + L"\" /S /uninstall");
        reg_set(key, L"GruntzDir", game);
        reg_set(key, L"NoModify", 1);
        reg_set(key, L"NoRepair", 1);
        RegCloseKey(key);
    }
    note(L"installiert, Verknüpfung: \"" + exe + L"\" " + args);
    return true;
}

// Entfernt Programm, Verknüpfungen, Protokoll und Apps-Eintrag. gruntz.ini (und später Spielstände) bleiben, dann
// bleibt auch der Ordner.
bool uninstall(std::wstring& err) {
    const std::wstring dir = install_dir();
    note(L"Deinstallieren aus " + dir);
    for (const wchar_t* name : {kExeName, kLauncherName}) {
        const std::wstring exe = dir + L"\\" + name;
        if (exists(exe) && !DeleteFileW(exe.c_str())) {
            err = L"Could not remove " + exe + L". Is re-gruntz or its launcher still running? Close it and try again.";
            return false;
        }
    }
    DeleteFileW((dir + L"\\gruntz.log").c_str());
    for (const auto& file : kLicenseFiles) DeleteFileW((dir + L"\\" + file.name).c_str());
    for (const wchar_t* name : {L"GRUNTZ.FEC", L"GRUNTZLO.FEC"}) DeleteFileW((dir + L"\\MOVIEZ\\" + name).c_str());
    RemoveDirectoryW((dir + L"\\MOVIEZ").c_str());
    DeleteFileW((start_menu_dir() + L"\\" + kLinkName).c_str());
    DeleteFileW((start_menu_dir() + L"\\" + kDirectLinkName).c_str());
    RemoveDirectoryW(start_menu_dir().c_str());
    DeleteFileW(desktop_link().c_str());
    RegDeleteKeyW(HKEY_CURRENT_USER, kUninstallKey);
    const std::wstring setup = dir + L"\\" + kSetupName;
    if (lstrcmpiW(self_path().c_str(), setup.c_str()) == 0) {
        // Ein laufendes Programm kann sich nicht selbst löschen: cmd wartet kurz, löscht die Kopie und den
        // Ordner (rd ohne /s scheitert, wenn noch gruntz.ini drin ist, und lässt ihn dann stehen).
        std::wstring cmd = L"cmd.exe /c ping -n 3 127.0.0.1 >nul & del /f /q \"" + setup + L"\" & rd \"" + dir + L"\"";
        STARTUPINFOW si = {};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi = {};
        std::vector<wchar_t> line(cmd.begin(), cmd.end());
        line.push_back(0);
        if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si,
                           &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    } else {
        DeleteFileW(setup.c_str());
        RemoveDirectoryW(dir.c_str());
    }
    note(L"deinstalliert");
    return true;
}

std::wstring status_text(const FolderCheck& c, const std::wstring& dir) {
    if (dir.empty()) return L"Choose the folder where Gruntz is installed.";
    switch (c.state) {
        case FolderState::Missing:
            return L"No Gruntz installation in this folder (" + c.missing +
                   L" is missing). Choose the folder that contains GRUNTZ.REZ and GRUNTZ.VRZ.";
        case FolderState::Known:
            return L"Found Gruntz " + c.version + L". Ready to install.";
        case FolderState::Unknown:
            return L"Gruntz found, but this version is unknown. re-gruntz is tested with the English CD release 1.00 "
                   L"and "
                   L"patch 1.01 and may not work with it. If you try it, please report these values:\r\nGruntz.exe " +
                   widen(c.exe_sha256.empty() ? "missing or not readable" : c.exe_sha256.c_str()) + L"\r\nGRUNTZ.REZ " +
                   widen(c.rez_sha256.c_str());
    }
    return L"";
}

std::wstring dialog_text(HWND dlg, int id) {
    wchar_t buf[MAX_PATH] = {};
    GetDlgItemTextW(dlg, id, buf, MAX_PATH);
    return trimmed(buf);
}

void refresh(HWND dlg) {
    const std::wstring dir = dialog_text(dlg, IDC_GAME);
    const FolderCheck c = check_game_dir(dir);
    SetDlgItemTextW(dlg, IDC_STATUS, status_text(c, dir).c_str());
    EnableWindow(GetDlgItem(dlg, IDOK), c.state != FolderState::Missing);
    EnableWindow(GetDlgItem(dlg, IDC_UNINSTALL), exists(install_dir() + L"\\" + kExeName));
}

void browse(HWND dlg) {
    BROWSEINFOW bi = {};
    bi.hwndOwner = dlg;
    bi.lpszTitle = L"Choose the folder where Gruntz is installed";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return;
    wchar_t path[MAX_PATH];
    if (SHGetPathFromIDListW(pidl, path)) SetDlgItemTextW(dlg, IDC_GAME, path);
    CoTaskMemFree(pidl);
}

void on_install(HWND dlg) {
    const std::wstring game = dialog_text(dlg, IDC_GAME);
    const FolderCheck c = check_game_dir(game);
    note(L"Prüfung " + game + L": Gruntz.exe " + widen(c.exe_sha256.c_str()) + L", GRUNTZ.REZ " +
         widen(c.rez_sha256.c_str()));
    if (c.state == FolderState::Missing) return;
    if (c.state == FolderState::Unknown &&
        MessageBoxW(dlg, L"This version of Gruntz is unknown to re-gruntz. It may not start.\n\nInstall anyway?",
                    kTitle, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
        return;
    std::wstring err;
    if (!install(game, IsDlgButtonChecked(dlg, IDC_DESKTOP) == BST_CHECKED, err)) {
        note(L"Fehler: " + err);
        MessageBoxW(dlg, err.c_str(), kTitle, MB_OK | MB_ICONERROR);
        return;
    }
    refresh(dlg);
    const std::wstring launcher = install_dir() + L"\\" + kLauncherName;
    if (MessageBoxW(dlg,
                    (L"re-gruntz " + widen(REGRUNTZ_VERSION) +
                     L" is installed. Start it from the Start menu (re-gruntz) or the desktop shortcut. Both open the "
                     L"launcher, where you choose the display settings.\n\nOpen the launcher now?")
                        .c_str(),
                    kTitle, MB_YESNO | MB_ICONINFORMATION) == IDYES) {
        ShellExecuteW(dlg, nullptr, launcher.c_str(), nullptr, install_dir().c_str(), SW_SHOWNORMAL);
        EndDialog(dlg, 0);
    }
}

void on_uninstall(HWND dlg) {
    if (MessageBoxW(dlg,
                    (L"Remove re-gruntz from " + install_dir() +
                     L"? Your settings (gruntz.ini, launcher.ini) are kept.\n\n"
                     L"Gruntz itself is not touched.")
                        .c_str(),
                    kTitle, MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    std::wstring err;
    if (!uninstall(err)) {
        MessageBoxW(dlg, err.c_str(), kTitle, MB_OK | MB_ICONERROR);
        return;
    }
    MessageBoxW(dlg, L"re-gruntz has been removed.", kTitle, MB_OK | MB_ICONINFORMATION);
    if (dlg) EndDialog(dlg, 0);
}

INT_PTR CALLBACK dialog_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM) {
    // NOLINTNEXTLINE(bugprone-switch-missing-default-case): übrige Nachrichten behandelt Windows
    switch (msg) {
        case WM_INITDIALOG:
            SetWindowTextW(dlg, (L"re-gruntz " + widen(REGRUNTZ_VERSION) + L" Setup").c_str());
            SendMessageW(dlg, WM_SETICON, ICON_BIG,
                         reinterpret_cast<LPARAM>(LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1))));
            SetDlgItemTextW(dlg, IDC_GAME, reg_get(L"GruntzDir").c_str());
            SetDlgItemTextW(dlg, IDC_TARGET,
                            (L"re-gruntz will be installed for you only, to " + install_dir()).c_str());
            CheckDlgButton(dlg, IDC_DESKTOP, BST_CHECKED);
            refresh(dlg);
            return TRUE;
        case WM_COMMAND:
            // NOLINTNEXTLINE(bugprone-switch-missing-default-case): nur die Knöpfe dieses Dialogs
            switch (LOWORD(wp)) {
                case IDC_GAME:
                    if (HIWORD(wp) == EN_CHANGE) refresh(dlg);
                    return TRUE;
                case IDC_BROWSE:
                    browse(dlg);
                    return TRUE;
                case IDOK:
                    on_install(dlg);
                    return TRUE;
                case IDC_UNINSTALL:
                    on_uninstall(dlg);
                    return TRUE;
                case IDCANCEL:
                    EndDialog(dlg, 0);
                    return TRUE;
            }
            break;
    }
    return FALSE;
}

int run_quiet(const std::wstring& game, bool desktop, bool force, bool remove) {
    std::wstring err;
    if (remove) return uninstall(err) ? 0 : (note(L"Fehler: " + err), 1);
    const FolderCheck c = check_game_dir(game);
    note(L"Prüfung " + game + L": " + status_text(c, game));
    if (c.state == FolderState::Missing) return 3;
    if (c.state == FolderState::Unknown && !force) return 2;
    if (!install(game, desktop, err)) return (note(L"Fehler: " + err), 1);
    return 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    CoInitialize(nullptr);
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring game;
    bool quiet = false, desktop = false, force = false, remove = false;
    for (int i = 1; i < argc; ++i) {
        const std::wstring a = argv[i];
        if (lstrcmpiW(a.c_str(), L"/S") == 0)
            quiet = true;
        else if (lstrcmpiW(a.c_str(), L"/uninstall") == 0)
            remove = true;
        else if (lstrcmpiW(a.c_str(), L"/desktop") == 0)
            desktop = true;
        else if (lstrcmpiW(a.c_str(), L"/force") == 0)
            force = true;
        else if (lstrcmpiW(a.c_str(), L"/game") == 0 && i + 1 < argc)
            game = trimmed(argv[++i]);
        else if (lstrcmpiW(a.c_str(), L"/movies") == 0 && i + 1 < argc)
            g_movies = trimmed(argv[++i]);
    }
    LocalFree(argv);  // NOLINT(bugprone-multi-level-implicit-pointer-conversion): LocalFree nimmt void*
    note(L"re-gruntz-setup " + widen(REGRUNTZ_VERSION) + L" gestartet");
    int rc = 0;
    if (quiet)
        rc = run_quiet(game, desktop, force, remove);
    else if (remove)
        on_uninstall(nullptr);
    else if (const char* bg = std::getenv("GRUNTZ_BACKGROUND"); bg && *bg && std::string(bg) != "0")
        rc = 1;  // Testlauf (HANDBUCH.md Abschnitt 18): nie ein Setup-Fenster, ohne Fenster geht nur /S
    else
        DialogBoxW(inst, MAKEINTRESOURCEW(IDD_SETUP), nullptr, dialog_proc);
    note(L"Ende, Code " + std::to_wstring(rc));
    CoUninitialize();
    return rc;
}
