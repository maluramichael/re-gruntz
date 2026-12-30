#pragma once
// Anzeige-Einstellungen in gruntz.ini neben der Exe, gemeinsam für gruntz.exe (app/options.cpp, Alt+Enter speichert)
// und den Launcher (launcher/gruntz.cpp). Zeilen "schlüssel = wert", Kommentar mit # oder ;, unbekannte Schlüssel
// und Werte werden übergangen und bleiben beim Schreiben stehen (Schreibweise wie sacred.ini in re-sacredgold):
//   window = windowed|borderless|fullscreen, fullscreen = borderless|exclusive, integer_scale = 0|1, borders =
//   blur|black
// Den Hintergrundmodus (ini weder lesen noch schreiben) prüfen die Aufrufer.
#include <string>

namespace gruntz {

struct DisplaySettings {
    std::string mode = "window";                 // window|borderless|fullscreen (wie -mode)
    std::string fullscreen_mode = "borderless";  // Ziel von Alt+Enter: borderless oder fullscreen
    bool integer_scale = true;
    bool blur_borders = true;
};

// Liest, was in der Datei steht, über die Vorgaben in s. Fehlt die Datei, bleibt s unverändert.
void read_display_ini(const std::string& path, DisplaySettings& s);
// Schreibt alle vier Werte, der Rest der Datei bleibt. false, wenn die Datei nicht schreibbar ist.
bool write_display_ini(const std::string& path, const DisplaySettings& s);

}  // namespace gruntz
