#include "assets/png.h"

#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>

#include "re/inflate.h"

namespace gruntz {
namespace {

constexpr uint8_t kSignature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
constexpr uint32_t kMaxSide = 4096;
enum ColorType : uint8_t { Grey = 0, Rgb24 = 2, Indexed = 3, GreyAlpha = 4, Rgba32 = 6 };

uint32_t big_endian(ByteView v, size_t at) {
    return uint32_t(v[at]) << 24 | uint32_t(v[at + 1]) << 16 | uint32_t(v[at + 2]) << 8 | v[at + 3];
}

struct Chunks {
    ByteView header, palette, alpha;
    std::vector<uint8_t> packed;
};

Chunks read_chunks(ByteView data) {
    Chunks c;
    size_t at = sizeof(kSignature);
    while (at < data.size) {
        const uint32_t size = big_endian(data, at);
        const std::string kind = data.read_string(at + 4, 4);
        const ByteView body = data.sub(at + 8, size);
        if (kind == "IHDR") c.header = body;
        if (kind == "PLTE") c.palette = body;
        if (kind == "tRNS") c.alpha = body;
        if (kind == "IDAT") c.packed.insert(c.packed.end(), body.begin(), body.end());
        if (kind == "IEND") break;
        at += 12 + size_t(size);
    }
    if (c.header.size < 13) throw std::runtime_error("PNG: no header");
    return c;
}

size_t channels_of(uint8_t type) {
    switch (type) {
        case Grey:
        case Indexed:
            return 1;
        case GreyAlpha:
            return 2;
        case Rgb24:
            return 3;
        case Rgba32:
            return 4;
        default:
            throw std::runtime_error("PNG: unknown colour type");
    }
}

uint8_t paeth(int left, int up, int corner) {
    const int guess = left + up - corner;
    const int a = std::abs(guess - left), b = std::abs(guess - up), c = std::abs(guess - corner);
    return uint8_t(a <= b && a <= c ? left : b <= c ? up : corner);
}

uint8_t predicted(uint8_t filter, int left, int up, int corner) {
    switch (filter) {
        case 0:
            return 0;
        case 1:
            return uint8_t(left);
        case 2:
            return uint8_t(up);
        case 3:
            return uint8_t((left + up) / 2);
        case 4:
            return paeth(left, up, corner);
        default:
            throw std::runtime_error("PNG: unknown filter");
    }
}

// Rows of a filter byte and `stride` bytes each, to the plain bytes.
std::vector<uint8_t> unfiltered(const std::vector<uint8_t>& raw, size_t height, size_t stride, size_t channels) {
    if (raw.size() < height * (stride + 1)) throw std::runtime_error("PNG: picture data too short");
    std::vector<uint8_t> out(height * stride);
    for (size_t y = 0; y < height; ++y) {
        const uint8_t* const in = &raw[y * (stride + 1)];
        uint8_t* const row = &out[y * stride];
        const uint8_t* const above = y > 0 ? row - stride : nullptr;
        for (size_t x = 0; x < stride; ++x) {
            const int left = x >= channels ? row[x - channels] : 0;
            const int up = above ? above[x] : 0;
            const int corner = above && x >= channels ? above[x - channels] : 0;
            row[x] = uint8_t(in[x + 1] + predicted(in[0], left, up, corner));
        }
    }
    return out;
}

void put_pixel(uint8_t type, const uint8_t* in, const Chunks& c, uint8_t* out) {
    out[3] = 255;
    if (type == Indexed) {
        for (size_t i = 0; i < 3; ++i) out[i] = c.palette[size_t(in[0]) * 3 + i];
        if (in[0] < c.alpha.size) out[3] = c.alpha[in[0]];
    } else if (type == Grey || type == GreyAlpha) {
        out[0] = out[1] = out[2] = in[0];
        if (type == GreyAlpha) out[3] = in[1];
    } else {
        std::memcpy(out, in, type == Rgba32 ? 4 : 3);
    }
}

}  // namespace

bool is_png(ByteView data) {
    return data.size > sizeof(kSignature) && std::memcmp(data.data, kSignature, sizeof(kSignature)) == 0;
}

PngImage decode_png(ByteView data) {
    if (!is_png(data)) throw std::runtime_error("PNG: not a PNG file");
    const Chunks c = read_chunks(data);
    const uint32_t width = big_endian(c.header, 0), height = big_endian(c.header, 4);
    if (width == 0 || height == 0 || width > kMaxSide || height > kMaxSide)
        throw std::runtime_error("PNG: size must be 1 to 4096 pixels per side");
    if (c.header[8] != 8) throw std::runtime_error("PNG: only 8 bits per channel");
    if (c.header[12] != 0) throw std::runtime_error("PNG: interlaced pictures are not read");
    const uint8_t type = c.header[9];
    const size_t channels = channels_of(type), stride = width * channels;
    const std::vector<uint8_t> raw =
        re::zlib_decompress(ByteView{c.packed.data(), c.packed.size()}, height * (stride + 1), height * (stride + 1));
    const std::vector<uint8_t> plain = unfiltered(raw, height, stride, channels);
    PngImage out;
    out.width = int(width);
    out.height = int(height);
    out.rgba.resize(size_t(width) * height * 4);
    for (size_t i = 0; i < size_t(width) * height; ++i) put_pixel(type, &plain[i * channels], c, &out.rgba[i * 4]);
    return out;
}

}  // namespace gruntz
