#include "scripting/mod_drawing.h"

#include <algorithm>

#include "flow/level_play.h"
#include "frontend/font.h"
#include "gfx/surface.h"

namespace gruntz::scripting {
namespace {

// Above the head: the health bar of the game sits right on it.
constexpr int kTextOverGrunt = 54, kBarOverGrunt = 38;
constexpr int kBarWidth = 24, kBarHeight = 4;

void draw_bar(Surface& target, int x, int y, const ModDrawing& d) {
    const int filled = d.h > 0 ? int(int64_t(kBarWidth) * std::max(0, std::min(d.w, d.h)) / d.h) : 0;
    target.fill_rect(x - 1, y - 1, kBarWidth + 2, kBarHeight + 2, rgb(0, 0, 0));
    target.fill_rect(x, y, filled, kBarHeight, d.color);
}

void draw_at_grunt(const ModDrawing& d, const LevelPlay& level, const BitmapFont* font, Surface& target) {
    const std::vector<GruntPose>& poses = level.poses();
    const auto grunt =
        std::find_if(poses.begin(), poses.end(), [&d](const GruntPose& pose) { return pose.id == d.grunt_id; });
    if (grunt == poses.end()) return;
    const int x = grunt->x - level.cam_x() + level.play_x(), y = grunt->y - level.cam_y();
    if (d.kind == ModDrawing::Kind::GruntBar)
        draw_bar(target, x - kBarWidth / 2, y - kBarOverGrunt, d);
    else if (font)
        font->draw_centered(target, x, y - kTextOverGrunt, d.text, d.color, 1);
}

}  // namespace

void draw_mod_drawings(const std::vector<ModDrawing>& drawings, const LevelPlay& level, const BitmapFont* font,
                       Surface& target) {
    for (const ModDrawing& d : drawings) {
        if (d.kind == ModDrawing::Kind::Rect)
            target.fill_rect(level.play_x() + d.x, d.y, d.w, d.h, d.color);
        else if (d.kind != ModDrawing::Kind::Text)
            draw_at_grunt(d, level, font, target);
        else if (font)
            font->draw_shadowed(target, level.play_x() + d.x, d.y, d.text, d.color, 1);
    }
}

}  // namespace gruntz::scripting
