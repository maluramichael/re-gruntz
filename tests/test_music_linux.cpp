// Music on Linux (engine/audio/sf2_synth.h): the path the audio callback takes, without a sound device. The output must
// not be silent.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "audio/midi.h"
#include "audio/music_player.h"
#include "audio/sf2_synth.h"
#include "audio/xmi.h"
#include "check.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

constexpr uint32_t kRate = 44100;

struct Level {
    double rms = 0;
    int peak = 0;
    double full_scale = 0;  // share of samples at full scale
};

// Plays `seconds` of the sequencer in buffers of 1024 frames, as the SDL device asks for them.
Level listen(Sf2Synth& synth, MidiSequencer& sequencer, double seconds) {
    std::vector<int16_t> buffer(2 * 1024);
    Level level;
    double sum = 0;
    size_t count = 0;
    for (double t = 0; t < seconds; t += 1024.0 / kRate) {
        synth.play(sequencer, buffer.data(), buffer.size() / 2);
        for (const int16_t x : buffer) {
            sum += double(x) * x;
            level.peak = std::max(level.peak, std::abs(int(x)));
            if (std::abs(int(x)) >= 32767) level.full_scale += 1;
        }
        count += buffer.size();
    }
    level.rms = std::sqrt(sum / double(count));
    level.full_scale /= double(count);
    return level;
}

// One note of half a second on `channel`, starting after a quarter of a second.
std::shared_ptr<const MidiSong> one_note(uint32_t channel) {
    auto song = std::make_shared<MidiSong>();
    song->events = {{0.25, 0, 0x00643C90 | channel}, {0.75, 0, 0x00003C80 | channel}};
    song->length_seconds = 4.0;
    return song;
}

}  // namespace

GRUNTZ_TEST(sf2_note) {
    Sf2Synth synth(Sf2Synth::default_sound_font(), kRate);
    for (const uint32_t channel : {0u, 9u}) {  // piano and drums
        MidiSequencer sequencer;
        sequencer.start(one_note(channel), false, [&](uint32_t m) { synth.send(m); });
        const std::string name = "channel " + std::to_string(channel);
        check(listen(synth, sequencer, 0.2).peak == 0, name + ": silent before the note");
        const Level playing = listen(synth, sequencer, 0.5);
        check(playing.peak > 1000 && playing.peak < 32767,
              name + ": the note sounds, peak " + std::to_string(playing.peak));
        listen(synth, sequencer, 3.0);
        check(listen(synth, sequencer, 0.2).peak < 100, name + ": silent again after it");
    }
}

GRUNTZ_TEST_DATA(sf2_level_music) {
    const GameData data(game_dir);
    for (const char* path : {"AREA1/MIDIZ/AMBIENT0", "AREA4/MIDIZ/AMBIENT0", "AREA8/MIDIZ/AMBIENT1"}) {
        const auto song = load_song(data, path);
        check(bool(song), std::string(path) + " loads");
        if (!song) continue;
        Sf2Synth synth(Sf2Synth::default_sound_font(), kRate);
        MidiSequencer sequencer;
        sequencer.start(song, true, [&](uint32_t m) { synth.send(m); });
        const Level level = listen(synth, sequencer, 60.0);
        std::printf("     %s: RMS %.0f, peak %d\n", path, level.rms, level.peak);
        check(level.rms > 300, std::string(path) + " is not silent");
    }
}

// MONOLITH is the loudest piece, several times over full scale before the bend.
GRUNTZ_TEST_DATA(sf2_loud_piece) {
    const GameData data(game_dir);
    std::shared_ptr<const MidiSong> song;
    for (const RezEntry& e : data.rez().entries())
        if (e.name == "MONOLITH.XMI" && !song) {
            const std::vector<uint8_t> smf = xmi_to_smf(data.rez().data(e), 0);
            song = std::make_shared<MidiSong>(MidiSong::parse(ByteView(smf.data(), smf.size())));
        }
    check(bool(song), "MONOLITH found");
    if (!song) return;
    Sf2Synth synth(Sf2Synth::default_sound_font(), kRate);
    MidiSequencer sequencer;
    sequencer.start(song, false, [&](uint32_t m) { synth.send(m); });
    const Level level = listen(synth, sequencer, song->length_seconds);
    std::printf("     MONOLITH: RMS %.0f, at full scale %.3f %%\n", level.rms, 100 * level.full_scale);
    check(level.full_scale < 0.002, "MONOLITH is not cut off at full scale");
}
