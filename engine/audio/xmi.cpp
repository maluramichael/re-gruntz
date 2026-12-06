#include "audio/xmi.h"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace gruntz {
namespace {

struct Chunk {
    std::string id;
    ByteView body;
};

uint32_t be32(ByteView v, size_t o) {
    return (uint32_t(v[o]) << 24) | (uint32_t(v[o + 1]) << 16) | (uint32_t(v[o + 2]) << 8) | uint32_t(v[o + 3]);
}

// IFF-Blöcke hintereinander: 4 Zeichen Kennung, u32 big-endian Länge, Inhalt, auf gerade Länge aufgefüllt.
std::vector<Chunk> read_chunks(ByteView v) {
    std::vector<Chunk> out;
    size_t pos = 0;
    while (pos + 8 <= v.size) {
        Chunk c;
        c.id.assign(reinterpret_cast<const char*>(v.data + pos), 4);
        const uint32_t size = be32(v, pos + 4);
        if (size > v.size - pos - 8) throw std::runtime_error("XMI: Block \"" + c.id + "\" reicht über das Ende");
        c.body = v.sub(pos + 8, size);
        out.push_back(c);
        pos += 8 + size + (size & 1u);
    }
    return out;
}

bool form_type(const Chunk& c, const char* type) {
    return c.body.size >= 4 && std::memcmp(c.body.data, type, 4) == 0;
}

// Die FORM-XMID-Blöcke einer Datei (je einer pro Stück) und die Zahl aus INFO (0, wenn es keinen gibt).
std::vector<ByteView> find_sequences(ByteView xmi, size_t* info_count) {
    std::vector<ByteView> forms;
    *info_count = 0;
    for (const Chunk& top : read_chunks(xmi)) {
        if (top.id == "FORM" && form_type(top, "XDIR")) {
            for (const Chunk& c : read_chunks(top.body.from(4)))
                if (c.id == "INFO" && c.body.size >= 2) *info_count = c.body.read<uint16_t>(0);
        } else if (top.id == "CAT " && form_type(top, "XMID")) {
            for (const Chunk& c : read_chunks(top.body.from(4)))
                if (c.id == "FORM" && form_type(c, "XMID")) forms.push_back(c.body.from(4));
        } else if (top.id == "FORM" && form_type(top, "XMID")) {
            forms.push_back(top.body.from(4));  // Datei mit nur einem Stück ohne XDIR
        }
    }
    if (forms.empty()) throw std::runtime_error("XMI: kein FORM XMID gefunden");
    return forms;
}

// Standard-VLQ (MIDI): 7 Bit je Byte, oberstes Bit = es folgt noch eins. Höchstens 4 Byte.
uint32_t read_vlq(ByteReader& r) {
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) {
        const uint8_t b = r.u8();
        v = (v << 7) | (b & 0x7fu);
        if (!(b & 0x80)) return v;
    }
    throw std::runtime_error("XMI: VLQ länger als 4 Byte");
}

void put_vlq(std::vector<uint8_t>& out, uint32_t v) {
    uint8_t buf[5];
    int n = 0;
    buf[n++] = uint8_t(v & 0x7f);
    while (v >>= 7) buf[n++] = uint8_t(0x80 | (v & 0x7f));
    while (n) out.push_back(buf[--n]);
}

void put_be32(std::vector<uint8_t>& out, uint32_t v) {
    for (int i = 3; i >= 0; --i) out.push_back(uint8_t(v >> (8 * i)));
}

struct Event {
    uint32_t tick;
    std::vector<uint8_t> bytes;  // fertige SMF-Bytes ohne Zeitabstand
};

}  // namespace

size_t xmi_sequence_count(ByteView xmi) {
    size_t info = 0;
    return find_sequences(xmi, &info).size();
}

