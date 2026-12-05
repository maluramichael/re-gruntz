#pragma once
// Erkennt die Gruntz-Installation des Spielers für re-gruntz-setup.exe (docs/installer.md). Nur Windows-API
// (CryptoAPI), damit Setup und gruntz_test dieselbe Prüfung benutzen (tests/test_setup.cpp).
// Nach re-sacredgold setup/game_check.h.
#include <string>

namespace gruntz::setup {

enum class FolderState {
    Missing,  // keine Spieldaten im Ordner (GRUNTZ.REZ oder GRUNTZ.VRZ fehlt)
    Known,    // Spieldaten da, Fassung bekannt (Hashes in game_check.cpp)
    Unknown,  // Spieldaten da, Fassung unbekannt: Setup warnt, installiert nur auf Nachfrage
};

struct FolderCheck {
    FolderState state = FolderState::Missing;
    std::wstring version;    // z. B. "1.01", leer wenn unbekannt
    std::wstring missing;    // bei Missing: erste fehlende Datei
    std::string exe_sha256;  // SHA256 von Gruntz.exe (klein, hex), leer wenn die Datei fehlt
    std::string rez_sha256;  // SHA256 von GRUNTZ.REZ
};

FolderCheck check_game_dir(const std::wstring& dir);

// SHA256 einer Datei als Hex (klein), leer bei Lesefehler. CryptoAPI mit PROV_RSA_AES, ab XP SP3.
std::string sha256_file(const std::wstring& path);

}  // namespace gruntz::setup
