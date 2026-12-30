#include "core/system_name.h"

#include <windows.h>

namespace gruntz {

std::string system_name() {
    std::string name = "Windows";
    // GetVersionEx answers 6.2 to a program without a manifest for Windows 10, RtlGetVersion tells the truth.
    using GetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
    const auto get_version =
        reinterpret_cast<GetVersionFn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
    OSVERSIONINFOW v = {};
    v.dwOSVersionInfoSize = sizeof(v);
    if (get_version && get_version(&v) == 0)
        name += " " + std::to_string(v.dwMajorVersion) + "." + std::to_string(v.dwMinorVersion) + "." +
                std::to_string(v.dwBuildNumber);
    // Not on XP before SP2, so it is looked up.
    using IsWow64Fn = BOOL(WINAPI*)(HANDLE, BOOL*);
    const auto is_wow64 =
        reinterpret_cast<IsWow64Fn>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process"));
    BOOL wow64 = FALSE;
    const bool on_64_bit = is_wow64 && is_wow64(GetCurrentProcess(), &wow64) && wow64;
    return name + (on_64_bit ? ", x86 program on 64 bit Windows" : ", x86 program on 32 bit Windows");
}

}  // namespace gruntz
