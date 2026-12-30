#pragma once
// The dialog after a defeat, in the middle of the playfield: "Mission Failed!", the reason and the choices. Layout,
// keys and what a choice does are those of the original (Gruntz.exe 1.01, 0x0050a470, 0x004fea40, 0x004cbcf0), see
// docs/module-flow.md, "After a defeat".
#include <string>
#include <vector>

#include "flow/pointer.h"
#include "game/game.h"

namespace gruntz {

class SpriteCache;
class Surface;

class LostDialog {
public:
    enum class Choice { None, Replay, Quit, Statz };
    // The playfield in screen pixels, it starts at the top edge.
    struct Area {
        int x = 0, w = 0, h = 0;
    };

    void open(LostReason reason, bool battle, const PointerInput& p);
    void close() { reason_ = LostReason::None; }
    bool is_open() const { return reason_ != LostReason::None; }
    // keys: codes of flow/keys.h pressed in this frame.
    Choice input(const PointerInput& p, const std::vector<int>& keys, const Area& area);
    // Middle of "REPLAY", "QUIT" or "STATZ" for scripts and tests, false if that button is not there.
    bool button_center(const std::string& name, const Area& area, int& x, int& y) const;
    void draw(Surface& target, SpriteCache& sprites, const Area& area) const;

private:
    LostReason reason_ = LostReason::None;
    bool battle_ = false;
    bool was_left_ = false;
    PointerInput pointer_;
};

}  // namespace gruntz
