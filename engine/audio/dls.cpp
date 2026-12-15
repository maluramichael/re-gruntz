#include "audio/dls.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>

#include "core/log.h"

namespace gruntz {
namespace {

constexpr size_t kMaxSynthVoices = 48;
constexpr size_t kBlock = 32;  // Hüllkurve und Lautstärke je Block, dazwischen geradlinig
constexpr float kSilenceDb = -96.0f;

uint16_t u16(const uint8_t* p) {
    return uint16_t(p[0] | p[1] << 8);
}
uint32_t u32(const uint8_t* p) {
    return uint32_t(u16(p)) | uint32_t(u16(p + 2)) << 16;
}
int32_t s32(const uint8_t* p) {
    return int32_t(u32(p));
}

// Ruft f(Kennung, Inhalt) für jeden RIFF-Teil in b; bei LIST ist die Kennung die der Liste.
template <class F>
void chunks(ByteView b, F&& f) {
    for (size_t at = 0; at + 8 <= b.size;) {
        const uint8_t* p = b.data + at;
        const size_t size = u32(p + 4);
        if (size > b.size - at - 8) throw std::runtime_error("DLS: Teil ragt über das Ende");
        if (std::memcmp(p, "LIST", 4) == 0 && size >= 4)
            f(std::string(reinterpret_cast<const char*>(p + 8), 4), ByteView(p + 12, size - 4));
        else
            f(std::string(reinterpret_cast<const char*>(p), 4), ByteView(p + 8, size));
        at += 8 + size + (size & 1);
    }
}

// wsmp: Grundton, Feinstimmung, Dämpfung, Schleife.
void read_sample_info(ByteView c, DlsRegion& r) {
    if (c.size < 20) return;
    const uint32_t head = u32(c.data);
    r.unity = u16(c.data + 4);
    r.fine_cents = int16_t(u16(c.data + 6));
    r.gain = (std::min)(1.0f, std::pow(10.0f, float(s32(c.data + 8)) / (655360.0f * 20.0f)));
    r.loop = false;
    if (u32(c.data + 16) > 0 && c.size >= size_t(head) + 16) {
        r.loop = true;
        r.loop_start = u32(c.data + head + 8);
        r.loop_length = u32(c.data + head + 12);
    }
}

// art1: nur die festen Werte (Quelle "keine") der Lautstärke-Hüllkurve und die Balance.
void read_articulation(ByteView c, DlsRegion& r) {
    if (c.size < 8) return;
    const size_t head = u32(c.data), count = u32(c.data + 4);
    for (size_t i = 0; i < count && head + 12 * (i + 1) <= c.size; ++i) {
        const uint8_t* p = c.data + head + 12 * i;
        if (u16(p) != 0 || u16(p + 2) != 0) continue;
        const int32_t scale = s32(p + 8);
        const double seconds = scale == INT32_MIN ? 0.0 : std::pow(2.0, double(scale) / (1200.0 * 65536.0));
        switch (u16(p + 4)) {
            case 0x0004:
                r.pan = float(scale) / 65536.0f / 1000.0f;
                break;
            case 0x0206:
                r.attack = float(seconds);
                break;
            case 0x0207:
                r.decay = float(seconds);
                break;
            case 0x0209:
                r.release = float(seconds);
                break;
            case 0x020a:
                r.sustain = (std::min)(1.0f, float(scale) / 65536.0f / 1000.0f);
                break;
            default:
                break;
        }
    }
}

DlsWave read_wave(ByteView list, DlsRegion& info) {
    DlsWave w;
    uint16_t bits = 16, channels = 1;
    ByteView data;
    chunks(list, [&](const std::string& id, ByteView c) {
        if (id == "fmt " && c.size >= 16) {
            channels = u16(c.data + 2);
            w.rate = u32(c.data + 4);
            bits = u16(c.data + 14);
        } else if (id == "data") {
            data = c;
        } else if (id == "wsmp") {
            read_sample_info(c, info);
        }
    });
    const size_t step = size_t((std::max)(1, int(channels))) * (bits == 8 ? 1 : 2);
    w.samples.reserve(data.size / step);
    for (size_t at = 0; at + step <= data.size; at += step)
        w.samples.push_back(bits == 8 ? int16_t((int(data.data[at]) - 128) << 8) : int16_t(u16(data.data + at)));
    return w;
}

}  // namespace

std::shared_ptr<const DlsBank> DlsBank::parse(ByteView file) {
    if (file.size < 12 || std::memcmp(file.data, "RIFF", 4) != 0 || std::memcmp(file.data + 8, "DLS ", 4) != 0)
        throw std::runtime_error("DLS: kein RIFF DLS");
    auto bank = std::make_shared<DlsBank>();
    std::vector<uint32_t> cues;
    ByteView pool;
    // Regionen ohne eigenes wsmp erben das der Welle.
    std::vector<std::pair<size_t, size_t>> inherit;
    const size_t body = (std::min)(size_t(u32(file.data + 4)), file.size - 8);
    chunks(ByteView(file.data + 12, body - 4), [&](const std::string& id, ByteView c) {
        if (id == "ptbl" && c.size >= 8) {
            const size_t head = u32(c.data), count = u32(c.data + 4);
            for (size_t i = 0; i < count && head + 4 * (i + 1) <= c.size; ++i)
                cues.push_back(u32(c.data + head + 4 * i));
        } else if (id == "wvpl") {
            pool = c;
        } else if (id == "lins") {
            chunks(c, [&](const std::string& ins_id, ByteView ins) {
                if (ins_id != "ins ") return;
                Instrument instrument;
                DlsRegion global;
                std::vector<bool> own_art, own_info;
                chunks(ins, [&](const std::string& part, ByteView data) {
                    if (part == "insh" && data.size >= 12) {
                        instrument.drum = (u32(data.data + 4) & 0x80000000u) != 0;
                        instrument.program = int(u32(data.data + 8) & 127);
                    } else if (part == "lart") {
                        chunks(data, [&](const std::string& a, ByteView art) {
                            if (a == "art1") read_articulation(art, global);
                        });
                    } else if (part == "lrgn") {
                        chunks(data, [&](const std::string&, ByteView rgn) {
                            DlsRegion r;
                            bool art = false, info = false;
                            chunks(rgn, [&](const std::string& f, ByteView d) {
                                if (f == "rgnh" && d.size >= 12) {
                                    r.key_low = u16(d.data), r.key_high = u16(d.data + 2);
                                    r.vel_low = u16(d.data + 4), r.vel_high = u16(d.data + 6);
                                    r.key_group = u16(d.data + 10);
                                } else if (f == "wsmp") {
                                    read_sample_info(d, r);
                                    info = true;
                                } else if (f == "wlnk" && d.size >= 12) {
                                    r.wave = u32(d.data + 8);
                                } else if (f == "lart") {
                                    chunks(d, [&](const std::string& a, ByteView block) {
                                        if (a == "art1") read_articulation(block, r), art = true;
                                    });
                                }
                            });
                            instrument.regions.push_back(r);
                            own_art.push_back(art);
                            own_info.push_back(info);
                        });
                    }
                });
                for (size_t i = 0; i < instrument.regions.size(); ++i) {
                    DlsRegion& r = instrument.regions[i];
                    if (!own_art[i]) {
                        r.attack = global.attack, r.decay = global.decay, r.release = global.release;
                        r.sustain = global.sustain, r.pan = global.pan;
                    }
                    if (!own_info[i]) inherit.emplace_back(bank->instruments.size(), i);
                }
                bank->instruments.push_back(std::move(instrument));
            });
        }
    });
    std::vector<DlsRegion> wave_info(cues.size());
    for (size_t i = 0; i < cues.size(); ++i) {
        const size_t at = cues[i];
        if (at + 12 > pool.size || u32(pool.data + at + 4) > pool.size - at - 8)
            throw std::runtime_error("DLS: Welle außerhalb");
        bank->waves.push_back(read_wave(ByteView(pool.data + at + 12, u32(pool.data + at + 4) - 4), wave_info[i]));
    }
    for (const auto& [n, i] : inherit) {
        DlsRegion& r = bank->instruments[n].regions[i];
        if (r.wave >= wave_info.size()) continue;
        const DlsRegion& w = wave_info[r.wave];
        r.unity = w.unity, r.fine_cents = w.fine_cents, r.gain = w.gain;
        r.loop = w.loop, r.loop_start = w.loop_start, r.loop_length = w.loop_length;
    }
    return bank;
}

std::shared_ptr<const DlsBank> DlsBank::system_gm() {
    char dir[MAX_PATH] = {};
    GetSystemDirectoryA(dir, MAX_PATH);
    const std::string path = std::string(dir) + "\\drivers\\gm.dls";
    try {
        std::ifstream in(path, std::ios::binary);
        if (!in) throw std::runtime_error("fehlt");
        const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        return parse(ByteView(bytes.data(), bytes.size()));
    } catch (const std::exception& e) {
        log_line("Musik: gm.dls: %s", e.what());
        return nullptr;
    }
}

const DlsBank::Instrument* DlsBank::instrument(bool drum, int program) const {
    const Instrument* fallback = nullptr;
    for (const Instrument& i : instruments) {
        if (i.drum != drum) continue;
        if (i.program == program) return &i;
        if (!fallback || i.program == 0) fallback = &i;
    }
    return fallback;
}

Synth::Synth(std::shared_ptr<const DlsBank> bank, uint32_t rate) : bank_(std::move(bank)), rate_(rate) {}

void Synth::send(uint32_t message) {
    const int status = message & 0xF0, channel = message & 0x0F;
    const int a = (message >> 8) & 127, b = (message >> 16) & 127;
    switch (status) {
        case 0x90:
            if (b)
                note_on(channel, a, b);
            else
                note_off(channel, a);
            break;
        case 0x80:
            note_off(channel, a);
            break;
        case 0xB0:
            control(channel, a, b);
            break;
        case 0xC0:
            channels_[channel].program = a;
            break;
        case 0xE0:
            channels_[channel].bend = a | b << 7;
            break;
        default:
            break;
    }
}

void Synth::note_on(int channel, int key, int velocity) {
    const DlsBank::Instrument* ins = bank_->instrument(channel == 9, channels_[channel].program);
    if (!ins) return;
    for (const DlsRegion& r : ins->regions) {
        if (key < r.key_low || key > r.key_high || velocity < r.vel_low || velocity > r.vel_high) continue;
        if (r.wave >= bank_->waves.size() || bank_->waves[r.wave].samples.empty()) continue;
        if (r.key_group)  // z. B. offene und geschlossene Hi-Hat
            for (Voice& v : voices_)
                if (v.channel == channel && v.region->key_group == r.key_group) v.stage = 2;
        if (voices_.size() >= kMaxSynthVoices) voices_.erase(voices_.begin());
        Voice v{&r, &bank_->waves[r.wave], channel, key, velocity};
        if (r.attack <= 0) v.stage = 1, v.attack_level = 1;
        voices_.push_back(v);
        return;
    }
}

void Synth::note_off(int channel, int key) {
    for (Voice& v : voices_) {
        if (v.channel != channel || v.key != key || v.stage == 2 || v.held) continue;
        if (channel == 9) continue;  // Schlagzeug klingt aus
        if (channels_[channel].sustain)
            v.held = true;
        else
            v.stage = 2;
    }
}

void Synth::control(int channel, int number, int value) {
    Channel& c = channels_[channel];
    switch (number) {
        case 6:
            if (c.rpn_msb == 0 && c.rpn_lsb == 0) c.bend_range = value;
            break;
        case 7:
            c.volume = value;
            break;
        case 10:
            c.pan = value;
            break;
        case 11:
            c.expression = value;
            break;
        case 64:
            c.sustain = value >= 64;
            if (!c.sustain)
                for (Voice& v : voices_)
                    if (v.channel == channel && v.held) v.held = false, v.stage = 2;
            break;
        case 100:
            c.rpn_lsb = value;
            break;
        case 101:
            c.rpn_msb = value;
            break;
        case 120:
        case 123:
            for (Voice& v : voices_)
                if (v.channel == channel) v.held = false, v.stage = 2;
            break;
        case 121:
            c.expression = 127, c.sustain = false, c.bend = 8192;
            break;
        default:
            break;
    }
}

bool Synth::mix(Voice& v, float* out, size_t frames) {
    const DlsRegion& r = *v.region;
    const Channel& c = channels_[v.channel];
    const std::vector<int16_t>& s = v.wave->samples;
    const float dt = float(frames) / float(rate_);

    // Hüllkurve einen Block weiter.
    if (v.stage == 0) {
        v.attack_level += dt / r.attack;
        if (v.attack_level >= 1) v.attack_level = 1, v.stage = 1;
    } else if (v.stage == 1) {
        const float floor_db = kSilenceDb * (1.0f - r.sustain);
        v.env_db = r.decay > 0 ? (std::max)(floor_db, v.env_db + kSilenceDb * dt / r.decay) : floor_db;
    } else {
        v.env_db += kSilenceDb * dt / (std::max)(r.release, 0.005f);
    }
    if (v.env_db <= kSilenceDb) return false;

    const float level = float(v.velocity * c.volume * c.expression) / (127.0f * 127.0f * 127.0f);
    const float gain = level * level * r.gain * v.attack_level * std::pow(10.0f, v.env_db / 20.0f);
    const float pan = (std::max)(0.0f, (std::min)(1.0f, float(c.pan) / 127.0f + r.pan));
    const float left = gain * std::cos(pan * 1.5707963f), right = gain * std::sin(pan * 1.5707963f);

    const double cents =
        100.0 * (int(v.key) - r.unity) + r.fine_cents + (c.bend - 8192) * c.bend_range * 100.0 / 8192.0;
    const double step =
        double(v.wave->rate) / double(rate_) * std::pow(2.0, (v.channel == 9 ? r.fine_cents : cents) / 1200.0);
    const bool loop = r.loop && r.loop_length > 0 && r.loop_start + r.loop_length <= s.size();
    const double loop_end = double(r.loop_start) + r.loop_length;

    for (size_t i = 0; i < frames; ++i) {
        if (loop) {
            while (v.pos >= loop_end) v.pos -= r.loop_length;
        } else if (v.pos >= double(s.size() - 1)) {
            return false;
        }
        const size_t at = size_t(v.pos);
        size_t next = at + 1;
        if (loop && next >= size_t(loop_end)) next = r.loop_start;
        next = (std::min)(next, s.size() - 1);
        const float t = float(v.pos - double(at));
        const float x = float(s[at]) + (float(s[next]) - float(s[at])) * t;
        const float ramp = float(i + 1) / float(frames);
        out[2 * i] += x * (v.last_left + (left - v.last_left) * ramp);
        out[2 * i + 1] += x * (v.last_right + (right - v.last_right) * ramp);
        v.pos += step;
    }
    v.last_left = left, v.last_right = right;
    return true;
}

void Synth::render(float* out, size_t frames) {
    for (size_t done = 0; done < frames; done += kBlock) {
        const size_t n = (std::min)(kBlock, frames - done);
        voices_.erase(
            std::remove_if(voices_.begin(), voices_.end(), [&](Voice& v) { return !mix(v, out + 2 * done, n); }),
            voices_.end());
    }
}

}  // namespace gruntz
