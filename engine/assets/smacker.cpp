#include "assets/smacker.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace gruntz {

namespace {

// 25 minutes of 22 kHz stereo; the films of the game are far shorter.
constexpr size_t kMaxAudioSamples = size_t(1) << 26;

uint32_t le32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

// Bitleser, niederwertiges Bit zuerst (Smacker).
class Bits {
public:
    Bits(const uint8_t* p, size_t size) : p_(p), size_(size) {}
    uint32_t bit() {
        if (pos_ >= size_ * 8) {
            ++over_;
            return 0;
        }
        const uint32_t b = (p_[pos_ >> 3] >> (pos_ & 7)) & 1;
        ++pos_;
        return b;
    }
    uint32_t bits(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; ++i) v |= bit() << i;
        return v;
    }
    bool overrun() const { return over_ > 0; }

private:
    const uint8_t* p_;
    size_t size_;
    size_t pos_ = 0;
    size_t over_ = 0;
};

// Kleiner Baum (8-Bit-Werte): Knoten in einem Feld, Blatt mit Wert. Leer: liefert 0 ohne Bits zu lesen.
struct SmallTree {
    struct Node {
        int child[2] = {-1, -1};
        uint8_t value = 0;
    };
    std::vector<Node> nodes;

    int build(Bits& b, int depth) {
        if (depth > 256) throw std::runtime_error("Smacker: Baum zu tief");
        const int i = int(nodes.size());
        nodes.emplace_back();
        if (b.bit()) {
            const int l = build(b, depth + 1);
            nodes[size_t(i)].child[0] = l;
            const int r = build(b, depth + 1);
            nodes[size_t(i)].child[1] = r;
        } else {
            nodes[size_t(i)].value = uint8_t(b.bits(8));
        }
        return i;
    }
    // Vorhandensein-Bit, Baum, abschließendes Bit.
    void read(Bits& b) {
        if (!b.bit()) return;
        build(b, 0);
        b.bit();
    }
    uint8_t decode(Bits& b) const {
        if (nodes.empty()) return 0;
        int i = 0;
        for (int guard = 0; nodes[size_t(i)].child[0] >= 0 && guard < 256; ++guard) i = nodes[size_t(i)].child[b.bit()];
        return nodes[size_t(i)].value;
    }
};

}  // namespace

// Großer Baum (16-Bit-Werte, Blätter aus zwei kleinen Bäumen) mit drei "zuletzt"-Blättern: die Escape-Werte im Kopf
// markieren Blätter, die den zuletzt dekodierten Wert liefern (Cache aus drei Werten, je Bild zurückgesetzt).
struct SmackerVideo::Tree {
    struct Node {
        int child[2] = {-1, -1};
        int value = 0;  // Wert oder bei einem Cache-Blatt -1 - Index (0..2)
    };
    std::vector<Node> nodes;
    int last[3] = {0, 0, 0};
    bool empty = true;

    // Blatt, das gerade den Cache-Platz k hält (-1: keins). Wie die Formatbeschreibung: ein Blatt mit dem Escape-Wert
    // k wird Cache-Blatt k; trifft ein späteres Blatt denselben Escape-Wert, übernimmt es den Platz und das frühere
    // liefert 0. Die Escapes werden der Reihe nach geprüft (0 vor 1 vor 2).
    int cache_leaf[3] = {-1, -1, -1};

    int build(Bits& b, const SmallTree& lo, const SmallTree& hi, const uint32_t esc[3], int depth) {
        if (depth > 256) throw std::runtime_error("Smacker: großer Baum zu tief");
        const int i = int(nodes.size());
        nodes.emplace_back();
        if (b.bit()) {
            const int l = build(b, lo, hi, esc, depth + 1);
            nodes[size_t(i)].child[0] = l;
            const int r = build(b, lo, hi, esc, depth + 1);
            nodes[size_t(i)].child[1] = r;
        } else {
            // Erst das niedrige, dann das hohe Byte (getrennt: in "a | b" ist die Reihenfolge nicht festgelegt).
            const uint32_t low = lo.decode(b);
            const uint32_t v = low | uint32_t(hi.decode(b)) << 8;
            int value = int(v);
            for (int k = 0; k < 3; ++k)
                if (v == esc[k]) {
                    if (cache_leaf[k] >= 0) nodes[size_t(cache_leaf[k])].value = 0;
                    cache_leaf[k] = i;
                    value = -1 - k;
                    break;
                }
            nodes[size_t(i)].value = value;
        }
        return i;
    }
    void read(Bits& b) {
        if (!b.bit()) return;  // Baum fehlt: liefert immer 0
        SmallTree lo, hi;
        lo.read(b);
        hi.read(b);
        uint32_t esc[3];
        for (uint32_t& e : esc) e = b.bits(16);
        build(b, lo, hi, esc, 0);
        b.bit();
        empty = false;
    }
    void reset() { last[0] = last[1] = last[2] = 0; }
    int decode(Bits& b) {
        if (empty) return 0;
        int i = 0;
        for (int guard = 0; nodes[size_t(i)].child[0] >= 0 && guard < 512; ++guard) i = nodes[size_t(i)].child[b.bit()];
        const int raw = nodes[size_t(i)].value;
        const int v = raw >= 0 ? raw : last[-1 - raw];
        if (v != last[0]) {
            last[2] = last[1];
            last[1] = last[0];
            last[0] = v;
        }
        return v;
    }
};

