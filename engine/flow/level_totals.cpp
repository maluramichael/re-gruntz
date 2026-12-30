#include "flow/level_totals.h"

#include "game/items.h"

namespace gruntz {

LevelTotals count_level_totals(const WwdLevel& level) {
    LevelTotals t;
    for (const WwdObject& o : level.main_plane().objects) {
        std::string item;
        if (o.logic == "InGameIcon")
            item = pickup_item_from_image(o.image_set);
        else if (o.logic == "CoveredPowerup" || o.logic == "GiantRock")
            item = pickup_item(o.powerup);
        else
            continue;
        if (item == "MEGAPHONEZ") item = pickup_item(o.points);
        const ItemType type = item_type(item);
        if (item == "COIN")
            ++t.coins;
        else if (item.size() == 7 && item.compare(0, 6, "SECRET") == 0)
            ++t.letters;
        else if (type == ItemType::Tool && !is_warpstone(item))
            ++t.tools;
        else if (type == ItemType::Toy)
            ++t.toys;
        else if (type == ItemType::Powerup)
            ++t.powerups;
    }
    return t;
}

}  // namespace gruntz
