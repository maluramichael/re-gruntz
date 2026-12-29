#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/file.h"

namespace gruntz {

// Eine Datei in einem REZ-Archiv.
struct RezEntry {
    std::string path;  // normalisiert: Großbuchstaben, '/' als Trenner, mit Endung ("AREA1/WORLDZ/LEVEL1.WWD")
    std::string name;  // nur Dateiname mit Endung ("LEVEL1.WWD")
    uint32_t offset = 0;
    uint32_t size = 0;
    uint32_t id = 0;  // Nummer im Verzeichniseintrag (bei Kacheln gleich dem Dateinamen, sonst 10000000 + n)
};

// REZ-Archiv der Monolith-Engine WAP32 ("RezMgr Version 1", GRUNTZ.REZ, GRUNTZ.VRZ, GRUNTZ.ZZZ).
// Aufbau (belegt an allen drei Dateien, Herkunft: OpenClaw libwap/RezArchiveFile.cpp und
// Dizgruntled client/src/rez/RezFile.ts, beide nur gelesen):
//   0x00  127 Byte Kopftext, 0x7f u32 Version (1), 0x83 u32 Offset und 0x87 u32 Größe des Wurzelverzeichnisses.
//   Verzeichnisinhalt: Einträge hintereinander, je u32 ist_ordner, u32 offset, u32 größe, u32 zeitstempel,
//     Ordner: Name bis Nullbyte (offset/größe zeigen auf dessen Inhalt);
//     Datei:  u32 id, u32 Endung (Zeichen rückwärts, "DIP\0" = PID), u32 0, Name bis Nullbyte, 1 Nullbyte.
class RezArchive {
public:
    explicit RezArchive(const std::string& path);

    // Pfad ohne Rücksicht auf Groß-/Kleinschreibung, '/' oder '\\'. nullptr, wenn es die Datei nicht gibt.
    const RezEntry* find(const std::string& path) const;
    bool has_directory(const std::string& path) const;
    // Dateien direkt in einem Verzeichnis, nach Namen sortiert (leer, wenn es das Verzeichnis nicht gibt).
    std::vector<const RezEntry*> list(const std::string& directory) const;
    // Unterverzeichnisse direkt in einem Verzeichnis (nur Namen).
    std::vector<std::string> subdirectories(const std::string& directory) const;

    ByteView data(const RezEntry& e) const;
    const std::vector<RezEntry>& entries() const { return entries_; }
    const std::string& file_path() const { return file_.path(); }

private:
    void read_directory(uint32_t offset, uint32_t size, const std::string& prefix, int depth);

    MappedFile file_;
    uint64_t directory_bytes_ = 0;  // read so far, all folders together
    std::vector<RezEntry> entries_;
    std::map<std::string, size_t> by_path_;
    std::map<std::string, std::vector<size_t>> files_in_dir_;
    std::map<std::string, std::vector<std::string>> dirs_in_dir_;
};

// Normalisiert einen Archivpfad: Großbuchstaben, '/' als Trenner, ohne führenden oder doppelten Trenner.
std::string normalize_rez_path(const std::string& path);

// Die Spieldaten einer Installation: GRUNTZ.REZ, darüber GRUNTZ.ZZZ (Patch 1.01, ersetzt einzelne Level)
// und daneben GRUNTZ.VRZ (Sprachausgabe unter VOICES/).
class GameData {
public:
    explicit GameData(const std::string& game_dir);

    // Sucht zuerst im Patch, dann in REZ, dann in VRZ.
    const RezEntry* find(const std::string& path) const;
    ByteView data(const RezEntry& e) const;
    // Wie find, wirft mit Pfad, wenn die Datei fehlt.
    ByteView load(const std::string& path) const;
    std::vector<const RezEntry*> list(const std::string& directory) const;
    bool has_directory(const std::string& path) const;

    // Folder of the game files, for those outside of the archives (fonts, films, the original program).
    std::string folder() const;
    const RezArchive& rez() const { return *rez_; }
    const RezArchive* patch() const { return patch_.get(); }
    const RezArchive* voices() const { return voices_.get(); }

private:
    const RezArchive* owner(const RezEntry& e) const;

    std::unique_ptr<RezArchive> rez_;
    std::unique_ptr<RezArchive> patch_;
    std::unique_ptr<RezArchive> voices_;
};

}  // namespace gruntz
