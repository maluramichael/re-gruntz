#pragma once
// The first lines of gruntz.log: what whoever helps a player needs, and before each big step its name, so that the last
// line tells where a start stopped. They name folders of this machine and stay on it.
#include <string>
#include <vector>

#include "assets/rez_archive.h"

namespace gruntz {

// Version, system, game folder and edition.
std::vector<std::string> start_log_lines(const std::string& game_dir);
void log_start(const std::string& game_dir);
void log_step(const char* step);
// The archives of game_dir, as the step "open archives".
GameData open_archives(const std::string& game_dir, const GameOverlay& overlay);

}  // namespace gruntz
