#pragma once
// Logik von re-gruntz-launcher.exe ohne Dialog, auch in gruntz_test.exe (tests/test_launcher.cpp): welcher Schalter
// der Engine (app/options.cpp) und welcher ini-Schlüssel an welchem Bedienelement hängt (HANDBUCH.md Abschnitt 11:
// jeder hat eines), und wie daraus die Kommandozeile wird. Nach re-nfsu launcher/launcher_logic.
#include <map>
#include <string>
#include <vector>

#include "core/display_ini.h"
#include "core/game_options.h"

namespace gruntz {

enum class SwitchKind {
    Folder,   // -data: Feld mit dem Spielordner
    Setting,  // steht sonst in gruntz.ini bzw. options.ini; als Schalter nur mit dem Haken im Reiter Developer
    Flag,     // Haken
    Text,     // Feld, Wert wird in Anführungszeichen übergeben
    Factor,   // ganze Zahl, "4" oder "4x"; 1 ist die Vorgabe der Engine und bleibt weg
    Seconds,  // Sekunden, auch mit Komma
    Size,     // BxH
    Pair,     // zwei ganze Zahlen
    Port,     // TCP-Port 1 bis 65535
};

struct LauncherSwitch {
    const char* name;  // ohne "-"
    SwitchKind kind;
    int control;               // ID aus launcher_resource.h
    const char* control_name;  // deren Name, der Test sucht ihn in launcher.rc
};
// In der Reihenfolge, in der die Schalter auf der Kommandozeile stehen.
const std::vector<LauncherSwitch>& launcher_switches();

struct LauncherIniKey {
    const char* file;
    const char* key;
    int control;
    const char* control_name;
};
const std::vector<LauncherIniKey>& launcher_ini_keys();

// Zahlenwerte der options.ini als Auswahlliste: Eintrag i steht für den Wert first + i.
struct LauncherOptionList {
    const char* key;
    int control;
    int first, count;
    int& (*value)(GameOptions&);
};
const std::vector<LauncherOptionList>& launcher_option_lists();

// Gefüllte Felder, Schlüssel ist der Schaltername. Haken: Wert beliebig, nicht gesetzte fehlen.
using SwitchValues = std::map<std::string, std::wstring>;

// Leer, wenn alle Werte gehen; sonst die Meldung für die Oberfläche.
std::wstring check_switches(const SwitchValues& values);

// Argumente für gruntz.exe ohne den Programmnamen. Ohne gefüllte Felder nur -data "<ordner>". display und options
// nur, wenn Anzeige und Intro als Schalter mitgehen sollen. Werte, die check_switches ablehnt, bleiben weg.
std::wstring engine_arguments(std::wstring data_dir, const SwitchValues& values,
                              const DisplaySettings* display = nullptr, const GameOptions* options = nullptr);

}  // namespace gruntz
