// Written from the PNG specification of the W3C (second edition). Sections below are those of that text.
//
// A PNG file is a row of chunks, each with a name, its size and a checksum. The pixels stand in the IDAT chunks, together
// one zlib stream. In it every row of the picture begins with a byte that says how the row was filtered: its bytes are
// stored as differences from a guess, which packs better.
#include "core/png.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <utility>

#include "core/zip.h"
#if defined(__3DS__) && defined(BEYOND_SDL_FLAT)
#include "core/deflate.h"
#include "core/png_rows.h"
#include "core/unzip_stream.h"
#endif

namespace beyond {
namespace {

constexpr uint8_t kSignature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
constexpr uint32_t kLargest = 16384;  // pixels on a side. More than any texture has, it stops damaged files from asking for all memory

enum ColourType { kGrey = 0, kRgb = 2, kPalette = 3, kGreyAlpha = 4, kRgba = 6 };

size_t channels(int type) { return type == kRgba ? 4 : type == kRgb ? 3 : type == kGreyAlpha ? 2 : 1; }

constexpr uint32_t chunk_name(const char (&name)[5]) {
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i) value = value << 8 | static_cast<uint8_t>(name[i]);
    return value;
}

// PNG stores numbers with the highest byte first.
uint32_t big_u32(Bytes in, size_t at) {
    return uint32_t{in.u8(at)} << 24 | uint32_t{in.u8(at + 1)} << 16 | uint32_t{in.u8(at + 2)} << 8 | in.u8(at + 3);
}
void add_big_u32(std::vector<uint8_t>& out, uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(value >> shift));
}

struct Header {
    int width = 0, height = 0, type = 0;
};

// The first chunk, IHDR (11.2.2).
bool read_header(Bytes file, Header& header) {
    if (!file.has(0, 33) || memcmp(file.data, kSignature, 8) != 0) return false;
    if (big_u32(file, 8) != 13 || big_u32(file, 12) != chunk_name("IHDR") || big_u32(file, 29) != crc32(file.part(12, 17))) return false;
    const uint32_t width = big_u32(file, 16), height = big_u32(file, 20);
    const int depth = file.u8(24), type = file.u8(25);
    const bool known = type == kGrey || type == kRgb || type == kPalette || type == kGreyAlpha || type == kRgba;
    const bool plain = file.u8(26) == 0 && file.u8(27) == 0 && file.u8(28) == 0;  // kinds of packing, filters and interlacing
    if (width == 0 || height == 0 || width > kLargest || height > kLargest || depth != 8 || !known || !plain) return false;
    header = {static_cast<int>(width), static_cast<int>(height), type};
    return true;
}

// Turns the differences in a row back into values (9.2). Each byte was stored as the difference to a guess, which the filter
// makes from the same byte of the pixels to the left, above, and above to the left. `above` is the row before, already done.
bool unfilter(int filter, uint8_t* row, const uint8_t* above, size_t size, size_t step) {
    if (filter == 0) return true;  // almost all rows of the game's pictures
    if (filter > 4) return false;
    for (size_t i = 0; i < size; ++i) {
        const int left = i < step ? 0 : row[i - step], up = above[i], corner = i < step ? 0 : above[i - step];
        int guess = 0;
        if (filter == 1) {
            guess = left;
        } else if (filter == 2) {
            guess = up;
        } else if (filter == 3) {
            guess = (left + up) / 2;
        } else {  // whichever of the three is nearest to left + up - corner
            const int from_left = std::abs(up - corner), from_up = std::abs(left - corner), from_corner = std::abs(left + up - 2 * corner);
            guess = from_left <= from_up && from_left <= from_corner ? left : from_up <= from_corner ? up : corner;
        }
        row[i] = static_cast<uint8_t>(row[i] + guess);
    }
    return true;
}

struct Colour {
    uint8_t red = 0, green = 0, blue = 0, alpha = 255;
};

// Turns a row of another type into RGBA. `transparent` is the one value that tRNS makes invisible, or no value at all.
void convert(int type, const uint8_t* in, uint8_t* out, size_t width, const Colour* palette, const uint16_t* transparent) {
    if (type == kPalette) {
        for (size_t x = 0; x < width; ++x) memcpy(out + 4 * x, &palette[in[x]], 4);
    } else if (type == kRgb) {
        for (size_t x = 0; x < width; ++x, in += 3) {
            const bool hidden = in[0] == transparent[0] && in[1] == transparent[1] && in[2] == transparent[2];
            const Colour colour = {in[0], in[1], in[2], static_cast<uint8_t>(hidden ? 0 : 255)};
            memcpy(out + 4 * x, &colour, 4);
        }
    } else {
        const size_t step = channels(type);
        for (size_t x = 0; x < width; ++x, in += step) {
            const uint8_t alpha = type == kGreyAlpha ? in[1] : in[0] == transparent[0] ? uint8_t{0} : uint8_t{255};
            const Colour colour = {in[0], in[0], in[0], alpha};
            memcpy(out + 4 * x, &colour, 4);
        }
    }
}

}  // namespace

