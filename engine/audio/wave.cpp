#include "audio/wave.h"

#include <stdexcept>

namespace gruntz {
namespace {

constexpr uint16_t kFormatPcm = 1;

void put_u32(std::vector<uint8_t>& out, uint32_t v) {
    for (int i = 0; i < 4; ++i) out.push_back(uint8_t(v >> (8 * i)));
}
void put_u16(std::vector<uint8_t>& out, uint16_t v) {
    out.push_back(uint8_t(v));
    out.push_back(uint8_t(v >> 8));
}
void put_tag(std::vector<uint8_t>& out, const char* tag) {
    out.insert(out.end(), tag, tag + 4);
}

}  // namespace

WaveSound WaveSound::decode(ByteView riff) {
    if (riff.size < 12 || std::memcmp(riff.data, "RIFF", 4) != 0 || std::memcmp(riff.data + 8, "WAVE", 4) != 0)
        throw std::runtime_error("WAV: kein RIFF/WAVE-Kopf");
    // Die RIFF-Länge zählt ab Byte 8; ist sie zu groß, gilt das Dateiende.
    const uint32_t riff_size = riff.read<uint32_t>(4);
    const size_t end = (riff_size <= riff.size - 8) ? size_t(riff_size) + 8 : riff.size;

    WaveSound w;
    bool have_fmt = false, have_data = false;
    size_t pos = 12;
    while (pos + 8 <= end) {
        const std::string tag(reinterpret_cast<const char*>(riff.data + pos), 4);
        const uint32_t size = riff.read<uint32_t>(pos + 4);
        if (size > end - pos - 8) throw std::runtime_error("WAV: Block \"" + tag + "\" reicht über das Dateiende");
        const ByteView body = riff.sub(pos + 8, size);
        w.chunks.push_back(tag);
        if (tag == "fmt ") {
            if (size < 16) throw std::runtime_error("WAV: fmt-Block zu kurz");
            const uint16_t format_tag = body.read<uint16_t>(0);
            if (format_tag != kFormatPcm)
                throw std::runtime_error("WAV: Formatkennung " + std::to_string(format_tag) + " statt PCM (1)");
            w.format.channels = body.read<uint16_t>(2);
            w.format.rate = body.read<uint32_t>(4);
            w.format.bits = body.read<uint16_t>(14);
            have_fmt = true;
        } else if (tag == "data") {
            w.samples = body;
            have_data = true;
        }
        pos += 8 + size + (size & 1u);  // Blöcke sind auf gerade Längen aufgefüllt
    }
    if (!have_fmt || !have_data) throw std::runtime_error("WAV: fmt- oder data-Block fehlt");
    if (w.format.channels < 1 || w.format.channels > 2)
        throw std::runtime_error("WAV: " + std::to_string(w.format.channels) + " Kanäle nicht unterstützt");
    if (w.format.bits != 8 && w.format.bits != 16)
        throw std::runtime_error("WAV: " + std::to_string(w.format.bits) + " Bit nicht unterstützt");
    if (w.format.rate < 4000 || w.format.rate > 96000)
        throw std::runtime_error("WAV: unplausible Abtastrate " + std::to_string(w.format.rate));
    return w;
}

std::shared_ptr<const SoundClip> SoundClip::from_wave(const WaveSound& wave) {
    auto clip = std::make_shared<SoundClip>();
    clip->rate = wave.format.rate;
    clip->channels = wave.format.channels;
    const size_t count = size_t(wave.frames()) * wave.format.channels;
    clip->samples.resize(count);
    if (wave.format.bits == 8) {
        // 8 Bit WAV ist vorzeichenlos mit Mitte 128.
        for (size_t i = 0; i < count; ++i) clip->samples[i] = int16_t((int(wave.samples.data[i]) - 128) * 256);
    } else if (count > 0) {
        std::memcpy(clip->samples.data(), wave.samples.data, count * 2);
    }
    return clip;
}

std::vector<uint8_t> encode_wav(const int16_t* samples, size_t frames, uint16_t channels, uint32_t rate) {
    const uint32_t data_bytes = uint32_t(frames * channels * 2);
    std::vector<uint8_t> out;
    out.reserve(44 + data_bytes);
    put_tag(out, "RIFF");
    put_u32(out, 36 + data_bytes);
    put_tag(out, "WAVE");
    put_tag(out, "fmt ");
    put_u32(out, 16);
    put_u16(out, kFormatPcm);
    put_u16(out, channels);
    put_u32(out, rate);
    put_u32(out, rate * channels * 2);
    put_u16(out, uint16_t(channels * 2));
    put_u16(out, 16);
    put_tag(out, "data");
    put_u32(out, data_bytes);
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(samples);
    out.insert(out.end(), bytes, bytes + data_bytes);
    return out;
}

}  // namespace gruntz
