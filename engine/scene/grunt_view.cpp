#include "scene/grunt_view.h"

#include <cstdio>

#include "core/log.h"
#include "game/items.h"
#include "scene/sprite_cache.h"

namespace gruntz {

const GruntRenderer::Resolved& GruntRenderer::resolve(const GruntPose& pose) {
    const std::string key = grunt_tool_name(pose.tool) + "|" + std::to_string(int(pose.action)) + "|" +
                            std::to_string(pose.variant) + "|" + facing_name(pose.facing) + "|" + pose.death_kind +
                            "|" + pose.entrance_kind + "|" + pose.color;
    auto it = resolved_.find(key);
    if (it != resolved_.end()) return it->second;

    Resolved r;
    const std::vector<GruntAnimRef> candidates = grunt_animation_candidates(pose);
    for (size_t i = 0; i < candidates.size(); ++i) {
        const SpriteClip* clip = sprites_.clip(candidates[i].images, candidates[i].ani, pose.color);
        if (!clip || !clip->complete()) continue;
        r.clip = clip;
        r.mode = candidates[i].mode;
        r.ani = candidates[i].ani;
        r.fallback = i != 0;
        break;
    }
    if (r.fallback) ++fallbacks_;
    if (!r.clip) log_line("Grunt ohne Animation: %s", key.c_str());
    return resolved_.emplace(key, r).first->second;
}

const Sprite* GruntRenderer::sprite(const GruntPose& pose) {
    // Spielhilfe "Invisibility": für Spieler kaum zu sehen. 20 % Deckkraft nach Dizgruntled views/GruntView.ts.
    GruntPose faint;
    if (pose.ghost) {
        faint = pose;
        faint.color += "@20";
    }
    const GruntPose& drawn = pose.ghost ? faint : pose;
    const Resolved& r = resolve(drawn);
    return r.clip ? r.clip->at(drawn.action_time_ms, r.mode) : nullptr;
}

void GruntRenderer::collect(const GruntPose& pose, int32_t time_ms, std::vector<DrawItem>& out, int& seq) {
    const bool alive = pose.action != GruntAction::Death && pose.action != GruntAction::Exit;
    // Auswahlmarkierung unter dem Grunt, Boden-Reihenfolge 100 (Dizgruntled GruntView.ts drawSelect, zIndex 100).
    if (pose.selected && alive) {
        if (const SpriteClip* sel = sprites_.clip(grunt_selection_images(), grunt_selection_ani()))
            if (const Sprite* s = sel->at(time_ms, PlayMode::Loop))
                out.push_back({s, pose.x, pose.y, false, DrawLayer::Floor, floor_order::kSelection, pose.y, seq++});
    }
    if (const Sprite* s = pose.blink_off ? nullptr : sprite(pose))
        out.push_back({s, pose.x, pose.y, false, DrawLayer::Sorted, 0, sprite_bottom(*s, pose.y), seq++});
    // Lebensbalken bei Auswahl oder Schaden (Dizgruntled GruntView.ts update/drawHealth).
    if (alive && pose.health > 0 && (pose.selected || pose.health < kGruntMaxHealth)) {
        if (const Sprite* s = sprites_.image(grunt_health_image(pose.health)))
            out.push_back({s, pose.x, pose.y + kGruntHealthOffsetY, false, DrawLayer::Overlay, 0, pose.y, seq++});
    }
    // Ausdauerbalken, solange das Werkzeug nachlädt (Dizgruntled GruntView.ts drawStamina). Ohne ihn sieht man nicht,
    // warum ein Klick in dieser Zeit nichts tut (Karte 3381).
    if (alive && pose.stamina < 20) {
        if (const Sprite* s = sprites_.image(grunt_stamina_image(pose.stamina)))
            out.push_back({s, pose.x, pose.y + kGruntStaminaOffsetY, false, DrawLayer::Overlay, 0, pose.y, seq++});
    }
    // Spielhilfe "Toy Bar" (beim Spielen) und "Wingz Bar" (beim Fliegen).
    auto bar = [&](const std::string& image, int dy) {
        if (const Sprite* s = sprites_.image(image))
            out.push_back({s, pose.x, pose.y + dy, false, DrawLayer::Overlay, 0, pose.y, seq++});
    };
    if (alive && pose.toy_time >= 0) bar(grunt_toy_time_image(pose.toy_time), kGruntToyTimeOffsetY);
    if (alive && pose.flight >= 0) bar(grunt_flight_image(pose.flight), kGruntFlightOffsetY);
    // Getragenes Spielzeug (Karte 3266, Projektinhaber 06.12.2026: aufgehobener Ball war nicht zu sehen).
    if (pose.action != GruntAction::Death && !pose.held_toy.empty()) {
        const int toy_y = pose.toy_time >= 0 || pose.flight >= 0 ? kGruntToyRaisedOffsetY : kGruntToyOffsetY;
        char path[96];
        std::snprintf(path, sizeof(path), "GAME/IMAGEZ/STATUSBAR/TABZ/STATZTAB/SMALLICONZ/FRAME%03d.PID",
                      int(pickup_index(pose.held_toy)));
        if (const Sprite* s = sprites_.image(path))
            out.push_back({s, pose.x, pose.y + toy_y, false, DrawLayer::Overlay, 0, pose.y, seq++});
    }
}

}  // namespace gruntz
