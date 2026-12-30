// -showcase-nomusic (flow/no_music_sink.h): no music in menus, levels, films and credits, everything else as before.
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "app.h"
#include "assets/rez_archive.h"
#include "audio/mixer_config.h"
#include "check.h"
#include "flow/no_music_sink.h"
#include "flow/session.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

// The mixer of the recording, with a list of the music and sounds asked for.
struct MixerSink : SoundSink {
    re::Mixer mixer{mixer_config()};
    std::vector<std::string> songs, sounds;
    Handle film = 0;

    Handle play(const std::string& path, float, float, bool) override {
        sounds.push_back(path);
        return Handle(sounds.size());
    }
    void stop(Handle) override {}
    void set_volume(Handle, float) override {}
    void stop_all() override {}
    void music(const std::string&, const std::string& theme) override {
        if (!theme.empty()) songs.push_back(theme);
    }
    Handle play_clip(std::shared_ptr<const re::SoundClip> clip, float volume) override {
        return film = mixer.play(std::move(clip), {0, volume});
    }
    int position_ms(Handle h) override { return mixer.position_ms(h); }

    // Loudest sample of the next second.
    int peak() {
        std::vector<int16_t> out(size_t(mixer.rate()) * 2);
        mixer.render(out.data(), mixer.rate());
        int loudest = 0;
        for (const int16_t s : out) loudest = (std::max)(loudest, std::abs(int(s)));
        return loudest;
    }
};

struct Heard {
    std::vector<std::string> songs;
    size_t sounds = 0;
    int film_peak = 0, film_ms = 0;
};

// Two seconds of the intro, the title pictures and ten seconds of level 1.
Heard play_through(const GameData& data, MixerSink& device, SoundSink& sink) {
    Heard heard;
    const SessionInput in;
    {
        Session s(data, 640, 480, &sink);
        if (s.play_movies({"INTRO"})) {
            for (int i = 0; i < 2; ++i) heard.film_peak = (std::max)(heard.film_peak, device.peak());
            heard.film_ms = device.position_ms(device.film);
            s.update(20, in);
            check(s.movie() && s.movie()->frame() > 0, "the film goes on with the position of its sound");
        }
    }
    Session s(data, 640, 480, &sink);
    for (int i = 0; i < 10; ++i) s.update(20, in);
    s.start_level(find_level_path(data, "1"));
    for (int i = 0; i < 500; ++i) s.update(20, in);
    heard.songs = device.songs;
    heard.sounds = device.sounds.size();
    return heard;
}

}  // namespace

GRUNTZ_TEST(no_music_switch) {
    char program[] = "gruntz", record[] = "-showcase-record", file[] = "video.mp4", quiet[] = "-showcase-nomusic";
    char* with[] = {program, record, file, quiet};
    check(parse_options(4, with).showcase_nomusic, "-showcase-nomusic");
    check(!parse_options(3, with).showcase_nomusic, "a video has music without the switch");
}

GRUNTZ_TEST(no_music_sink_passes_everything_else) {
    MixerSink device;
    NoMusicSink sink(device);
    sink.music("AREA1/MIDIZ/INTRO0.XMI", "AREA1/MIDIZ/AMBIENT0.XMI");
    check(device.songs.empty(), "music stays out");
    const bool loop = false;
    check(sink.play("VOICES/A", 1.0f, 0.0f, loop) == 1 && device.sounds.size() == 1, "voices and effects go through");

    auto clip = std::make_shared<re::SoundClip>();
    clip->rate = device.mixer.rate();
    clip->channels = 1;
    clip->samples.assign(size_t(clip->rate) * 3, int16_t(20000));
    const SoundSink::Handle film = sink.play_clip(clip, 1.0f);
    check(film != 0 && device.peak() == 0, "the track of a film is silent");
    check(std::abs(sink.position_ms(film) - 1000) <= 1, "and its position runs on");
}

GRUNTZ_TEST_DATA(no_music_in_film_menu_and_level) {
    const GameData data(game_dir);
    MixerSink loud, quiet;
    const Heard before = play_through(data, loud, loud);
    NoMusicSink sink(quiet);
    const Heard after = play_through(data, quiet, sink);
    check(before.songs.size() >= 2, "menu and level ask for music: " + std::to_string(before.songs.size()));
    check(after.songs.empty(), "with the switch nothing of it arrives");
    check(before.sounds > 0 && after.sounds == before.sounds,
          "same effects and voices: " + std::to_string(before.sounds) + ", " + std::to_string(after.sounds));
    check(before.film_peak > 0 && after.film_peak == 0 && after.film_ms == before.film_ms,
          "the film is silent and runs as long: peak " + std::to_string(before.film_peak) + ", " +
              std::to_string(after.film_peak));
}
