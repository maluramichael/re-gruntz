// re-gruntz-launcher.exe: the launcher of anvil ("Big Box", docs/launcher.md there) with the controls of gruntz.h.
// Play writes what was changed to gruntz.ini, options.ini and launcher.ini beside the program and starts gruntz.exe
// (installed: re-gruntz.exe). Switches for runs without a mouse: -data, -ini, -set <id>=<value>, -save, -play,
// -tab <page or number>, -shot <png>, -quit, -background, -size WxH, -scale N.
#include <windows.h>

#include <cstdlib>

#include "gruntz.h"

#pragma comment(linker,                                                                        \
                "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' " \
                "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

// A window program: no console opens beside the launcher.
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    re::launcher::ui::BoxView view(gruntz::launcher::theme());
    gruntz::launcher::Launcher launcher(gruntz::launcher::info(), view);
    return re::launcher::ui::run(launcher, view, __argc, __argv);
}
