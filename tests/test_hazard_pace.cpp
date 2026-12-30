// Pace of the hazards that move by themselves, measured in the original.
#include <string>

#include "check.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

// Card 7640: rolling balls and kitchen slime take speed ms per tile, measured in the original
// (docs/original-vergleich.md, "Timing of three hazards"). Both roll east from (3,3).
GRUNTZ_TEST_DATA(feature_hazard_time_per_tile) {
    for (const char* logic : {"RollingBall", "KitchenSlime"}) {
        for (const int speed : {300, 500}) {
            Mini m(game_dir, 16, 10);
            WwdObject& o = m.add(logic, 3, 3);
            o.image_set = "LEVEL_ROLLINGBALL_EAST";
            o.speed = speed;
            o.speed_x = 12;  // far corner of the slime's rectangle
            o.speed_y = 6;
            m.start();
            int32_t x = 0;
            const long long at = m.run_until(uint32_t(6 * speed), [&] {
                for (const ObjectChange& c : m.game.take_object_changes())
                    if (c.kind == ObjectChange::Kind::Moved) x = c.x;
                return x >= tile_center(7);
            });
            check(x == tile_center(7) && at == 4 * speed,
                  std::string(logic) + " speed " + num(speed) + ": four tiles in " + num(at) + " ms");
        }
    }
}
