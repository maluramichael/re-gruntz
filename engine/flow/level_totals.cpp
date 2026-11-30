// Eigene Übersetzungseinheit: game/items.h und audio/sound_table.h definieren beide eine struct VoiceSet und
// lassen sich nicht in dieselbe Datei einbinden (siehe docs/xp-build.md, offene Punkte).
#include "flow/level_totals.h"

#include "game/items.h"

namespace gruntz {

LevelTotals count_level_totals(const WwdLevel& level) {
    LevelTotals t;
    for (const WwdObject& o : level.main_plane().objects) {
        std::string item;
        if (o.logic == "InGameIcon") item = pickup_item_from_image(o.image_set);
        else if (o.logic == "CoveredPowerup") item = pickup_item(o.powerup);
        else continue;
        if (item == "COIN") ++t.coins;
        else if (item.size() == 7 && item.compare(0, 6, "SECRET") == 0) ++t.secrets;
    }
    return t;
}

}  // namespace gruntz
