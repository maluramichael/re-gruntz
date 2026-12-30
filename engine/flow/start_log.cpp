#include "flow/start_log.h"

#include "core/file.h"
#include "core/log.h"
#include "core/system_name.h"

#ifndef REGRUNTZ_VERSION
#define REGRUNTZ_VERSION "dev"
#endif

namespace gruntz {

namespace {

std::string edition_line(const std::string& game_dir) {
    const bool rez = file_exists(path_join(game_dir, "GRUNTZ.REZ"));
    const bool patch = file_exists(path_join(game_dir, "GRUNTZ.ZZZ"));
    const bool voices = file_exists(path_join(game_dir, "GRUNTZ.VRZ"));
    const bool movies = directory_exists(path_join(game_dir, "MOVIEZ"));
    const auto yes = [](bool there) { return there ? " yes" : " no"; };
    std::string line = std::string("edition: GRUNTZ.REZ") + yes(rez) + ", GRUNTZ.ZZZ" + yes(patch) + ", GRUNTZ.VRZ" +
                       yes(voices) + ", MOVIEZ" + yes(movies);
    // The patch file is what makes it 1.01.
    if (rez) line += patch ? " (1.01)" : " (1.00)";
    return line;
}

}  // namespace

std::vector<std::string> start_log_lines(const std::string& game_dir) {
    return {std::string("version: ") + REGRUNTZ_VERSION, "system: " + system_name(), "game folder: " + game_dir,
            edition_line(game_dir)};
}

void log_start(const std::string& game_dir) {
    for (const std::string& line : start_log_lines(game_dir)) log_line("%s", line.c_str());
}

void log_step(const char* step) {
    log_line("step: %s", step);
}

GameData open_archives(const std::string& game_dir, const GameOverlay& overlay) {
    log_step("open archives");
    return GameData(game_dir, overlay);
}

}  // namespace gruntz