bool read_png_size(Bytes file, int& width, int& height) {
    Header header;
    if (!read_header(file, header)) return false;
    width = header.width;
    height = header.height;
    return true;
}

static bool read_chunks(Bytes file, const Header& header, Colour* palette, uint16_t* transparent, Bytes& packed, std::vector<uint8_t>& joined) {
    for (size_t at = 33;;) {
        const size_t size = big_u32(file, at);
        const uint32_t name = big_u32(file, at + 4);
        if (!file.has(at, 12) || !file.has(at + 12, size)) return false;
        const Bytes data = file.part(at + 8, size);
        if (name == chunk_name("IEND")) break;
        if (name == chunk_name("IDAT")) {  // its checksum is not needed, the zlib stream has one
            if (packed.size == 0) {
                packed = data;
            } else {
                if (joined.empty()) joined.assign(packed.data, packed.data + packed.size);
                joined.insert(joined.end(), data.data, data.data + data.size);
                packed = {joined.data(), joined.size()};
            }
        } else if (name == chunk_name("PLTE") || name == chunk_name("tRNS")) {
            if (big_u32(file, at + 8 + size) != crc32(file.part(at + 4, size + 4))) return false;
            if (name == chunk_name("PLTE")) {
                for (size_t i = 0; i < std::min<size_t>(size / 3, 256); ++i) {
                    palette[i] = {data.data[3 * i], data.data[3 * i + 1], data.data[3 * i + 2], palette[i].alpha};
                }
            } else if (header.type == kPalette) {
                for (size_t i = 0; i < std::min<size_t>(size, 256); ++i) palette[i].alpha = data.data[i];
            } else {
                for (size_t i = 0; i < std::min<size_t>(size / 2, 3); ++i) {
                    transparent[i] = static_cast<uint16_t>(data.data[2 * i] << 8 | data.data[2 * i + 1]);
                }
            }
        }
        at += 12 + size;
    }

    return true;
}

#if defined(__3DS__) && defined(BEYOND_SDL_FLAT)
bool read_png_rows(Bytes file, int width, int height, void* target, bool (*take)(void*, int, Bytes)) {
    Header header;
    if (!read_header(file, header) || header.width != width || header.height != height) return false;
    Colour palette[256];
    uint16_t transparent[3] = {256, 256, 256};
    Bytes packed;
    std::vector<uint8_t> joined;
    if (!read_chunks(file, header, palette, transparent, packed, joined) || packed.size < 6) return false;
    // UnzipStream takes raw DEFLATE. Check the surrounding zlib header and checksum as unzip does.
    const int method = packed.u8(0), flags = packed.u8(1);
    if ((method & 15) != 8 || method >> 4 > 7 || (method << 8 | flags) % 31 || (flags & 0x20)) return false;
    Bytes input = packed.part(2, packed.size - 6);
    UnzipStream stream(input.size);
    const size_t across = static_cast<size_t>(width), step = channels(header.type), stride = across * step;
    std::vector<uint8_t> row(stride + 1), above(stride + 1), converted(header.type == kRgba ? 0 : across * 4);
    int y = 0;
    size_t used = 0;
    uint32_t sum = 1;
    while (!stream.ended()) {
        Bytes piece = stream.next(input);
        if (stream.damaged() || (!piece.size && !stream.ended())) return false;
        sum = deflate::adler32(piece, sum);
        while (piece.size) {
            if (y == height) return false;
            const size_t count = std::min(row.size() - used, piece.size);
            memcpy(row.data() + used, piece.data, count);
            piece = piece.part(count, piece.size);
            used += count;
            if (used < row.size()) continue;
            uint8_t* here = row.data() + 1;
            if (!unfilter(row[0], here, above.data() + 1, stride, step)) return false;
            if (!converted.empty()) convert(header.type, here, converted.data(), across, palette, transparent);
            if (!take(target, y, {converted.empty() ? here : converted.data(), across * 4})) return false;
            above.swap(row);
            ++y;
            used = 0;
        }
    }
    return y == height && used == 0 && sum == big_u32(packed, packed.size - 4);
}
#endif

