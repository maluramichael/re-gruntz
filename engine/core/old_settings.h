#pragma once
// Settings of versions up to 0.11.0, which had three files: taken over into gruntz.ini once. What gruntz.ini has
// already goes first. The callers look after the background mode, which touches no settings.
#include "core/player_files.h"

namespace gruntz {

// options.ini becomes options.ini.old. false if gruntz.ini cannot be written: then the next start tries again.
bool move_in_options(const PlayerFiles& files);

// Picture size and window scale, which the launcher kept in launcher.ini and passed as switches.
bool move_in_picture_size(const PlayerFiles& files);

}  // namespace gruntz
