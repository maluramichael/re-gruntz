#pragma once
#include <string>

#include "re/ini.h"

namespace gruntz {

// gruntz.ini and the options.ini of old versions: of two equal keys the last one counts, as in every version so far.
constexpr re::IniRules ini_rules() {
    re::IniRules rules;
    rules.last_wins = true;
    return rules;
}

// gruntz.ini before a change of some keys: what is in path, or in seed while path does not exist yet
// (core/player_files.h), or new_file ("\n" line ends) if there is neither. false: there is a file, but it cannot be
// read; saving now would lose what it holds.
bool open_for_change(re::IniFile& ini, const std::string& path, const std::string& seed, const char* new_file);

}  // namespace gruntz
