#pragma once
// Music on Linux: TinySoundFont plays the MIDI messages of the sequencer with the sounds of a SoundFont. The build
// fetches both (cmake/LinuxMusic.cmake). Only compiled on Linux; Windows and macOS have a synthesizer of the system.
#include <cstddef>
#include <cstdint>
#include <string>

#include "audio/midi.h"

struct tsf;

namespace gruntz {

class Sf2Synth {
public:
    // The SoundFont the build puts next to the program.
    static std::string default_sound_font();

    // Throws std::runtime_error if the file is missing or not a SoundFont.
    Sf2Synth(const std::string& sound_font, uint32_t rate);
    ~Sf2Synth();
    Sf2Synth(const Sf2Synth&) = delete;
    Sf2Synth& operator=(const Sf2Synth&) = delete;

    // Short message as for midiOutShortMsg: status | data1 << 8 | data2 << 16.
    void send(uint32_t message);
    // Writes `frames` stereo frames (left, right) of what was sent so far.
    void render(int16_t* out, size_t frames);
    // Like render, but moves the sequencer along in steps of 2 ms: notes fall where they belong in the buffer.
    void play(MidiSequencer& sequencer, int16_t* out, size_t frames);

private:
    tsf* tsf_ = nullptr;
    uint32_t rate_;
};

}  // namespace gruntz
