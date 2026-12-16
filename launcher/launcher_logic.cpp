#include "launcher_logic.h"

#include <cwchar>

#include "launcher_resource.h"

namespace gruntz {
namespace {

#define CONTROL_ID(id) id, #id

std::vector<std::wstring> words(const std::wstring& s) {
    std::vector<std::wstring> out(1);
    for (wchar_t c : s) {
        if (c == L' ' || c == L'\t' || c == L',') {
            if (!out.back().empty()) out.emplace_back();
        } else {
            out.back() += c;
        }
    }
    if (out.back().empty()) out.pop_back();
    return out;
}

bool integer(const std::wstring& s, long& out) {
    wchar_t* end = nullptr;
    out = std::wcstol(s.c_str(), &end, 10);
    return !s.empty() && !*end;
}

// Wert, wie er hinter dem Schalter steht (mit führendem Leerzeichen); false, wenn er nicht geht. Leer bei Vorgabe.
bool argument_value(const LauncherSwitch& s, const std::wstring& v, std::wstring& out) {
    out.clear();
    if (v.find(L'"') != std::wstring::npos) return false;
    long a = 0, b = 0;
    switch (s.kind) {
        case SwitchKind::Text: {
            if (std::string(s.name) == "menu" && v[0] == L'-') return false;  // die Engine läse es als Schalter
            // Backslashes vor dem schließenden Anführungszeichen verdoppeln (Regel von CommandLineToArgvW und der CRT).
            const size_t last = v.find_last_not_of(L'\\');
            const size_t slashes = v.size() - (last == std::wstring::npos ? 0 : last + 1);
            out = L" \"" + v + std::wstring(slashes, L'\\') + L"\"";
            return true;
        }
        case SwitchKind::Factor: {
            std::wstring n = v;
            if (n.back() == L'x') n.pop_back();
            if (!integer(n, a) || a < 1 || a > 1000) return false;
            if (a > 1) out = L" " + std::to_wstring(a);
            return true;
        }
        case SwitchKind::Seconds: {
            std::wstring n = v;
            for (wchar_t& c : n)
                if (c == L',') c = L'.';
            wchar_t* end = nullptr;
            const double t = std::wcstod(n.c_str(), &end);
            if (*end || !(t > 0 && t < 1e6)) return false;
            out = L" " + n;
            return true;
        }
        case SwitchKind::Size: {
            const size_t x = v.find(L'x');
            if (x == std::wstring::npos || !integer(v.substr(0, x), a) || !integer(v.substr(x + 1), b) || a < 320 ||
                a > 8192 || b < 240 || b > 8192)
                return false;
            out = L" " + v;
            return true;
        }
        case SwitchKind::Port:
            if (!integer(v, a) || a < 1 || a > 65535) return false;
            out = L" " + std::to_wstring(a);
            return true;
        case SwitchKind::Pair: {
            const std::vector<std::wstring> w = words(v);
            if (w.size() != 2 || !integer(w[0], a) || !integer(w[1], b)) return false;
            out = L" " + std::to_wstring(a) + L" " + std::to_wstring(b);
            return true;
        }
        default:
            return true;
    }
}

}  // namespace

const std::vector<LauncherSwitch>& launcher_switches() {
    static const std::vector<LauncherSwitch> table = {
        {"data", SwitchKind::Folder, CONTROL_ID(IDC_GAME)},
        {"mode", SwitchKind::Setting, CONTROL_ID(IDC_MODE)},
        {"integer", SwitchKind::Setting, CONTROL_ID(IDC_INTEGER)},
        {"borders", SwitchKind::Setting, CONTROL_ID(IDC_BORDERS)},
        {"skipintro", SwitchKind::Setting, CONTROL_ID(IDC_SKIPINTRO)},
        {"intro", SwitchKind::Setting, CONTROL_ID(IDC_SKIPINTRO)},
        {"name", SwitchKind::Text, CONTROL_ID(IDC_NAME)},
        {"port", SwitchKind::Port, CONTROL_ID(IDC_PORT)},
        {"host", SwitchKind::Flag, CONTROL_ID(IDC_HOST)},
        {"join", SwitchKind::Text, CONTROL_ID(IDC_JOIN)},
        {"res", SwitchKind::Size, CONTROL_ID(IDC_RES)},
        {"scale", SwitchKind::Factor, CONTROL_ID(IDC_SCALE)},
        {"speed", SwitchKind::Factor, CONTROL_ID(IDC_SPEED)},
        {"level", SwitchKind::Text, CONTROL_ID(IDC_LEVEL)},
        {"solve", SwitchKind::Flag, CONTROL_ID(IDC_SOLVE)},
        {"showcase", SwitchKind::Flag, CONTROL_ID(IDC_SHOWCASE)},
        {"showcase-window", SwitchKind::Text, CONTROL_ID(IDC_SHOWCASE_WINDOW)},
        {"showcase-speed", SwitchKind::Text, CONTROL_ID(IDC_SHOWCASE_SPEED)},
        {"showcase-sound", SwitchKind::Flag, CONTROL_ID(IDC_SHOWCASE_SOUND)},
        {"showcase-hold", SwitchKind::Flag, CONTROL_ID(IDC_SHOWCASE_HOLD)},
        {"showcase-record", SwitchKind::Text, CONTROL_ID(IDC_SHOWCASE_RECORD)},
        {"autopilot-from", SwitchKind::Text, CONTROL_ID(IDC_AUTOPILOT_FROM)},
        {"autopilot-to", SwitchKind::Text, CONTROL_ID(IDC_AUTOPILOT_TO)},
        // Seconds: beliebige positive Kommazahl, hier ein Faktor wie 6,5.
        {"menu", SwitchKind::Text, CONTROL_ID(IDC_MENU)},
        {"cam", SwitchKind::Pair, CONTROL_ID(IDC_CAM)},
        {"quit", SwitchKind::Seconds, CONTROL_ID(IDC_QUIT)},
        {"shot", SwitchKind::Text, CONTROL_ID(IDC_SHOT)},
        {"shot-at", SwitchKind::Seconds, CONTROL_ID(IDC_SHOT_AT)},
        {"script", SwitchKind::Text, CONTROL_ID(IDC_SCRIPT)},
        {"record", SwitchKind::Text, CONTROL_ID(IDC_RECORD)},
        {"replay", SwitchKind::Text, CONTROL_ID(IDC_REPLAY)},
        {"music", SwitchKind::Text, CONTROL_ID(IDC_MUSIC)},
        {"sound", SwitchKind::Text, CONTROL_ID(IDC_SOUND)},
        {"headless", SwitchKind::Flag, CONTROL_ID(IDC_HEADLESS)},
        {"background", SwitchKind::Flag, CONTROL_ID(IDC_BACKGROUND)},
        {"grunts", SwitchKind::Flag, CONTROL_ID(IDC_GRUNTS)},
        {"grunt-gallery", SwitchKind::Flag, CONTROL_ID(IDC_GALLERY)},
    };
    return table;
}

const std::vector<LauncherOptionList>& launcher_option_lists() {
    static const std::vector<LauncherOptionList> lists = {
        {"sound_volume", IDC_SOUNDVOL, 0, GameOptions::kSteps + 1, [](GameOptions& o) -> int& { return o.sound; }},
        {"voice_volume", IDC_VOICEVOL, 0, GameOptions::kSteps + 1, [](GameOptions& o) -> int& { return o.voice; }},
        {"music_volume", IDC_MUSICVOL, 0, GameOptions::kSteps + 1, [](GameOptions& o) -> int& { return o.music; }},
        {"scroll_speed", IDC_SCROLL, 1, GameOptions::kScrollLevels, [](GameOptions& o) -> int& { return o.scroll; }},
        {"battle_opponent1", IDC_OPPONENT1, 0, 4, [](GameOptions& o) -> int& { return o.battle_opponent[0]; }},
        {"battle_opponent2", IDC_OPPONENT2, 0, 4, [](GameOptions& o) -> int& { return o.battle_opponent[1]; }},
        {"battle_opponent3", IDC_OPPONENT3, 0, 4, [](GameOptions& o) -> int& { return o.battle_opponent[2]; }},
        {"battle_max_gruntz", IDC_MAXGRUNTZ, 1, 15, [](GameOptions& o) -> int& { return o.battle_max_gruntz; }},
        {"menu_key", IDC_MENUKEY, 1, 12, [](GameOptions& o) -> int& { return o.menu_key; }},
    };
    return lists;
}

const std::vector<LauncherIniKey>& launcher_ini_keys() {
    static const std::vector<LauncherIniKey> keys = {
        {"gruntz.ini", "window", CONTROL_ID(IDC_MODE)},
        {"gruntz.ini", "fullscreen", CONTROL_ID(IDC_FULLSCREEN)},
        {"gruntz.ini", "integer_scale", CONTROL_ID(IDC_INTEGER)},
        {"gruntz.ini", "borders", CONTROL_ID(IDC_BORDERS)},
        {"options.ini", "skip_intro", CONTROL_ID(IDC_SKIPINTRO)},
        {"options.ini", "easy_mode", CONTROL_ID(IDC_EASY)},
        {"options.ini", "sound_volume", CONTROL_ID(IDC_SOUNDVOL)},
        {"options.ini", "voice_volume", CONTROL_ID(IDC_VOICEVOL)},
        {"options.ini", "music_volume", CONTROL_ID(IDC_MUSICVOL)},
        {"options.ini", "scroll_speed", CONTROL_ID(IDC_SCROLL)},
        {"options.ini", "battle_opponent1", CONTROL_ID(IDC_OPPONENT1)},
        {"options.ini", "battle_opponent2", CONTROL_ID(IDC_OPPONENT2)},
        {"options.ini", "battle_opponent3", CONTROL_ID(IDC_OPPONENT3)},
        {"options.ini", "battle_max_gruntz", CONTROL_ID(IDC_MAXGRUNTZ)},
        {"options.ini", "menu_key", CONTROL_ID(IDC_MENUKEY)},
    };
    return keys;
}

std::wstring check_switches(const SwitchValues& values) {
    for (const LauncherSwitch& s : launcher_switches()) {
        const auto it = values.find(s.name);
        std::wstring unused;
        if (it == values.end() || it->second.empty() || argument_value(s, it->second, unused)) continue;
        const std::string name = s.name;
        return L"The value for -" + std::wstring(name.begin(), name.end()) + L" is not valid: " + it->second;
    }
    return L"";
}

std::wstring engine_arguments(std::wstring data_dir, const SwitchValues& values, const DisplaySettings* display,
                              const GameOptions* options) {
    // Backslash vor dem Anführungszeichen würde es maskieren.
    if (!data_dir.empty() && data_dir.back() == L'\\') data_dir += L'.';
    std::wstring line = L"-data \"" + data_dir + L"\"";
    if (display) {
        line += L" -mode " + std::wstring(display->mode.begin(), display->mode.end());
        line += display->integer_scale ? L" -integer 1" : L" -integer 0";
        line += display->blur_borders ? L" -borders blur" : L" -borders black";
    }
    if (options) line += options->skip_intro ? L" -skipintro" : L" -intro";
    // Der Autopilot braucht ein Level oder eine Aufnahme, sonst bricht die Engine ab.
    const auto filled = [&](const char* name) {
        const auto it = values.find(name);
        return it != values.end() && !it->second.empty();
    };
    for (const LauncherSwitch& s : launcher_switches()) {
        if (s.kind == SwitchKind::Folder || s.kind == SwitchKind::Setting || !filled(s.name)) continue;
        if (std::string(s.name) == "solve" && !filled("level") && !filled("replay")) continue;
        std::wstring value;
        if (!argument_value(s, values.at(s.name), value)) continue;
        if (s.kind == SwitchKind::Factor && value.empty()) continue;
        const std::string name = s.name;
        line += L" -" + std::wstring(name.begin(), name.end()) + value;
    }
    return line;
}

}  // namespace gruntz
