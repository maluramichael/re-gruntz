#pragma once
// What the editor can put into a level: everything the game knows, with values that work right away. The decoration
// comes from the levels of the same area in the player's own copy, their pictures exist only there.
#include <string>
#include <vector>

#include "assets/world.h"

namespace gruntz {

class GameData;

struct ObjectTemplate {
    std::string label;
    WwdObject object;  // on the tile (0, 0), tiles it names count from there
};
struct TemplateGroup {
    std::string title;
    std::vector<ObjectTemplate> templates;
};

std::vector<TemplateGroup> thing_templates(const GameData& data, const WwdLevel& level);
std::vector<TemplateGroup> grunt_templates();

// A battle map: its names are "Gruntz - Battlez 17".
bool is_battle_level(const WwdLevel& level);

}  // namespace gruntz