SmackerVideo::SmackerVideo(ByteView data) : data_(data) {
    const uint8_t* p = data.data;
    if (data.size < 104 || std::memcmp(p, "SMK", 3) != 0 || (p[3] != '2' && p[3] != '4'))
        throw std::runtime_error("Smacker: kein SMK2/SMK4-Kopf");
    v4_ = p[3] == '4';
    width_ = int(le32(p + 4));
    height_ = int(le32(p + 8));
    frames_ = int(le32(p + 12));
    const int32_t rate = int32_t(le32(p + 16));
    frame_ms_ = rate > 0 ? rate : rate < 0 ? -double(rate) / 100.0 : 100.0;
    const uint32_t flags = le32(p + 20);
    const uint32_t trees_size = le32(p + 52);
    audio_rate_ = le32(p + 72);
    if (width_ <= 0 || height_ <= 0 || width_ > 4096 || height_ > 4096 || frames_ <= 0 || frames_ > 100000)
        throw std::runtime_error("Smacker: unplausibler Kopf");
    const int nf = frames_ + ((flags & 1) ? 1 : 0);  // Ringbild
    size_t at = 104;
    if (data.size - at < size_t(nf) * 5 || data.size - at - size_t(nf) * 5 < trees_size)
        throw std::runtime_error("Smacker: Kopf abgeschnitten");
    for (int i = 0; i < nf; ++i) frame_sizes_.push_back(le32(p + at + size_t(i) * 4));
    at += size_t(nf) * 4;
    for (int i = 0; i < nf; ++i) frame_types_.push_back(p[at + size_t(i)]);
    at += size_t(nf);
    Bits b(p + at, trees_size);
    mmap_ = std::make_unique<Tree>();
    mclr_ = std::make_unique<Tree>();
    full_ = std::make_unique<Tree>();
    type_ = std::make_unique<Tree>();
    mmap_->read(b);
    mclr_->read(b);
    full_->read(b);
    type_->read(b);
    first_frame_ = at + trees_size;
    uint64_t total = first_frame_;
    for (uint32_t s : frame_sizes_) total += s & ~3u;
    total_size_ = size_t((std::min)(total, uint64_t(data.size)));
    pos_ = first_frame_;
    pixels_.assign(size_t(width_) * size_t(height_), 0);
}

SmackerVideo::~SmackerVideo() = default;

void SmackerVideo::decode_palette(const uint8_t* p, size_t size) {
    // Bytes nach dem Längenbyte: 0x80|n überspringt n+1 Einträge, 0x40|n kopiert n+1 Einträge ab einem Index der
    // alten Palette, sonst neue Farbe aus drei 6-Bit-Werten.
    uint32_t old[256];
    std::memcpy(old, palette_, sizeof(old));
    // 6 auf 8 Bit wie die Tabelle der Formatbeschreibung: (v << 2) | (v >> 4), also 13 -> 0x34, 16 -> 0x41.
    auto expand = [](uint8_t v) { return uint32_t(((v & 0x3F) << 2) | ((v & 0x3F) >> 4)); };
    size_t i = 0;
    int n = 0;
    while (n < 256 && i < size) {
        const uint8_t t = p[i++];
        if (t & 0x80) {
            n += (t & 0x7F) + 1;
        } else if (t & 0x40) {
            if (i >= size) break;
            int off = p[i++];
            int j = (t & 0x3F) + 1;
            while (j-- > 0 && n < 256 && off < 256) palette_[n++] = old[off++];
        } else {
            if (i + 2 > size) break;
            const uint32_t r = expand(t), g = expand(p[i]), bl = expand(p[i + 1]);
            i += 2;
            palette_[n++] = r << 16 | g << 8 | bl;
        }
    }
}

