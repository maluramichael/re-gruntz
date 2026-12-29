#pragma once
#include <vector>

namespace gruntz {

class LevelPlay;
class Surface;
struct GameEvent;

// Looks on while a level is played and may give commands: the mods (scripting/level_mods.h). The level calls it only
// between two steps of the game, never while a saved game is played back and never in a network game.
class LevelHook {
public:
    LevelHook() = default;
    LevelHook(const LevelHook&) = delete;
    LevelHook& operator=(const LevelHook&) = delete;
    LevelHook(LevelHook&&) = delete;
    LevelHook& operator=(LevelHook&&) = delete;
    virtual ~LevelHook() = default;

    // Before the first step. resumed: from a saved game, or again after going back to a checkpoint.
    virtual void level_started(LevelPlay& level, bool resumed) = 0;
    // The level goes away, won, lost or left.
    virtual void level_left(LevelPlay& level) = 0;
    // After every step: what happened in it, and the keys pressed for it (flow/keys.h).
    virtual void step(LevelPlay& level, const std::vector<GameEvent>& events, const std::vector<int>& keys) = 0;
    // Over the play field, below boxes, side bar and pointer.
    virtual void draw(const LevelPlay& level, Surface& target) = 0;
};

}  // namespace gruntz
