// re-gruntz-launcher.exe: Startfenster für re-gruntz (HANDBUCH.md Abschnitt 11, ohne Mods: Gruntz hat keine
// Mod-Schnittstelle). Nach re-evermore launcher/launcher.cpp.
//   re-gruntz-launcher.exe [-data <ordner>] [-background] [-quit <s>] [-play] [-speed <n>] [-level <l>] [-solve]
// Die letzten drei füllen die Developer-Felder vor (Speed-Modus, Karte 3447); sie werden nie gespeichert.
// Gruntz-Ordner wählen und prüfen (setup/game_check, derselbe Code wie das Setup), Reiter Game, Graphics, Developer
// (nach re-evermore): jeder Schalter der Engine und jeder ini-Schlüssel hat ein Bedienelement (launcher_logic.cpp,
// Karte 3463). "Play" startet gruntz.exe bzw. re-gruntz.exe aus demselben Ordner mit -data und den gefüllten Feldern.
// Ordner: -data vor launcher.ini vor dem Apps-Eintrag des Setups (GruntzDir) vor dem Ordner des Launchers.
// Testschalter: -background (hinten ohne Aktivierung, setzt GRUNTZ_BACKGROUND, liest und schreibt keine ini),
// -quit <s> (nach s Sekunden schließen), -play (sofort starten und schließen). Exitcodes: 0 ok, 1 Fehler.
// ponytail: kein -shot per PrintWindow, kein Kopfbild aus den Spieldaten; Bilder nimmt man von außen auf.
#include <windows.h>

#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>

#include <cwchar>
#include <iterator>
#include <string>
#include <vector>

#include <re/background.h>
#include "core/background.h"
#include "core/display_ini.h"
#include "core/game_options.h"
#include "game_check.h"
#include "launcher_logic.h"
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
const wchar_t* const kOpponentNames[] = {L"None", L"Easy", L"Normal", L"Difficult"};
const wchar_t* const kSpeedNames[] = {L"1x", L"2x", L"4x", L"8x", L"16x"};
const wchar_t* const kScaleNames[] = {L"1x", L"2x", L"3x", L"4x"};
const wchar_t* const kSizeNames[] = {L"800x600", L"1024x768", L"1280x720", L"1280x960"};
// Ziele von -menu (engine/frontend Frontend::jump_to), Feld frei für "ziel:KNOPF".
const wchar_t* const kMenuTargets[] = {L"",        L"attract",     L"main",  L"single",  L"questz",  L"training",
                                       L"area1",   L"area2",       L"area3", L"area4",   L"area5",   L"area6",
                                       L"area7",   L"area8",       L"multi", L"moviez",  L"options", L"custom",
                                       L"battlez", L"battlesetup", L"help",  L"credits", L"loading", L"booty"};