std::vector<uint8_t> xmi_to_smf(ByteView xmi, size_t sequence, XmiStats* stats_out) {
    size_t info_count = 0;
    const std::vector<ByteView> forms = find_sequences(xmi, &info_count);
    if (sequence >= forms.size())
        throw std::runtime_error("XMI: Stück " + std::to_string(sequence) + " gibt es nicht (" +
                                 std::to_string(forms.size()) + " vorhanden)");
    XmiStats st;
    st.sequences = forms.size();

    ByteView evnt;
    bool have_evnt = false;
    for (const Chunk& c : read_chunks(forms[sequence])) {
        if (c.id == "TIMB")
            st.has_timbres = true;
        else if (c.id == "RBRN")
            st.has_branches = true;
        else if (c.id == "EVNT") {
            evnt = c.body;
            have_evnt = true;
        }
    }
    if (!have_evnt) throw std::runtime_error("XMI: EVNT-Block fehlt");

    std::vector<Event> events;
    ByteReader r(evnt);
    uint32_t tick = 0, end_tick = 0;
    bool ended = false;
    while (r.remaining() > 0 && !ended) {
        uint8_t status = r.u8();
        // Pausen: alle Bytes unter 0x80 vor einem Status werden addiert (nicht wie VLQ verkettet).
        while (status < 0x80) {
            tick += status;
            if (r.remaining() == 0) {
                status = 0;
                break;
            }
            status = r.u8();
        }
        if (status < 0x80) break;  // Pause am Ende ohne Ereignis
        ++st.events;
        const uint8_t kind = status & 0xf0;
        switch (kind) {
            case 0x90: {
                const uint8_t key = r.u8(), vel = r.u8();
                uint32_t duration = read_vlq(r);
                if (vel == 0) {
                    // Note On mit Anschlag 0 ist ein Note Off (ScummVM verfährt genauso).
                    events.push_back({tick, {uint8_t(0x80 | (status & 0x0f)), key, 0x40}});
                    break;
                }
                // Dauer 0 würde die Note sofort wieder abschalten; wie ScummVM einen Takt lang spielen.
                duration = (std::max)(duration, 1u);
                events.push_back({tick, {status, key, vel}});
                events.push_back({tick + duration, {uint8_t(0x80 | (status & 0x0f)), key, 0x40}});
                end_tick = (std::max)(end_tick, tick + duration);
                ++st.notes;
                break;
            }
            case 0x80:
            case 0xa0:
            case 0xe0: {
                const uint8_t a = r.u8(), b = r.u8();
                events.push_back({tick, {status, a, b}});
                break;
            }
            case 0xb0: {
                const uint8_t ctrl = r.u8(), value = r.u8();
                if (ctrl == 116) ++st.loop_starts;
                if (ctrl == 117) ++st.loop_ends;
                events.push_back({tick, {status, ctrl, value}});
                break;
            }
            case 0xc0:
            case 0xd0:
                events.push_back({tick, {status, r.u8()}});
                break;
            default: {  // 0xF0
                if (status == 0xff) {
                    const uint8_t type = r.u8();
                    const uint32_t len = read_vlq(r);
                    ByteReader body(evnt.sub(r.pos(), len));
                    r.skip(len);
                    if (type == 0x2f) {
                        ended = true;
                        break;
                    }
                    if (type == 0x51) {
                        // Tempo: nur merken. Das Ergebnis bekommt einmal 500.000 µs am Anfang (siehe xmi.h).
                        if (len == 3 && st.xmi_tempo == 0) {
                            const uint32_t b0 = body.u8(), b1 = body.u8(), b2 = body.u8();
                            st.xmi_tempo = (b0 << 16) | (b1 << 8) | b2;
                        }
                        break;
                    }
                    Event e{tick, {0xff, type}};
                    put_vlq(e.bytes, len);
                    const ByteView data = evnt.sub(r.pos() - len, len);
                    e.bytes.insert(e.bytes.end(), data.begin(), data.end());
                    events.push_back(std::move(e));
                } else if (status == 0xf0 || status == 0xf7) {
                    const uint32_t len = read_vlq(r);
                    Event e{tick, {status}};
                    put_vlq(e.bytes, len);
                    const ByteView data = evnt.sub(r.pos(), len);
                    r.skip(len);
                    e.bytes.insert(e.bytes.end(), data.begin(), data.end());
                    events.push_back(std::move(e));
                } else {
                    throw std::runtime_error("XMI: unbekannter Status " + std::to_string(status) + " bei Byte " +
                                             std::to_string(r.pos() - 1));
                }
                break;
            }
        }
    }
    if (!ended) throw std::runtime_error("XMI: keine Endmarke (FF 2F) im EVNT-Block");
    end_tick = (std::max)(end_tick, tick);
    st.ticks = end_tick;

    // Nach Zeit ordnen; stabil, damit ein Note Off vor einem gleichzeitigen späteren Note On derselben
    // Taste bleibt (es wurde früher eingereiht).
    std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) { return a.tick < b.tick; });

    std::vector<uint8_t> track;
    track.reserve(events.size() * 4 + 16);
    // Tempo 500.000 µs je Viertel bei 60 PPQN = 120 Takte je Sekunde.
    const uint8_t tempo[] = {0x00,
                             0xff,
                             0x51,
                             0x03,
                             uint8_t((kXmiSmfTempo >> 16) & 0xff),
                             uint8_t((kXmiSmfTempo >> 8) & 0xff),
                             uint8_t(kXmiSmfTempo & 0xff)};
    track.insert(track.end(), tempo, tempo + sizeof(tempo));
    uint32_t last = 0;
    for (const Event& e : events) {
        put_vlq(track, e.tick - last);
        last = e.tick;
        track.insert(track.end(), e.bytes.begin(), e.bytes.end());
    }
    put_vlq(track, end_tick - last);
    track.push_back(0xff);
    track.push_back(0x2f);
    track.push_back(0x00);

    std::vector<uint8_t> smf;
    smf.reserve(track.size() + 22);
    const char mthd[] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1};
    smf.insert(smf.end(), mthd, mthd + sizeof(mthd));
    smf.push_back(uint8_t(kXmiSmfDivision >> 8));
    smf.push_back(uint8_t(kXmiSmfDivision));
    const char mtrk[] = {'M', 'T', 'r', 'k'};
    smf.insert(smf.end(), mtrk, mtrk + 4);
    put_be32(smf, uint32_t(track.size()));
    smf.insert(smf.end(), track.begin(), track.end());

    if (stats_out) *stats_out = st;
    return smf;
}

}  // namespace gruntz