bool read_png(Bytes file, Pixels& picture) {
    Header header;
    if (!read_header(file, header)) return false;
    Colour palette[256];
    uint16_t transparent[3] = {256, 256, 256};
    Bytes packed;
    std::vector<uint8_t> joined;
    if (!read_chunks(file, header, palette, transparent, packed, joined)) return false;
    const size_t width = static_cast<size_t>(header.width), height = static_cast<size_t>(header.height);
    const size_t step = channels(header.type), row = width * step;
    std::vector<uint8_t> values;
    if (!unzip(packed, values, (row + 1) * height)) return false;
    picture.width = header.width;
    picture.height = header.height;
    // An RGBA row only has to lose its filter byte. Compact it into the same allocation. On 3DS a second full
    // copy of the largest sheet (nine million bytes) can exhaust the heap before the first room is drawn.
    const bool rgba = header.type == kRgba;
    if (!rgba) picture.rgba.resize(4 * width * height);
    const std::vector<uint8_t> nothing(row, 0);
    const uint8_t* above = nothing.data();
    for (size_t y = 0; y < height; ++y) {
        uint8_t* here = values.data() + y * (row + 1) + 1;
        if (!unfilter(here[-1], here, above, row, step)) return false;
        if (rgba) {
            uint8_t* to = values.data() + y * row;
            memmove(to, here, row);
            above = to;
        } else {
            convert(header.type, here, picture.rgba.data() + 4 * width * y, width, palette, transparent);
            above = here;
        }
    }
    if (rgba) {
        values.resize(row * height);
        picture.rgba = std::move(values);
    }
    return true;
}

static void add_chunk(std::vector<uint8_t>& out, uint32_t name, const std::vector<uint8_t>& data) {
    add_big_u32(out, static_cast<uint32_t>(data.size()));
    const size_t start = out.size();
    add_big_u32(out, name);
    out.insert(out.end(), data.begin(), data.end());
    add_big_u32(out, crc32({out.data() + start, out.size() - start}));
}

static std::vector<uint8_t> begin_png(int width, int height, int depth, int type) {
    std::vector<uint8_t> out(kSignature, kSignature + 8), header;
    add_big_u32(header, static_cast<uint32_t>(width));
    add_big_u32(header, static_cast<uint32_t>(height));
    for (const int value : {depth, type, 0, 0, 0}) header.push_back(static_cast<uint8_t>(value));
    add_chunk(out, chunk_name("IHDR"), header);
    return out;
}

std::vector<uint8_t> write_png(const WidePixels& picture, Packing packing) {
    const size_t width = static_cast<size_t>(picture.width), height = static_cast<size_t>(picture.height), row = 6 * width;
    if (picture.width <= 0 || picture.height <= 0 || picture.rgb.size() != 3 * width * height) return {};
    std::vector<uint8_t> values;
    values.reserve((row + 1) * height);
    for (size_t i = 0; i < picture.rgb.size(); ++i) {
        if (i % (3 * width) == 0) values.push_back(0);  // no filter
        values.push_back(static_cast<uint8_t>(picture.rgb[i] >> 8));
        values.push_back(static_cast<uint8_t>(picture.rgb[i]));
    }
    std::vector<uint8_t> out = begin_png(picture.width, picture.height, 16, kRgb);
    add_chunk(out, chunk_name("cICP"), {9, 16, 0, 1});  // BT.2020, PQ, red, green and blue as they are, from nothing to all (third edition, 11.3.2.6)
    add_chunk(out, chunk_name("IDAT"), zip({values.data(), values.size()}, packing));
    add_chunk(out, chunk_name("IEND"), {});
    return out;
}

std::vector<uint8_t> write_png(const Pixels& picture, Packing packing) {
    const size_t width = static_cast<size_t>(picture.width), height = static_cast<size_t>(picture.height);
    if (picture.width <= 0 || picture.height <= 0 || picture.rgba.size() != 4 * width * height) return {};
    bool opaque = true;
    for (size_t i = 3; i < picture.rgba.size(); i += 4) opaque = opaque && picture.rgba[i] == 255;
    const size_t step = opaque ? 3 : 4, row = width * step;

    // No filters: they are made for photos. Pixel art repeats itself, and with filters it became a third larger.
    std::vector<uint8_t> values((row + 1) * height);
    for (size_t y = 0; y < height; ++y) {
        const uint8_t* from = picture.rgba.data() + 4 * width * y;
        uint8_t* to = values.data() + (row + 1) * y + 1;
        for (size_t x = 0; x < width; ++x) memcpy(to + step * x, from + 4 * x, step);
    }

    std::vector<uint8_t> out = begin_png(picture.width, picture.height, 8, opaque ? kRgb : kRgba);
    add_chunk(out, chunk_name("IDAT"), zip({values.data(), values.size()}, packing));
    add_chunk(out, chunk_name("IEND"), {});
    return out;
}

}  // namespace beyond
