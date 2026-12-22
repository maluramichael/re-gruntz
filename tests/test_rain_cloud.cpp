// The rain cloud as the player sees and hears it, on level 28: move sound and flash (card 5871).
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "flow/level_play.h"
#include "flow/session.h"
#include "gfx/surface.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {
// Counts the starts of the move sound.
struct CloudSink : SoundSink {
    int moves = 0;
    Handle play(const std::string& path, float, float, bool) override {
        moves += path.rfind("AREA7/SOUNDZ/CLOUDHAZARDMOVE", 0) == 0;
        return 1;
    }
    void stop(Handle) override {}
    void set_volume(Handle, float) override {}
    void stop_all() override {}
    void music(const std::string&, const std::string&) override {}
};
}  // namespace

// Sound | Rain clouds: a cloud in view asks for CLOUDHAZARDMOVE every 5 s (RAINCLOUD.ANI), the sound itself starts at
// most every 10 s, however many clouds are there (card 5871, Gruntz.exe FUN_004dc090). Out of view: silence. On the
// screen the flash after a hit brightens the ground that the cloud darkens otherwise.
GRUNTZ_TEST_DATA(feature_cloud_move_sound_and_flash) {
    const GameData data(game_dir);
    CloudSink sink;
    LevelPlay lp(data, find_level_path(data, "28"), 640, 480, &sink);
    std::vector<int> starts;
    const auto run = [&](int ms) {
        starts.clear();
        for (int t = 0; t < ms; t += 20) {
            const int before = sink.moves;
            lp.update(20, LevelInput());
            if (sink.moves != before) starts.push_back(t);
        }
    };
    lp.set_camera(25 * 32, 5 * 32);  // no cloud near
    run(12000);
    check(starts.empty(), "no cloud in view: silent (" + num(starts.size()) + ")");
    lp.set_camera(0, 22 * 32);  // three clouds between (2,28) and (8,37)
    run(35000);
    bool apart = starts.size() >= 3;
    for (size_t i = 1; i < starts.size(); ++i) apart = apart && starts[i] - starts[i - 1] == 10000;
    check(apart, "three clouds in view: one sound every 10 s (" + num(starts.size()) + " in 35 s)");

    LevelView& view = lp.view();
    const auto brightness = [&](const char* color) {
        view.add_item(1 << 30, "AREA7/IMAGEZ/RAINCLOUD", 320, 26 * 32, "AREA7/ANIZ/RAINCLOUD.ANI", "darken", 1);
        view.set_item_look(1 << 30, "AREA7/IMAGEZ/RAINCLOUD", "AREA7/ANIZ/RAINCLOUD.ANI", color);
        Surface s(640, 480);
        lp.draw(s);
        view.remove_item(1 << 30);
        long long sum = 0;
        for (int y = 118; y < 138; ++y)
            for (int x = 310; x < 330; ++x) sum += (s.pixels()[size_t(y) * 640 + size_t(x)] >> 8) & 0xff;
        return sum / 400;
    };
    const long long dark = brightness("darken"), bright = brightness("brighten");
    check(bright > dark + 40, "flash is brighter than the shadow (green " + num(dark) + " to " + num(bright) + ")");
}
