#pragma once
// Hintergrundmodus für Testläufe, während jemand am Rechner arbeitet oder spielt.
// Vorlage: re-playbook/templates/engine/background.h (aus re-sacredgold engine/core/background.h, HANDBUCH.md
// Abschnitt 18).
//
// Ein: Umgebungsvariable GRUNTZ_BACKGROUND=1 (jeder Wert außer leer und "0") oder Option -background; gruntz.exe
// setzt die Variable dann selbst (set_background_mode), damit Kindprozesse sie erben. -shot, -quit und -script
// setzen sie auch.
//
// Wirkung: Fenster ohne Aktivierung hinter allen anderen (platform/window.cpp), kein Vollbild, Alt+Enter
// wirkungslos, Maus nie einfangen, kein Ton (app/main.cpp), keine MessageBox, gruntz.ini weder lesen noch schreiben.
#include <cstdlib>
#include <cstring>

namespace gruntz {

inline bool background_mode() {
    const char* v = std::getenv("GRUNTZ_BACKGROUND");
    return v && *v && std::strcmp(v, "0") != 0;
}

// Für diesen Prozess und seine Kinder einschalten.
inline void set_background_mode() {
#ifdef _WIN32
    _putenv_s("GRUNTZ_BACKGROUND", "1");
#else
    setenv("GRUNTZ_BACKGROUND", "1", 1);
#endif
}

}  // namespace gruntz
