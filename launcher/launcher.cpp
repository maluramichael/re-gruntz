// re-gruntz-launcher.exe: Startfenster für re-gruntz (HANDBUCH.md Abschnitt 11, ohne Mods: Gruntz hat keine
// Mod-Schnittstelle). Nach re-evermore launcher/launcher.cpp.
//   re-gruntz-launcher.exe [-data <ordner>] [-background] [-quit <s>] [-play] [-speed <n>] [-level <l>] [-solve]
// Die letzten drei füllen die Developer-Felder vor (Speed-Modus, Karte 3447); sie werden nie gespeichert.
// Gruntz-Ordner wählen und prüfen (setup/game_check, derselbe Code wie das Setup), Anzeige einstellen (gruntz.ini der
// Engine, core/display_ini.h), "Play" startet gruntz.exe bzw. re-gruntz.exe aus demselben Ordner mit -data.
// Ordner: -data vor launcher.ini vor dem Apps-Eintrag des Setups (GruntzDir) vor dem Ordner des Launchers.
// Testschalter: -background (hinten ohne Aktivierung, setzt GRUNTZ_BACKGROUND, liest und schreibt keine ini),
// -quit <s> (nach s Sekunden schließen), -play (sofort starten und schließen). Exitcodes: 0 ok, 1 Fehler.
// ponytail: kein -shot per PrintWindow, kein Kopfbild aus den Spieldaten; dazu, wenn der Dialog wächst.
#include <windows.h>

#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>

#include <cwchar>
#include <string>
#include <vector>

#include "core/background.h"
#include "core/display_ini.h"
#include "core/game_options.h"
#include "game_check.h"
#include "launcher_resource.h"

#ifndef REGRUNTZ_VERSION
#define REGRUNTZ_VERSION "dev"
#endif

using namespace gruntz;

namespace {

const UINT_PTR kQuitTimer = 1;
const wchar_t kUninstallKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\re-gruntz";
// Auswahl der Kombinationsfelder in der Reihenfolge der Einträge, Werte wie DisplaySettings.
const char* const kModes[] = {"window", "borderless", "fullscreen"};
const wchar_t* const kModeNames[] = {L"Window", L"Borderless window", L"Fullscreen (640x480)"};
const char* const kFullscreenModes[] = {"borderless", "fullscreen"};
const wchar_t* const kFullscreenNames[] = {L"Borderless window", L"Fullscreen (640x480)"};
const int kSpeeds[] = {1, 2, 4, 8, 16};

struct LauncherState {
    std::wstring data_arg;   // -data
    double quit_after = -1;  // -quit <s>
    bool play_now = false;   // -play
    int speed = 1;           // -speed, -level, -solve: Developer-Felder
    std::wstring level;
    bool solve = false;
    bool modeless = false;   // im Hintergrundmodus nicht-modal angelegt
    int exit_code = 0;
};

LauncherState& state_of(HWND dlg) { return *reinterpret_cast<LauncherState*>(GetWindowLongPtrW(dlg, DWLP_USER)); }

void close_dialog(HWND dlg) {
    if (!state_of(dlg).modeless) {
        EndDialog(dlg, 0);
        return;
    }
    DestroyWindow(dlg);
    PostQuitMessage(0);
}

std::wstring exe_dir() {
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring p = buf;
    return p.substr(0, p.find_last_of(L"\\/"));
}

// Pfade für core/display_ini (std::string, ANSI wie der Rest der Engine).
std::string narrow(const std::wstring& w) {
    const int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n > 0 ? n : 1), '\0');
    WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    s.resize(s.size() - 1);
    return s;
}

std::wstring widen(const std::string& s) {
    std::wstring w;
    for (char c : s) w += wchar_t(static_cast<unsigned char>(c));
    return w;
}

std::wstring launcher_ini() { return exe_dir() + L"\\launcher.ini"; }
std::string engine_ini() { return narrow(exe_dir() + L"\\gruntz.ini"); }
// options.ini neben der Exe: Lautstärke, Scrollen, Battlez Setup und skip_intro (core/game_options.h).
std::string options_ini() { return narrow(exe_dir() + L"\\options.ini"); }

std::wstring engine_path() {
    for (const wchar_t* name : {L"gruntz.exe", L"re-gruntz.exe"}) {
        const std::wstring p = exe_dir() + L"\\" + name;
        if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) return p;
    }
    return L"";
}

std::wstring trimmed(std::wstring s) {
    while (!s.empty() && (s.back() == L' ' || s.back() == L'"')) s.pop_back();
    while (!s.empty() && (s.front() == L' ' || s.front() == L'"')) s.erase(0, 1);
    return s;
}

std::wstring dialog_text(HWND dlg, int id) {
    wchar_t buf[MAX_PATH] = {};
    GetDlgItemTextW(dlg, id, buf, MAX_PATH);
    return trimmed(buf);
}

