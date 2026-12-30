#pragma once
#include "re/ini.h"

namespace gruntz {

// gruntz.ini and options.ini: of two equal keys the last one counts, as in every version so far.
constexpr re::IniRules ini_rules() {
    re::IniRules rules;
    rules.last_wins = true;
    return rules;
}

}  // namespace gruntz
