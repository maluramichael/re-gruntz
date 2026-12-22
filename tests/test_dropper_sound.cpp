// Sound of plane and bird and the minimum intervals of the sounds (card 5911).
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "assets/rez_archive.h"
#include "audio/sound_table.h"
#include "check.h"
#include "flow/level_play.h"
#include "flow/session.h"
#include "mini_level.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {
// Notes every start: level time and path.
struct ListSink : SoundSink {
    int now = 0;
    std::vector<std::pair<int, std::string>> starts;
    Handle play(const std::string& path, float, float, bool) override {
        starts.emplace_back(now, path);
        return 1;
    }
    void stop(Handle) override {}
    void set_volume(Handle, float) override {}
    void stop_all() override {}
    void music(const std::string&, const std::string&) override {}
};

// Starts whose path begins with one of the names. The view is as large as the map, so the droppers are in view all the
// time except at the edge; frames of 17 ms do not divide the passes of the ANI.
std::vector<int> listen(const GameData& data, const char* level, int ms, const std::vector<std::string>& names) {
    ListSink sink;
    LevelPlay lp(data, find_level_path(data, level), 4096, 4096, &sink);
    for (; sink.now < ms; sink.now += 17) lp.update(17, LevelInput());
    std::vector<int> out;
    for (const auto& s : sink.starts)
        if (std::any_of(names.begin(), names.end(), [&](const std::string& n) { return s.second.rfind(n, 0) == 0; }))
            out.push_back(s.first);
    return out;
}

bool every(const std::vector<int>& starts, int ms) {
    for (size_t i = 1; i < starts.size(); ++i)
        if (std::abs(starts[i] - starts[i - 1] - ms) > 20) return false;
    return !starts.empty();
}
}  // namespace

// Sound | Object droppers: the plane asks for PLANEHAZARDFLY every 5 s and the interval of the sound lets every one
// through, three planes sound once. The bird draws one of three calls or an empty sound every 3 s (OBJECTDROPPER.ANI,
// Gruntz.exe 0x004c5b37 and 0x0055c640).
GRUNTZ_TEST_DATA(feature_dropper_sound) {
    const GameData data(game_dir);
    const auto plane = listen(data, "15", 31000, {"AREA4/SOUNDZ/PLANEHAZARDFLY"});
    check(plane.size() >= 6 && every(plane, 5000), "planes: one sound every 5 s (" + num(plane.size()) + " in 31 s)");
    const auto drawn = listen(data, "10", 61000, {"AREA3/SOUNDZ/BIRDHAZARDFLY", "AREA3/SOUNDZ/SOUND"});
    check(drawn.size() >= 15, "bird: a draw every 3 s while it is over the map (" + num(drawn.size()) + " in 61 s)");
    const auto calls = listen(data, "10", 61000, {"AREA3/SOUNDZ/BIRDHAZARDFLY"});
    check(!calls.empty() && calls.size() < drawn.size(),
          "bird: some draws are calls, some silent (" + num(calls.size()) + " calls)");
}

// Sound | Minimum intervals: the table of Gruntz.exe 0x004dc090, LEVEL stands for every area.
GRUNTZ_TEST(audio_sound_intervals) {
    check(sound_min_interval_ms("GAME/SOUNDZ/PYRAMIDMOVE.WAV") == 100, "pyramids 100 ms");
    check(sound_min_interval_ms("GAME/SOUNDZ/TELEPORTEROPEN.WAV") == 1000, "teleporter 1000 ms");
    check(sound_min_interval_ms("AREA4/SOUNDZ/PLANEHAZARDFLY.WAV") == 5000, "plane 5000 ms");
    check(sound_min_interval_ms("AREA1/SOUNDZ/ROCKBREAK.WAV") == 100 &&
              sound_min_interval_ms("AREA8/SOUNDZ/ROCKBREAK.WAV") == 100,
          "rocks 100 ms in every area");
    check(sound_min_interval_ms("GRUNTZ/SOUNDZ/DEATHZ/DEATHZELECTROCUTE1A.WAV") == 1000, "electrocution 1000 ms");
    check(sound_min_interval_ms("AREA3/SOUNDZ/BIRDHAZARDFLY1.WAV") == 0, "bird without a limit");
}