void SmackerVideo::decode_video(const uint8_t* p, size_t size) {
    static const int kRuns[64] = {1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12,  13,  14,  15,   16,
                                  17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28,  29,  30,  31,   32,
                                  33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44,  45,  46,  47,   48,
                                  49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 128, 256, 512, 1024, 2048};
    Bits b(p, size);
    mmap_->reset();
    mclr_->reset();
    full_->reset();
    type_->reset();
    const int bw = width_ / 4, bh = height_ / 4, blocks = bw * bh;
    const size_t stride = size_t(width_);
    int blk = 0;
    while (blk < blocks && !b.overrun()) {
        const int type = type_->decode(b);
        int run = kRuns[(type >> 2) & 0x3F];
        // NOLINTNEXTLINE(bugprone-switch-missing-default-case): 0 bis 3 sind alle behandelt
        switch (type & 3) {
            case 0:  // MONO: zwei Farben, 16-Bit-Maske
                while (run-- > 0 && blk < blocks) {
                    const int clr = mclr_->decode(b);
                    int map = mmap_->decode(b);
                    uint8_t* out = &pixels_[size_t(blk / bw) * stride * 4 + size_t(blk % bw) * 4];
                    const uint8_t hi = uint8_t(clr >> 8), lo = uint8_t(clr);
                    for (int y = 0; y < 4; ++y, out += stride, map >>= 4)
                        for (int x = 0; x < 4; ++x) out[x] = (map >> x) & 1 ? hi : lo;
                    ++blk;
                }
                break;
            case 1: {  // FULL: 16 Pixel einzeln (SMK4 auch doppelt)
                int mode = 0;
                if (v4_) {
                    if (b.bit())
                        mode = 1;
                    else if (b.bit())
                        mode = 2;
                }
                while (run-- > 0 && blk < blocks) {
                    uint8_t* out = &pixels_[size_t(blk / bw) * stride * 4 + size_t(blk % bw) * 4];
                    if (mode == 0) {
                        for (int y = 0; y < 4; ++y, out += stride) {
                            int pix = full_->decode(b);
                            out[2] = uint8_t(pix);
                            out[3] = uint8_t(pix >> 8);
                            pix = full_->decode(b);
                            out[0] = uint8_t(pix);
                            out[1] = uint8_t(pix >> 8);
                        }
                    } else if (mode == 1) {
                        for (int y = 0; y < 2; ++y) {
                            const int pix = full_->decode(b);
                            for (int r = 0; r < 2; ++r, out += stride) {
                                out[0] = out[1] = uint8_t(pix);
                                out[2] = out[3] = uint8_t(pix >> 8);
                            }
                        }
                    } else {
                        for (int y = 0; y < 2; ++y) {
                            const int pix2 = full_->decode(b), pix1 = full_->decode(b);
                            for (int r = 0; r < 2; ++r, out += stride) {
                                out[0] = uint8_t(pix1);
                                out[1] = uint8_t(pix1 >> 8);
                                out[2] = uint8_t(pix2);
                                out[3] = uint8_t(pix2 >> 8);
                            }
                        }
                    }
                    ++blk;
                }
                break;
            }
            case 2:  // SKIP: Block bleibt aus dem vorigen Bild
                blk += run;
                break;
            case 3: {  // FILL: eine Farbe
                const uint8_t col = uint8_t(type >> 8);
                while (run-- > 0 && blk < blocks) {
                    uint8_t* out = &pixels_[size_t(blk / bw) * stride * 4 + size_t(blk % bw) * 4];
                    for (int y = 0; y < 4; ++y, out += stride) std::memset(out, col, 4);
                    ++blk;
                }
                break;
            }
        }
    }
}

bool SmackerVideo::next_frame() {
    if (current_ + 1 >= frames_) return false;
    ++current_;
    const size_t size = frame_sizes_[size_t(current_)] & ~3u;
    if (size > data_.size - pos_) return false;
    if (size == 0) return true;  // the picture before stays
    const uint8_t* p = data_.data + pos_;
    const uint8_t type = frame_types_[size_t(current_)];
    size_t at = 0;
    if (type & 1) {
        const size_t len = size_t(p[0]) * 4;
        if (len > size) throw std::runtime_error("Smacker: Palette zu lang");
        decode_palette(p + 1, len > 0 ? len - 1 : 0);
        at = len;
    }
    for (int t = 0; t < 7; ++t)
        if (type & (2 << t)) {
            if (at + 4 > size) throw std::runtime_error("Smacker: Tonblock abgeschnitten");
            const uint32_t len = le32(p + at);
            if (len > size - at) throw std::runtime_error("Smacker: Tonblock länger als sein Bild");
            at += len;
        }
    if (at < size) decode_video(p + at, size - at);
    pos_ += size;
    return true;
}

