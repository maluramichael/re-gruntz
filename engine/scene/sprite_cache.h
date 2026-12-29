#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "anim/frame_timing.h"
#include "core/bytes.h"
#include "gfx/surface.h"

namespace gruntz {

class GameData;
class TeamColorMap;

// Eine abspielbare Bildfolge: je Bild das Sprite (nullptr = Bildnummer 0 oder Datei fehlt) und die Dauer.
struct SpriteClip {
    std::vector<const Sprite*> sprites;
    std::vector<FrameTiming> timing;
    size_t missing = 0;  // Bildnummern != 0 ohne lesbare Datei

    // Bild zur Zeit time_ms seit Beginn, nullptr wenn das Bild nichts zeigt.
    const Sprite* at(int32_t time_ms, PlayMode mode) const;
    // Erstes vorhandenes Bild (für Sortierung und Sichtbarkeit), nullptr wenn keines.
    const Sprite* first() const;
    bool complete() const { return missing == 0 && first() != nullptr; }
};

// Lädt PID-Bilder aus den Spieldaten einmalig und hält sie als fertige Sprites, je Teamfarbe getrennt.
class SpriteCache {
public:
    explicit SpriteCache(const GameData& data);
    ~SpriteCache();
    SpriteCache(const SpriteCache&) = delete;
    SpriteCache& operator=(const SpriteCache&) = delete;

    // Bild über den vollen Archivpfad mit Endung. nullptr, wenn es fehlt oder nicht lesbar ist.
    // color: Teamfarbe (GRUNTZ/PALETTEZ/<color>TOOL), leer = Farben des Bilds. "#RRGGBB": Lichtbild in dieser Farbe
    // (Sprite::from_light). "brighten": Scheinwerfer (Sprite::from_brighten),
    // "darken": Regenwolke (Sprite::from_darken). Angehängtes "@NN" (auch allein):
    // Deckkraft NN Prozent, z. B. "@50".
    const Sprite* image(const std::string& pid_path, const std::string& color = std::string());

    // Bild aus einem Bildersatz-Verzeichnis: FRAMEnnn.PID mit nnn = index (3 Stellen), sonst das
    // erste Bild im Verzeichnis. Liegt kein Verzeichnis vor, wird set_path + ".PID" versucht
    // (einzelne Bilder wie GAME/IMAGEZ/EXIT).
    const Sprite* frame(const std::string& set_path, int index, const std::string& color = std::string());

    // Bildfolge: mit ani_path (Archivpfad mit .ANI) die Bilder FRAMEnnn aus images_dir in der Abfolge der ANI
    // (Bildnummer nnn ohne Versatz, belegt an allen Grunt-ANIs); ohne ani_path alle PIDs des Ordners nach Namen,
    // je 100 ms (Dizgruntled rez/getAnimationRez.ts). nullptr, wenn die ANI fehlt oder unlesbar ist oder der Ordner
    // kein Bild hat.
    const SpriteClip* clip(const std::string& images_dir, const std::string& ani_path,
                           const std::string& color = std::string());

    const GameData& data() const { return data_; }
    size_t size() const { return sprites_.size(); }
    size_t failures() const { return failures_; }

private:
    const TeamColorMap* color_map(const std::string& color);
    // The bytes of a picture file as image() returns it.
    Sprite decode(ByteView bytes, const std::string& path, const std::string& color);
    Sprite tinted(ByteView pid, const std::string& tint);
    Sprite from_mod(ByteView png, const std::string& path) const;

    const GameData& data_;
    std::map<std::string, std::unique_ptr<Sprite>> sprites_;  // Schlüssel Pfad#Farbe, nullptr = fehlt
    std::map<std::string, std::unique_ptr<SpriteClip>> clips_;
    std::map<std::string, std::unique_ptr<TeamColorMap>> colors_;  // nullptr = Farbe unbekannt
    size_t failures_ = 0;
};

}  // namespace gruntz
