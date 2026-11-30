#pragma once
// Zeichnet Grunts aus GruntPose (Vertrag engine/game/grunt_pose.h): Animation nach Werkzeug, Aktion und Richtung,
// Teamfarbe, Auswahlmarkierung und Lebensbalken. Zuordnung in anim/grunt_anim.h.
#include <map>
#include <string>
#include <vector>

#include "anim/grunt_anim.h"
#include "game/grunt_pose.h"
#include "scene/draw_list.h"

namespace gruntz {

class SpriteCache;
struct SpriteClip;

class GruntRenderer {
public:
    explicit GruntRenderer(SpriteCache& sprites) : sprites_(sprites) {}

    struct Resolved {
        const SpriteClip* clip = nullptr;  // nullptr: nichts gefunden (wird nicht gezeichnet)
        PlayMode mode = PlayMode::Loop;
        std::string ani;                   // gewählte ANI (zum Prüfen und Protokollieren)
        bool fallback = false;             // nicht der erste Kandidat
    };

    // Erster Kandidat mit vorhandener ANI und vollständigen Bildern, je Pose-Art einmal gesucht.
    const Resolved& resolve(const GruntPose& pose);

    // Aktuelles Bild des Grunts (nach pose.action_time_ms), nullptr wenn keines.
    const Sprite* sprite(const GruntPose& pose);

    // Hängt Auswahlmarkierung (Boden), Grunt (nach y sortiert) und Lebensbalken (darüber) an.
    // time_ms: Levelzeit für die Auswahlmarkierung. seq zählt die Einfügereihenfolge weiter.
    void collect(const GruntPose& pose, int32_t time_ms, std::vector<DrawItem>& out, int& seq);

    size_t fallbacks() const { return fallbacks_; }

private:
    SpriteCache& sprites_;
    std::map<std::string, Resolved> resolved_;
    size_t fallbacks_ = 0;
};

}  // namespace gruntz