// Reiter und ihre Felder: show_page blendet nur die des gewählten Reiters ein.
struct PageItem {
    int id;
    int page;
};
const wchar_t* const kTabNames[] = {L"Game", L"Graphics", L"Developer", L"Network", L"Autopilot"};
const PageItem kPages[] = {
    {IDC_SKIPINTRO, 0},
    {IDC_EASY, 0},
    {IDC_L_SOUNDVOL, 0},
    {IDC_SOUNDVOL, 0},
    {IDC_L_MUSICVOL, 0},
    {IDC_MUSICVOL, 0},
    {IDC_L_VOICEVOL, 0},
    {IDC_VOICEVOL, 0},
    {IDC_L_SCROLL, 0},
    {IDC_SCROLL, 0},
    {IDC_L_BATTLEZ, 0},
    {IDC_L_OPPONENT1, 0},
    {IDC_OPPONENT1, 0},
    {IDC_L_OPPONENT2, 0},
    {IDC_OPPONENT2, 0},
    {IDC_L_OPPONENT3, 0},
    {IDC_OPPONENT3, 0},
    {IDC_L_MAXGRUNTZ, 0},
    {IDC_MAXGRUNTZ, 0},
    {IDC_L_MENUKEY, 0},
    {IDC_MENUKEY, 0},
    {IDC_L_MODE, 1},
    {IDC_MODE, 1},
    {IDC_L_FULLSCREEN, 1},
    {IDC_FULLSCREEN, 1},
    {IDC_INTEGER, 1},
    {IDC_BORDERS, 1},
    {IDC_L_RES, 1},
    {IDC_RES, 1},
    {IDC_L_SCALE, 1},
    {IDC_SCALE, 1},
    {IDC_L_SPEED, 2},
    {IDC_SPEED, 2},
    {IDC_L_LEVEL, 2},
    {IDC_LEVEL, 2},
    {IDC_L_MENU, 2},
    {IDC_MENU, 2},
    {IDC_L_CAM, 2},
    {IDC_CAM, 2},
    {IDC_L_QUIT, 2},
    {IDC_QUIT, 2},
    {IDC_L_SHOT_AT, 2},
    {IDC_SHOT_AT, 2},
    {IDC_L_SHOT, 2},
    {IDC_SHOT, 2},
    {IDC_L_SCRIPT, 2},
    {IDC_SCRIPT, 2},
    {IDC_L_RECORD, 2},
    {IDC_RECORD, 2},
    {IDC_L_REPLAY, 2},
    {IDC_REPLAY, 2},
    {IDC_L_MUSIC, 2},
    {IDC_MUSIC, 2},
    {IDC_L_SOUND, 2},
    {IDC_SOUND, 2},
    {IDC_SOLVE, 2},
    {IDC_HEADLESS, 2},
    {IDC_BACKGROUND, 2},
    {IDC_GRUNTS, 2},
    {IDC_GALLERY, 2},
    {IDC_ASSWITCHES, 2},
    {IDC_L_NAME, 3},
    {IDC_NAME, 3},
    {IDC_L_PORT, 3},
    {IDC_PORT, 3},
    {IDC_HOST, 3},
    {IDC_L_JOIN, 3},
    {IDC_JOIN, 3},
    {IDC_L_NETHINT, 3},
    {IDC_SHOWCASE, 4},
    {IDC_L_SHOWCASE_WINDOW, 4},
    {IDC_SHOWCASE_WINDOW, 4},
    {IDC_L_SHOWCASE_SPEED, 4},
    {IDC_SHOWCASE_SPEED, 4},
    {IDC_SHOWCASE_SOUND, 4},
    {IDC_SHOWCASE_HOLD, 4},
    {IDC_L_SHOWCASE_RECORD, 4},
    {IDC_SHOWCASE_RECORD, 4},
    {IDC_L_SHOWCASE_HINT, 4},
    {IDC_L_AUTOPILOT_FROM, 4},
    {IDC_AUTOPILOT_FROM, 4},
    {IDC_L_AUTOPILOT_TO, 4},
    {IDC_AUTOPILOT_TO, 4},
};

struct LauncherState {
    std::wstring data_arg;   // -data
    double quit_after = -1;  // -quit <s>
    bool play_now = false;   // -play
    int speed = 1;           // -speed, -level, -solve: Developer-Felder
    std::wstring level;
    bool solve = false;
    bool modeless = false;  // im Hintergrundmodus nicht-modal angelegt
    int exit_code = 0;
};

LauncherState& state_of(HWND dlg) {
    return *reinterpret_cast<LauncherState*>(GetWindowLongPtrW(dlg, DWLP_USER));
}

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

std::wstring launcher_ini() {
    return exe_dir() + L"\\launcher.ini";
}
std::string engine_ini() {
    return narrow(exe_dir() + L"\\gruntz.ini");
}
// options.ini neben der Exe: Lautstärke, Scrollen, Battlez Setup und skip_intro (core/game_options.h).
std::string options_ini() {
    return narrow(exe_dir() + L"\\options.ini");
}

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
    HWND h = GetDlgItem(dlg, id);
    std::vector<wchar_t> buf(size_t(GetWindowTextLengthW(h)) + 1);
    GetWindowTextW(h, buf.data(), int(buf.size()));
    return trimmed(buf.data());
}

bool checked(HWND dlg, int id) {
    return IsDlgButtonChecked(dlg, id) == BST_CHECKED;
}

void check_box(HWND dlg, int id, bool on) {
    CheckDlgButton(dlg, id, on ? BST_CHECKED : BST_UNCHECKED);
}

template <size_t N>
void fill_combo(HWND dlg, int id, const wchar_t* const (&items)[N]) {
    for (const wchar_t* item : items) SendDlgItemMessageW(dlg, id, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item));
}

