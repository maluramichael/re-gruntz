#pragma once
#include <map>
#include <memory>
#include <string>

#include "gfx/surface.h"

namespace gruntz {

class GameData;

// Lädt PID-Bilder aus den Spieldaten einmalig und hält sie als fertige Sprites.
class SpriteCache {
public:
    explicit SpriteCache(const GameData& data) : data_(data) {}

    // Bild über den vollen Archivpfad mit Endung. nullptr, wenn es fehlt oder nicht lesbar ist.
    const Sprite* image(const std::string& pid_path);

    // Bild aus einem Bildersatz-Verzeichnis: FRAMEnnn.PID mit nnn = index (3 Stellen), sonst das
    // erste Bild im Verzeichnis. Liegt kein Verzeichnis vor, wird set_path + ".PID" versucht
    // (einzelne Bilder wie GAME/IMAGEZ/EXIT).
    const Sprite* frame(const std::string& set_path, int index);

    size_t size() const { return sprites_.size(); }
    size_t failures() const { return failures_; }

private:
    const GameData& data_;
    std::map<std::string, std::unique_ptr<Sprite>> sprites_;  // nullptr = fehlt
    size_t failures_ = 0;
};

}  // namespace gruntz
