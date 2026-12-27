#include "audio/midi.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace gruntz {
namespace {

uint32_t be32(ByteView v, size_t o) {
    return (uint32_t(v[o]) << 24) | (uint32_t(v[o + 1]) << 16) | (uint32_t(v[o + 2]) << 8) | uint32_t(v[o + 3]);
}
uint16_t be16(ByteView v, size_t o) {
    return uint16_t((v[o] << 8) | v[o + 1]);
}

uint32_t read_vlq(ByteReader& r) {
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) {
        const uint8_t b = r.u8();
        v = (v << 7) | (b & 0x7fu);
        if (!(b & 0x80)) return v;
    }
    throw std::runtime_error("MIDI: VLQ länger als 4 Byte");
}

// Datenbytes je Kanalnachricht nach dem oberen Halbbyte des Status.
int data_bytes(uint8_t status) {
    const uint8_t kind = status & 0xf0;
    return (kind == 0xc0 || kind == 0xd0) ? 1 : 2;
}

struct Raw {
    uint32_t tick;
    bool tempo;
    uint32_t value;  // Nachricht oder µs je Viertel
};

// Shorter repeats come only from broken files: they would run thousands of times within one step, or forever.
constexpr double kShortestLoopSeconds = 0.001;
constexpr uint8_t kDefaultChannelVolume = 100;  // GM-Grundwert für Controller 7

}  // namespace

MidiSong MidiSong::parse(ByteView smf) {
    if (smf.size < 14 || std::memcmp(smf.data, "MThd", 4) != 0) throw std::runtime_error("MIDI: kein MThd-Kopf");
    const uint32_t head_len = be32(smf, 4);
    if (head_len < 6 || head_len > smf.size - 8) throw std::runtime_error("MIDI: MThd-Länge unplausibel");
    MidiSong song;
    song.format = be16(smf, 8);
    const uint16_t declared_tracks = be16(smf, 10);
    song.division = be16(smf, 12);
    if (song.format > 2) throw std::runtime_error("MIDI: Format " + std::to_string(song.format) + " unbekannt");
    if (song.division == 0) throw std::runtime_error("MIDI: Zeitbasis 0");

    std::vector<Raw> raw;
    uint32_t end_tick = 0;
    bool all_ended = true;
    size_t pos = 8 + head_len;
    while (pos + 8 <= smf.size) {
        const uint32_t len = be32(smf, pos + 4);
        if (len > smf.size - pos - 8) throw std::runtime_error("MIDI: Spur reicht über das Dateiende");
        const bool is_track = std::memcmp(smf.data + pos, "MTrk", 4) == 0;
        const ByteView body = smf.sub(pos + 8, len);
        pos += 8 + len;
        if (!is_track) continue;  // fremde Blöcke sind erlaubt und werden übersprungen
        ++song.tracks;

        ByteReader r(body);
        uint32_t tick = 0;
        uint8_t running = 0;
        bool ended = false;
        while (r.remaining() > 0 && !ended) {
            tick += read_vlq(r);
            uint8_t status = r.u8();
            if (status < 0x80) {
                if (!running) throw std::runtime_error("MIDI: Datenbyte ohne Running Status");
                r.seek(r.pos() - 1);
                status = running;
            }
            if (status == 0xff) {
                const uint8_t type = r.u8();
                const uint32_t n = read_vlq(r);
                const ByteView data = body.sub(r.pos(), n);
                r.skip(n);
                ++song.meta_events;
                if (type == 0x2f)
                    ended = true;
                else if (type == 0x51 && n == 3) {
                    raw.push_back({tick, true, (uint32_t(data[0]) << 16) | (uint32_t(data[1]) << 8) | data[2]});
                    ++song.tempo_changes;
                }
                running = 0;
            } else if (status == 0xf0 || status == 0xf7) {
                r.skip(read_vlq(r));
                ++song.sysex_events;
                running = 0;
            } else if (status >= 0xf0) {
                throw std::runtime_error("MIDI: Systemnachricht " + std::to_string(status) + " in einer Datei");
            } else {
                running = status;
                uint32_t msg = status;
                msg |= uint32_t(r.u8() & 0x7f) << 8;
                if (data_bytes(status) == 2) msg |= uint32_t(r.u8() & 0x7f) << 16;
                raw.push_back({tick, false, msg});
            }
        }
        all_ended = all_ended && ended;
        end_tick = (std::max)(end_tick, tick);
    }
    if (song.tracks == 0) throw std::runtime_error("MIDI: keine Spur");
    if (declared_tracks != song.tracks)
        throw std::runtime_error("MIDI: Kopf nennt " + std::to_string(declared_tracks) + " Spuren, gefunden " +
                                 std::to_string(song.tracks));
    song.end_marker = all_ended;
    song.length_ticks = end_tick;

    // Spuren zusammenführen; stabil, damit die Reihenfolge innerhalb eines Takts erhalten bleibt.
    std::stable_sort(raw.begin(), raw.end(), [](const Raw& a, const Raw& b) { return a.tick < b.tick; });

    // Takte in Sekunden: PPQN mit Tempo-Ereignissen, oder SMPTE (oberes Byte negativ = Bilder je Sekunde).
    const bool smpte = (song.division & 0x8000) != 0;
    double sec_per_tick = 0;
    if (smpte) {
        const int fps = -int(int8_t(song.division >> 8));
        const int tpf = song.division & 0xff;
        if (fps <= 0 || tpf <= 0) throw std::runtime_error("MIDI: SMPTE-Zeitbasis unplausibel");
        sec_per_tick = 1.0 / (double(fps) * tpf);
    } else {
        sec_per_tick = 500000.0 / 1e6 / song.division;
    }
    double time = 0;
    uint32_t last = 0;
    for (const Raw& e : raw) {
        time += double(e.tick - last) * sec_per_tick;
        last = e.tick;
        if (e.tempo) {
            if (!smpte && e.value > 0) sec_per_tick = double(e.value) / 1e6 / song.division;
        } else {
            song.events.push_back({time, e.tick, e.value});
        }
    }
    song.length_seconds = time + double(end_tick - last) * sec_per_tick;
    return song;
}

