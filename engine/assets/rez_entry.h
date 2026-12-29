#pragma once
#include <cstdint>
#include <string>

namespace gruntz {

// Eine Datei in einem REZ-Archiv.
struct RezEntry {
    std::string path;  // normalisiert: Großbuchstaben, '/' als Trenner, mit Endung ("AREA1/WORLDZ/LEVEL1.WWD")
    std::string name;  // nur Dateiname mit Endung ("LEVEL1.WWD")
    uint32_t offset = 0;
    uint32_t size = 0;
    uint32_t id = 0;  // Nummer im Verzeichniseintrag (bei Kacheln gleich dem Dateinamen, sonst 10000000 + n)
};

// Normalisiert einen Archivpfad: Großbuchstaben, '/' als Trenner, ohne führenden oder doppelten Trenner.
std::string normalize_rez_path(const std::string& path);

}  // namespace gruntz