std::vector<int16_t> SmackerVideo::decode_audio(int& rate, int& channels) const {
    std::vector<int16_t> out;
    rate = int(audio_rate_ & 0xFFFFFF);
    const bool present = (audio_rate_ & 0x40000000u) != 0, compressed = (audio_rate_ & 0x80000000u) != 0;
    const bool bits16 = (audio_rate_ & 0x20000000u) != 0, stereo = (audio_rate_ & 0x10000000u) != 0;
    channels = stereo ? 2 : 1;
    if (!present || rate <= 0) return out;
    size_t pos = first_frame_;
    for (size_t f = 0; f < size_t(frames_); ++f) {
        const size_t size = frame_sizes_[f] & ~3u;
        if (size > data_.size - pos) break;
        if (size == 0) continue;
        const uint8_t* p = data_.data + pos;
        size_t at = 0;
        if (frame_types_[f] & 1) at = size_t(p[0]) * 4;
        if ((frame_types_[f] & 2) && at + 8 <= size) {
            const uint32_t len = le32(p + at);
            if (len > size - at) throw std::runtime_error("Smacker: Tonblock länger als sein Bild");
            const uint8_t* a = p + at + 4;
            const size_t alen = len >= 4 ? len - 4 : 0;
            const size_t bytes = compressed && alen >= 4 ? le32(a) : alen;
            if (bytes > kMaxAudioSamples - out.size()) throw std::runtime_error("Smacker: Ton unplausibel lang");
            if (!compressed) {
                if (bits16)
                    for (size_t i = 0; i + 1 < alen; i += 2) out.push_back(int16_t(a[i] | a[i + 1] << 8));
                else
                    for (size_t i = 0; i < alen; ++i) out.push_back(int16_t((int(a[i]) - 128) * 256));
            } else if (alen >= 4) {
                // Komprimiert: u32 entpackte Länge in Byte, dann Bitstrom: Daten-, Stereo-, 16-Bit-Flag, je Kanal (und
                // bei 16 Bit je Byte) ein kleiner Baum, Startwerte, dann Differenzen.
                const size_t unpacked = bytes;
                Bits b(a + 4, alen - 4);
                if (b.bit()) {
                    const bool st = b.bit() != 0, b16 = b.bit() != 0;
                    SmallTree tr[4];
                    const int ntrees = 1 << ((b16 ? 1 : 0) + (st ? 1 : 0));
                    for (int i = 0; i < ntrees; ++i) tr[i].read(b);
                    if (b16) {
                        int pred[2] = {0, 0};
                        for (int c = st ? 1 : 0; c >= 0; --c) {
                            const uint32_t v = b.bits(16);
                            pred[c] = int16_t(((v & 0xFF) << 8) | (v >> 8));
                        }
                        const size_t n = unpacked / 2;
                        size_t i = 0;
                        for (; i <= size_t(st ? 1 : 0) && i < n; ++i) out.push_back(int16_t(pred[i]));
                        for (; i < n; ++i) {
                            const int c = (st && (i & 1)) ? 1 : 0;
                            const int lo = tr[c * 2].decode(b), hi = tr[c * 2 + 1].decode(b);
                            pred[c] = int16_t(pred[c] + int16_t(lo | hi << 8));
                            out.push_back(int16_t(pred[c]));
                        }
                    } else {
                        int pred[2] = {0, 0};
                        for (int c = st ? 1 : 0; c >= 0; --c) pred[c] = int(b.bits(8));
                        size_t i = 0;
                        for (; i <= size_t(st ? 1 : 0) && i < unpacked; ++i)
                            out.push_back(int16_t((pred[i] - 128) * 256));
                        for (; i < unpacked; ++i) {
                            const int c = (st && (i & 1)) ? 1 : 0;
                            pred[c] = uint8_t(pred[c] + int8_t(tr[c].decode(b)));
                            out.push_back(int16_t((pred[c] - 128) * 256));
                        }
                    }
                }
            }
        }
        pos += size;
    }
    return out;
}

std::vector<size_t> find_smacker_movies(ByteView data) {
    std::vector<size_t> out;
    size_t pos = 0;
    while (pos + 104 <= data.size) {
        const void* hit = nullptr;
        for (size_t i = pos; i + 4 <= data.size; ++i)
            if (data.data[i] == 'S' && data.data[i + 1] == 'M' && data.data[i + 2] == 'K' &&
                (data.data[i + 3] == '2' || data.data[i + 3] == '4')) {
                hit = data.data + i;
                break;
            }
        if (!hit) break;
        const size_t at = size_t(static_cast<const uint8_t*>(hit) - data.data);
        try {
            const SmackerVideo v(ByteView{data.data + at, data.size - at});
            out.push_back(at);
            pos = at + v.total_size();
        } catch (const std::exception&) {
            pos = at + 4;  // zufällig "SMK2" in Daten: weitersuchen
        }
    }
    return out;
}

}  // namespace gruntz
