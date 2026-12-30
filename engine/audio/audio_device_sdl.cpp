// Tonausgabe unter macOS: der Mischer hängt an re::sdl::AudioOutput (anvil::sdl, SDL2). Ein Rückruf auf dem Audiofaden
// zieht die Bilder aus dem Mischer. Ohne Gerät und im Hintergrundmodus (GRUNTZ_BACKGROUND) mischt anvil im Takt der Uhr
// in einen Wegwerfpuffer, damit Töne trotzdem enden. Abspielen und Zwischenspeicher: audio_device.cpp, Windows:
// audio_device_dsound.cpp.
#include <algorithm>

#include "audio/audio_device.h"
#include "core/log.h"
#include "re/sdl/audio_output.h"

namespace gruntz {

AudioDevice::AudioDevice(HWND, const GameData& data, uint32_t rate) : clips_(data), mixer_(rate) {
    out_ = std::make_unique<re::sdl::AudioOutput>(
        mixer_.rate(), [this](int16_t* frames, size_t count) { mixer_.render(frames, count); }, "GRUNTZ_BACKGROUND");
    log_line("Ton: SDL %u Hz 16 Bit Stereo, %s", mixer_.rate(), out_->has_output() ? "Ausgabe offen" : "ohne Ausgabe");
}

AudioDevice::~AudioDevice() {
    out_.reset();  // zuerst der Rückruf, dann der Mischer
}

bool AudioDevice::has_output() const {
    return out_ && out_->has_output();
}

uint64_t AudioDevice::frames_written() const {
    return out_ ? out_->frames_written() : 0;
}

int AudioDevice::position_ms(SoundHandle h) {
    const int mixed = mixer_.position_ms(h);
    if (mixed < 0 || !has_output()) return mixed;
    return (std::max)(0, mixed - int(out_->latency_seconds() * 1000.0));
}

}  // namespace gruntz