void MidiSequencer::reset_state() {
    for (uint8_t& v : channel_volume_) v = kDefaultChannelVolume;
    marks_.clear();
}

void MidiSequencer::begin(std::shared_ptr<const MidiSong> song, bool loop) {
    song_ = std::move(song);
    loop_ = loop;
    index_ = 0;
    time_ = 0;
    loops_done_ = 0;
    reset_state();
}

void MidiSequencer::start(std::shared_ptr<const MidiSong> song, bool loop, const Sink& out) {
    silence(out);
    next_.reset();
    begin(std::move(song), loop);
}

void MidiSequencer::queue(std::shared_ptr<const MidiSong> song, bool loop) {
    next_ = std::move(song);
    next_loop_ = loop;
}

void MidiSequencer::stop(const Sink& out) {
    silence(out);
    // Alle Noten aus (Controller 123) auf allen Kanälen, falls ein Synthesizer noch etwas hält.
    for (uint32_t ch = 0; ch < 16; ++ch) out(0xb0u | ch | (123u << 8));
    song_.reset();
    next_.reset();
    marks_.clear();
}

void MidiSequencer::send(uint32_t message, const Sink& out) {
    const uint8_t status = uint8_t(message);
    const uint8_t kind = status & 0xf0, ch = status & 0x0f;
    const uint8_t d1 = uint8_t(message >> 8) & 0x7f, d2 = uint8_t(message >> 16) & 0x7f;
    if (kind == 0x90 && d2 > 0)
        held_[ch][d1] = 1;
    else if (kind == 0x80 || kind == 0x90)
        held_[ch][d1] = 0;
    else if (kind == 0xb0 && d1 == 7) {
        channel_volume_[ch] = d2;
        const uint32_t scaled = uint32_t(std::lround(d2 * double(volume_)));
        message = status | (7u << 8) | ((std::min)(scaled, 127u) << 16);
    }
    out(message);
}

void MidiSequencer::silence(const Sink& out) {
    for (uint32_t ch = 0; ch < 16; ++ch)
        for (uint32_t key = 0; key < 128; ++key)
            if (held_[ch][key]) {
                out(0x80u | ch | (key << 8));
                held_[ch][key] = 0;
            }
}

void MidiSequencer::set_volume(float v, const Sink& out) {
    volume_ = (std::max)(0.0f, (std::min)(1.0f, v));
    if (!song_) return;
    for (uint32_t ch = 0; ch < 16; ++ch) {
        const uint32_t scaled = uint32_t(std::lround(channel_volume_[ch] * double(volume_)));
        out(0xb0u | ch | (7u << 8) | ((std::min)(scaled, 127u) << 16));
    }
}

void MidiSequencer::advance(double seconds, const Sink& out) {
    if (!song_) return;
    time_ += seconds;
    for (;;) {
        const std::vector<MidiEvent>& ev = song_->events;
        bool jumped = false;
        while (index_ < ev.size() && ev[index_].time <= time_) {
            const MidiEvent& e = ev[index_++];
            const uint8_t status = uint8_t(e.message);
            const uint8_t d1 = uint8_t(e.message >> 8), d2 = uint8_t(e.message >> 16);
            if ((status & 0xf0) == 0xb0 && d1 == 116) {  // FOR: Schleifenanfang, d2 = Wiederholungen (0 endlos)
                if (marks_.size() == 4) marks_.erase(marks_.begin());
                marks_.push_back({index_, e.time, d2});
                continue;
            }
            if ((status & 0xf0) == 0xb0 && d1 == 117) {  // NEXT/BREAK
                if (marks_.empty()) continue;
                if (d2 < 64) {
                    marks_.pop_back();
                    continue;
                }
                LoopMark& m = marks_.back();
                if (e.time - m.time < kShortestLoopSeconds) {
                    marks_.pop_back();
                    continue;
                }
                // NOLINTNEXTLINE(bugprone-inc-dec-in-conditions): || wertet erst links aus, 0 (endlos) wird nie gezählt
                const bool again = m.remaining == 0 || --m.remaining > 0;
                if (!again) {
                    marks_.pop_back();
                    continue;
                }
                const double overshoot = time_ - e.time;
                silence(out);
                index_ = m.index;
                time_ = m.time + overshoot;
                jumped = true;
                break;
            }
            send(e.message, out);
        }
        if (jumped) continue;
        if (index_ < ev.size() || time_ < song_->length_seconds) return;

        // Stückende erreicht.
        const double overshoot = time_ - song_->length_seconds;
        silence(out);
        if (loop_ && song_->length_seconds >= kShortestLoopSeconds) {
            index_ = 0;
            time_ = overshoot;
            marks_.clear();
            ++loops_done_;
        } else if (next_) {
            std::shared_ptr<const MidiSong> n = std::move(next_);
            next_.reset();
            begin(std::move(n), next_loop_);
            time_ = overshoot;
        } else {
            song_.reset();
            return;
        }
    }
}

}  // namespace gruntz