std::wstring registry_game_dir() {
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kUninstallKey, 0, KEY_READ, &key) != ERROR_SUCCESS) return L"";
    wchar_t buf[MAX_PATH] = {};
    DWORD size = sizeof(buf) - sizeof(wchar_t), type = 0;
    const LONG r = RegQueryValueExW(key, L"GruntzDir", nullptr, &type, reinterpret_cast<BYTE*>(buf), &size);
    RegCloseKey(key);
    return r == ERROR_SUCCESS && type == REG_SZ ? buf : L"";
}

template <size_t N>
int index_of(const char* const (&table)[N], const std::string& v) {
    for (size_t i = 0; i < N; ++i)
        if (v == table[i]) return int(i);
    return 0;
}

DisplaySettings dialog_display(HWND dlg) {
    DisplaySettings d;
    const LRESULT m = SendDlgItemMessageW(dlg, IDC_MODE, CB_GETCURSEL, 0, 0);
    const LRESULT f = SendDlgItemMessageW(dlg, IDC_FULLSCREEN, CB_GETCURSEL, 0, 0);
    d.mode = kModes[m >= 0 && m < 3 ? m : 0];
    d.fullscreen_mode = kFullscreenModes[f >= 0 && f < 2 ? f : 0];
    d.integer_scale = IsDlgButtonChecked(dlg, IDC_INTEGER) == BST_CHECKED;
    d.blur_borders = IsDlgButtonChecked(dlg, IDC_BORDERS) == BST_CHECKED;
    return d;
}

// Ordner nach launcher.ini, Anzeige nach gruntz.ini; im Hintergrundmodus nichts (HANDBUCH.md Abschnitt 18).
void save_settings(HWND dlg) {
    if (background_mode()) return;
    WritePrivateProfileStringW(L"launcher", L"game", dialog_text(dlg, IDC_GAME).c_str(), launcher_ini().c_str());
    write_display_ini(engine_ini(), dialog_display(dlg));
    // Karte 3424: Haken "Skip the logo and intro movies"; die übrigen Werte der options.ini bleiben.
    GameOptions o;
    read_game_options(options_ini(), o);
    o.skip_intro = IsDlgButtonChecked(dlg, IDC_SKIPINTRO) == BST_CHECKED;
    write_game_options(options_ini(), o);
}

void refresh(HWND dlg) {
    const std::wstring dir = dialog_text(dlg, IDC_GAME);
    const setup::FolderCheck c = setup::check_game_dir(dir);
    std::wstring text;
    if (dir.empty()) text = L"Choose the folder where Gruntz is installed.";
    else if (c.state == setup::FolderState::Missing) text = L"No Gruntz installation here (" + c.missing + L" is missing).";
    else if (c.state == setup::FolderState::Known) text = L"Found Gruntz " + c.version + L".";
    else text = L"Gruntz found, but this version is unknown to re-gruntz. It may not work.";
    bool ok = c.state != setup::FolderState::Missing;
    if (engine_path().empty()) {
        text += L"\r\ngruntz.exe is missing next to the launcher.";
        ok = false;
    }
    SetDlgItemTextW(dlg, IDC_STATUS, text.c_str());
    EnableWindow(GetDlgItem(dlg, IDOK), ok);
}

bool play(HWND dlg) {
    std::wstring dir = dialog_text(dlg, IDC_GAME);
    const std::wstring exe = engine_path();
    if (exe.empty() || setup::check_game_dir(dir).state == setup::FolderState::Missing) return false;
    save_settings(dlg);
    if (dir.back() == L'\\') dir += L'.';  // Backslash vor dem Anführungszeichen würde es maskieren
    std::wstring line = L"\"" + exe + L"\" -data \"" + dir + L"\"";
    // Developer-Felder: nur Abweichungen vom normalen Start gehen an die Engine.
    const LRESULT sp = SendDlgItemMessageW(dlg, IDC_SPEED, CB_GETCURSEL, 0, 0);
    if (sp > 0 && sp < 5) line += L" -speed " + std::to_wstring(kSpeeds[sp]);
    const std::wstring level = dialog_text(dlg, IDC_LEVEL);
    if (!level.empty() && level.find(L'"') == std::wstring::npos) {
        line += L" -level \"" + level + L"\"";
        if (IsDlgButtonChecked(dlg, IDC_SOLVE) == BST_CHECKED) line += L" -solve";
    }
    if (background_mode()) line += L" -quit 2";  // Testlauf: Engine beendet sich selbst
    std::vector<wchar_t> buf(line.begin(), line.end());
    buf.push_back(0);
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(exe.c_str(), buf.data(), nullptr, nullptr, FALSE, 0, nullptr, exe_dir().c_str(), &si, &pi))
        return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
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