// Alle gefüllten Felder, die als Schalter an die Engine gehen, so wie die Tabelle sie nennt.
SwitchValues dialog_switches(HWND dlg) {
    SwitchValues values;
    for (const LauncherSwitch& s : launcher_switches()) {
        if (s.kind == SwitchKind::Folder || s.kind == SwitchKind::Setting) continue;
        const std::wstring v = s.kind == SwitchKind::Flag ? std::wstring(checked(dlg, s.control) ? L"1" : L"")
                                                          : dialog_text(dlg, s.control);
        if (!v.empty()) values[s.name] = v;
    }
    return values;
}

// options.ini: die Felder des Reiters Game über die Werte, die schon dastehen.
GameOptions dialog_options(HWND dlg) {
    GameOptions o;
    if (!background_mode()) read_game_options(options_ini(), o);
    o.skip_intro = checked(dlg, IDC_SKIPINTRO);
    o.easy_mode = checked(dlg, IDC_EASY);
    for (const LauncherOptionList& list : launcher_option_lists()) {
        const LRESULT i = SendDlgItemMessageW(dlg, list.control, CB_GETCURSEL, 0, 0);
        if (i >= 0 && i < list.count) list.value(o) = list.first + int(i);
    }
    return o;
}

std::wstring registry_game_dir() {
    HKEY key = nullptr;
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
    d.integer_scale = checked(dlg, IDC_INTEGER);
    d.blur_borders = checked(dlg, IDC_BORDERS);
    return d;
}

// Ordner, Bildgröße, Fensterfaktor, Spielername und Port nach launcher.ini, Anzeige nach gruntz.ini, Spiel nach
// options.ini; im Hintergrundmodus nichts (HANDBUCH.md Abschnitt 18). Die Developer-Felder, -host und -join werden nie
// gespeichert.
void save_settings(HWND dlg) {
    if (background_mode()) return;
    WritePrivateProfileStringW(L"launcher", L"game", dialog_text(dlg, IDC_GAME).c_str(), launcher_ini().c_str());
    WritePrivateProfileStringW(L"launcher", L"res", dialog_text(dlg, IDC_RES).c_str(), launcher_ini().c_str());
    WritePrivateProfileStringW(L"launcher", L"scale", dialog_text(dlg, IDC_SCALE).c_str(), launcher_ini().c_str());
    WritePrivateProfileStringW(L"launcher", L"name", dialog_text(dlg, IDC_NAME).c_str(), launcher_ini().c_str());
    WritePrivateProfileStringW(L"launcher", L"port", dialog_text(dlg, IDC_PORT).c_str(), launcher_ini().c_str());
    write_display_ini(engine_ini(), dialog_display(dlg));
    write_game_options(options_ini(), dialog_options(dlg));
}

void refresh(HWND dlg) {
    const std::wstring dir = dialog_text(dlg, IDC_GAME);
    const setup::FolderCheck c = setup::check_game_dir(dir);
    std::wstring text;
    if (dir.empty())
        text = L"Choose the folder where Gruntz is installed.";
    else if (c.state == setup::FolderState::Missing)
        text = L"No Gruntz installation here (" + c.missing + L" is missing).";
    else if (c.state == setup::FolderState::Known)
        text = L"Found Gruntz " + c.version + L".";
    else
        text = L"Gruntz found, but this version is unknown to re-gruntz. It may not work.";
    bool ok = c.state != setup::FolderState::Missing;
    if (engine_path().empty()) {
        text += L"\r\ngruntz.exe is missing next to the launcher.";
        ok = false;
    }
    SetDlgItemTextW(dlg, IDC_STATUS, text.c_str());
    EnableWindow(GetDlgItem(dlg, IDOK), ok);
}

