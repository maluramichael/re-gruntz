#pragma once
// Recognises the player's Gruntz installation, for the setup (docs/installer.md) and for the launcher on every system
// (docs/launcher.md). Tests: tests/test_game_check.cpp. After re-sacredgold setup/game_check.h.
#include <string>
#include <vector>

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

// SHA-256 of a file in lower case hex, empty if it cannot be read. Windows: CryptoAPI with PROV_RSA_AES, from XP SP3
// on; elsewhere sha256.h.
std::string sha256_file(const std::wstring& path);

// Filme (Karte 3265): erste vorhandene <Ort>\MOVIEZ\GRUNTZ.FEC, sonst GRUNTZLO.FEC. Orte: zuerst roots (z. B. der
// Spielordner oder ein Ordner von /movies), dann jedes CD-Laufwerk (die Filme liegen nur auf der CD, die Exe sucht sie
// dort unter "%c:\MOVIEZ\"). Leer, wenn nichts gefunden wird.
std::wstring find_movie_source(const std::vector<std::wstring>& roots, bool search_cd_drives = true);

}  // namespace gruntz::setup