void fill_controls(HWND dlg, const LauncherState& st) {
    std::wstring dir = st.data_arg;
    DisplaySettings d;
    GameOptions opts;
    if (!background_mode()) {
        read_game_options(options_ini(), opts);
        wchar_t buf[MAX_PATH] = {};
        GetPrivateProfileStringW(L"launcher", L"game", L"", buf, MAX_PATH, launcher_ini().c_str());
        if (dir.empty()) dir = buf;
        read_display_ini(engine_ini(), d);
    }
    if (dir.empty()) dir = registry_game_dir();
    if (dir.empty() && setup::check_game_dir(exe_dir()).state != setup::FolderState::Missing) dir = exe_dir();
    SetDlgItemTextW(dlg, IDC_GAME, dir.c_str());
    for (const wchar_t* n : kModeNames) SendDlgItemMessageW(dlg, IDC_MODE, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(n));
    for (const wchar_t* n : kFullscreenNames)
        SendDlgItemMessageW(dlg, IDC_FULLSCREEN, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(n));
    SendDlgItemMessageW(dlg, IDC_MODE, CB_SETCURSEL, WPARAM(index_of(kModes, d.mode)), 0);
    SendDlgItemMessageW(dlg, IDC_FULLSCREEN, CB_SETCURSEL, WPARAM(index_of(kFullscreenModes, d.fullscreen_mode)), 0);
    CheckDlgButton(dlg, IDC_INTEGER, d.integer_scale ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_BORDERS, d.blur_borders ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_SKIPINTRO, opts.skip_intro ? BST_CHECKED : BST_UNCHECKED);
    for (int i = 0; i < 5; ++i) {
        const std::wstring n = std::to_wstring(kSpeeds[i]) + L"x";
        SendDlgItemMessageW(dlg, IDC_SPEED, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(n.c_str()));
        if (i == 0 || kSpeeds[i] == st.speed) SendDlgItemMessageW(dlg, IDC_SPEED, CB_SETCURSEL, WPARAM(i), 0);
    }
    SetDlgItemTextW(dlg, IDC_LEVEL, st.level.c_str());
    CheckDlgButton(dlg, IDC_SOLVE, st.solve ? BST_CHECKED : BST_UNCHECKED);
}

INT_PTR init_dialog(HWND dlg, LauncherState& st) {
    SetWindowLongPtrW(dlg, DWLP_USER, reinterpret_cast<LONG_PTR>(&st));
    SetWindowTextW(dlg, (L"re-gruntz " + widen(REGRUNTZ_VERSION)).c_str());
    HICON icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    SendMessageW(dlg, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
    SendMessageW(dlg, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
    fill_controls(dlg, st);
    refresh(dlg);
    if (st.quit_after >= 0) SetTimer(dlg, kQuitTimer, UINT(st.quit_after * 1000), nullptr);
    if (st.play_now) {
        if (!play(dlg)) st.exit_code = 1;
        close_dialog(dlg);
    }
    // FALSE: kein Fokus; im Hintergrundmodus wird der Dialog nach dem Anlegen ohne Aktivierung gezeigt.
    return background_mode() ? FALSE : TRUE;
}

INT_PTR CALLBACK dialog_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_INITDIALOG:
        return init_dialog(dlg, *reinterpret_cast<LauncherState*>(lp));
    case WM_TIMER:
        if (wp == kQuitTimer) close_dialog(dlg);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_GAME:
            if (HIWORD(wp) == EN_CHANGE) refresh(dlg);
            return TRUE;
        case IDC_BROWSE:
            browse(dlg);
            return TRUE;
        case IDOK:
            if (play(dlg)) close_dialog(dlg);
            return TRUE;
        case IDC_SAVE:
            save_settings(dlg);
            return TRUE;
        case IDCANCEL:
            close_dialog(dlg);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

LauncherState parse_args() {
    LauncherState st;
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; i < argc; ++i) {
        const std::wstring a = argv[i];
        const bool has_value = i + 1 < argc;
        if (a == L"-data" && has_value) st.data_arg = trimmed(argv[++i]);
        else if (a == L"-background") set_background_mode();
        else if (a == L"-play") st.play_now = true;
        else if (a == L"-speed" && has_value) st.speed = _wtoi(argv[++i]);
        else if (a == L"-level" && has_value) st.level = trimmed(argv[++i]);
        else if (a == L"-solve") st.solve = true;
        else if (a == L"-quit" && has_value) {
            st.quit_after = std::wcstod(argv[++i], nullptr);
            set_background_mode();
        }
    }
    LocalFree(argv);
    return st;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    LauncherState st = parse_args();
    CoInitialize(nullptr);
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    const LPARAM param = reinterpret_cast<LPARAM>(&st);
    if (background_mode()) {
        st.modeless = true;
        // Unsichtbar anlegen, dann hinten ohne Aktivierung zeigen (HANDBUCH.md Abschnitt 18).
        HWND dlg = CreateDialogParamW(inst, MAKEINTRESOURCEW(IDD_LAUNCHER), nullptr, dialog_proc, param);
        if (!dlg) return st.play_now ? st.exit_code : 1;
        if (IsWindow(dlg)) SetWindowPos(dlg, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        MSG m;
        while (GetMessageW(&m, nullptr, 0, 0) > 0) {
            if (!IsDialogMessageW(dlg, &m)) {
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
        }
    } else {
        DialogBoxParamW(inst, MAKEINTRESOURCEW(IDD_LAUNCHER), nullptr, dialog_proc, param);
    }
    CoUninitialize();
    return st.exit_code;
}