bool play(HWND dlg) {
    const std::wstring dir = dialog_text(dlg, IDC_GAME);
    const std::wstring exe = engine_path();
    if (exe.empty() || setup::check_game_dir(dir).state == setup::FolderState::Missing) return false;
    const SwitchValues values = dialog_switches(dlg);
    const std::wstring error = check_switches(values);
    if (!error.empty()) {
        SetDlgItemTextW(dlg, IDC_STATUS, error.c_str());
        return false;
    }
    save_settings(dlg);
    const bool as_switches = checked(dlg, IDC_ASSWITCHES);
    const DisplaySettings display = dialog_display(dlg);
    const GameOptions options = dialog_options(dlg);
    std::wstring line =
        L"\"" + exe + L"\" " +
        engine_arguments(dir, values, as_switches ? &display : nullptr, as_switches ? &options : nullptr);
    if (background_mode() && !values.count("quit")) line += L" -quit 2";  // Testlauf: Engine beendet sich selbst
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

void show_page(HWND dlg, int page) {
    for (const PageItem& item : kPages) ShowWindow(GetDlgItem(dlg, item.id), item.page == page ? SW_SHOW : SW_HIDE);
}

void fill_game(HWND dlg, GameOptions opts) {
    check_box(dlg, IDC_SKIPINTRO, opts.skip_intro);
    check_box(dlg, IDC_EASY, opts.easy_mode);
    for (const LauncherOptionList& list : launcher_option_lists()) {
        const std::string key = list.key;
        for (int i = 0; i < list.count; ++i) {
            const std::wstring item = key.compare(0, 15, "battle_opponent") == 0 ? std::wstring(kOpponentNames[i])
                                                                                 : std::to_wstring(list.first + i);
            SendDlgItemMessageW(dlg, list.control, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
        }
        SendDlgItemMessageW(dlg, list.control, CB_SETCURSEL, WPARAM(list.value(opts) - list.first), 0);
    }
}

void fill_graphics(HWND dlg, const DisplaySettings& d) {
    fill_combo(dlg, IDC_MODE, kModeNames);
    fill_combo(dlg, IDC_FULLSCREEN, kFullscreenNames);
    SendDlgItemMessageW(dlg, IDC_MODE, CB_SETCURSEL, WPARAM(index_of(kModes, d.mode)), 0);
    SendDlgItemMessageW(dlg, IDC_FULLSCREEN, CB_SETCURSEL, WPARAM(index_of(kFullscreenModes, d.fullscreen_mode)), 0);
    check_box(dlg, IDC_INTEGER, d.integer_scale);
    check_box(dlg, IDC_BORDERS, d.blur_borders);
    fill_combo(dlg, IDC_RES, kSizeNames);
    fill_combo(dlg, IDC_SCALE, kScaleNames);
    SendDlgItemMessageW(dlg, IDC_SCALE, CB_SETCURSEL, 0, 0);
}

void fill_developer(HWND dlg, const LauncherState& st) {
    fill_combo(dlg, IDC_SPEED, kSpeedNames);
    fill_combo(dlg, IDC_MENU, kMenuTargets);
    SetDlgItemTextW(dlg, IDC_SPEED, (std::to_wstring(st.speed > 1 ? st.speed : 1) + L"x").c_str());
    SetDlgItemTextW(dlg, IDC_LEVEL, st.level.c_str());
    check_box(dlg, IDC_SOLVE, st.solve);
}

void fill_controls(HWND dlg, const LauncherState& st) {
    std::wstring dir = st.data_arg;
    DisplaySettings d;
    GameOptions opts;
    std::wstring res, scale = L"1x", name, port;
    if (!background_mode()) {
        read_game_options(options_ini(), opts);
        wchar_t buf[MAX_PATH] = {};
        GetPrivateProfileStringW(L"launcher", L"game", L"", buf, MAX_PATH, launcher_ini().c_str());
        if (dir.empty()) dir = buf;
        GetPrivateProfileStringW(L"launcher", L"res", L"", buf, MAX_PATH, launcher_ini().c_str());
        res = buf;
        GetPrivateProfileStringW(L"launcher", L"scale", L"1x", buf, MAX_PATH, launcher_ini().c_str());
        scale = buf;
        GetPrivateProfileStringW(L"launcher", L"name", L"", buf, MAX_PATH, launcher_ini().c_str());
        name = buf;
        GetPrivateProfileStringW(L"launcher", L"port", L"", buf, MAX_PATH, launcher_ini().c_str());
        port = buf;
        read_display_ini(engine_ini(), d);
    }
    if (dir.empty()) dir = registry_game_dir();
    if (dir.empty() && setup::check_game_dir(exe_dir()).state != setup::FolderState::Missing) dir = exe_dir();
    SetDlgItemTextW(dlg, IDC_GAME, dir.c_str());
    fill_game(dlg, opts);
    fill_graphics(dlg, d);
    SetDlgItemTextW(dlg, IDC_RES, res.c_str());
    SendDlgItemMessageW(dlg, IDC_SCALE, CB_SELECTSTRING, WPARAM(-1), reinterpret_cast<LPARAM>(scale.c_str()));
    fill_developer(dlg, st);
    SetDlgItemTextW(dlg, IDC_NAME, name.c_str());
    SetDlgItemTextW(dlg, IDC_PORT, port.c_str());
    HWND tabs = GetDlgItem(dlg, IDC_TABS);
    for (int i = 0; i < int(std::size(kTabNames)); ++i) {
        TCITEMW item = {};
        item.mask = TCIF_TEXT;
        item.pszText = const_cast<LPWSTR>(kTabNames[i]);
        SendMessageW(tabs, TCM_INSERTITEMW, WPARAM(i), reinterpret_cast<LPARAM>(&item));
    }
    show_page(dlg, 0);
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
    // NOLINTNEXTLINE(bugprone-switch-missing-default-case): übrige Nachrichten behandelt Windows
    switch (msg) {
        case WM_INITDIALOG:
            return init_dialog(dlg, *reinterpret_cast<LauncherState*>(lp));
        case WM_TIMER:
            if (wp == kQuitTimer) close_dialog(dlg);
            return TRUE;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            // Beschriftungen und Haken auf der hellen Reiterfläche sonst mit grauem Kasten: alles innerhalb des Reiters
            // bekommt den Fensterhintergrund.
            RECT tab, ctl;
            GetWindowRect(GetDlgItem(dlg, IDC_TABS), &tab);
            GetWindowRect(reinterpret_cast<HWND>(lp), &ctl);
            const POINT mid = {(ctl.left + ctl.right) / 2, (ctl.top + ctl.bottom) / 2};
            if (!PtInRect(&tab, mid)) break;
            // ponytail: fester Ton der Reiterfläche unter Windows 11; auf XP (Verlauf) bliebe ein schwacher Kasten.
            static const HBRUSH page = CreateSolidBrush(RGB(249, 249, 249));
            SetBkColor(reinterpret_cast<HDC>(wp), RGB(249, 249, 249));
            return reinterpret_cast<INT_PTR>(page);
        }
        case WM_NOTIFY:
            if (reinterpret_cast<NMHDR*>(lp)->idFrom == IDC_TABS && reinterpret_cast<NMHDR*>(lp)->code == TCN_SELCHANGE)
                show_page(dlg, int(SendDlgItemMessageW(dlg, IDC_TABS, TCM_GETCURSEL, 0, 0)));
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
        if (a == L"-data" && has_value)
            st.data_arg = trimmed(argv[++i]);
        else if (a == L"-background")
            set_background_mode();
        else if (a == L"-play")
            st.play_now = true;
        else if (a == L"-speed" && has_value)
            st.speed = _wtoi(argv[++i]);
        else if (a == L"-level" && has_value)
            st.level = trimmed(argv[++i]);
        else if (a == L"-solve")
            st.solve = true;
        else if (a == L"-quit" && has_value) {
            st.quit_after = std::wcstod(argv[++i], nullptr);
            set_background_mode();
        }
    }
    LocalFree(argv);  // NOLINT(bugprone-multi-level-implicit-pointer-conversion): LocalFree nimmt void*
    return st;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    LauncherState st = parse_args();
    CoInitialize(nullptr);
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_STANDARD_CLASSES | ICC_TAB_CLASSES};
    InitCommonControlsEx(&icc);
    const LPARAM param = reinterpret_cast<LPARAM>(&st);
    if (background_mode()) {
        st.modeless = true;
        // Unsichtbar anlegen, dann außerhalb aller Bildschirme ohne Aktivierung zeigen (HANDBUCH.md Abschnitt 18).
        HWND dlg = CreateDialogParamW(inst, MAKEINTRESOURCEW(IDD_LAUNCHER), nullptr, dialog_proc, param);
        if (!dlg) return st.play_now ? st.exit_code : 1;
        if (IsWindow(dlg))
            SetWindowPos(dlg, HWND_BOTTOM, re::kBackgroundPos, re::kBackgroundPos, 0, 0,
                         SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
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
