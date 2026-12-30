#pragma once
// A Session without window and sound device: records what it plays and runs it frame by frame.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "flow/script.h"
#include "flow/session.h"
#include "flow/sound_sink.h"

namespace gruntz::test {

inline std::string num(long long v) {
    return std::to_string(v);
}

inline bool starts_with(const std::string& s, const std::string& p) {
    return s.compare(0, p.size(), p) == 0;
}

// Zeichnet alle Aufrufe auf, statt Ton auszugeben.
class RecordingSink : public SoundSink {
public:
    struct Play {
        std::string path;
        float volume = 0, pan = 0;
        bool loop = false;
    };
    std::vector<Play> plays;
    std::vector<std::pair<std::string, std::string>> musics;
    int stops = 0, stop_alls = 0;

    Handle play(const std::string& path, float volume, float pan, bool loop) override {
        plays.push_back({path, volume, pan, loop});
        return Handle(plays.size());
    }
    void stop(Handle) override { ++stops; }
    void set_volume(Handle, float) override {}
    void stop_all() override { ++stop_alls; }
    void music(const std::string& intro, const std::string& theme) override { musics.emplace_back(intro, theme); }

    bool played(const std::string& prefix) const {
        for (const Play& p : plays)
            if (starts_with(p.path, prefix)) return true;
        return false;
    }
};

struct SessionClock {
    Session& session;
    int32_t& clock;
};

// Bilder zu 16 ms mit Skript, bis cond() gilt oder max_ms vergangen sind. Liefert die Ablaufzeit danach.
template <class F>
int32_t run_frames(SessionClock run, ScriptPlayer* script, int32_t max_ms, F cond) {
    Session& s = run.session;
    int32_t& clock = run.clock;
    const int32_t end = clock + max_ms;
    while (clock < end && !cond()) {
        clock += 16;
        SessionInput in;
        if (script) {
            const ScriptFrame f =
                script->frame(clock, [&](const ScriptStep& st, int& x, int& y) { return s.locate(st, x, y); });
            in.pointer = f.pointer;
            in.escape = f.escape;
        }
        s.update(16, in);
    }
    return clock;
}

}  // namespace gruntz::test
