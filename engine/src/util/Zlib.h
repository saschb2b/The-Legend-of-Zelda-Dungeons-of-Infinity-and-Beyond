// A small zlib writer: stretches that came up before become references to them, and everything is
// written with the fixed codes of RFC 1951. Saves are repetitive JSON, which shrinks to about a tenth.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace gm {

inline std::vector<uint8_t> zlibPack(const uint8_t* data, size_t size) {
    static constexpr int kLengths[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static constexpr int kLengthBits[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static constexpr int kReaches[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    constexpr size_t kWindow = 32768, kLongest = 258, kShortest = 3;
    constexpr int kTries = 64;

    std::vector<uint8_t> out = {0x78, 0x9C};
    uint32_t held = 0;
    int bits = 0;
    auto put = [&](uint32_t value, int count) {  // lowest bit first
        held |= value << bits;
        for (bits += count; bits >= 8; bits -= 8, held >>= 8) out.push_back(static_cast<uint8_t>(held));
    };
    auto code = [&](uint32_t value, int count) {  // Huffman codes go in highest bit first
        uint32_t turned = 0;
        for (int i = 0; i < count; i++) turned |= ((value >> i) & 1) << (count - 1 - i);
        put(turned, count);
    };
    auto symbol = [&](int s) {
        if (s < 144) code(0x30 + s, 8);
        else if (s < 256) code(0x190 + s - 144, 9);
        else if (s < 280) code(s - 256, 7);
        else code(0xC0 + s - 280, 8);
    };

    // The last place each three bytes were seen at, and the place before that one.
    std::vector<int64_t> last(1 << 15, -1), before(kWindow, -1);
    auto key = [&](size_t at) { return ((data[at] << 10) ^ (data[at + 1] << 5) ^ data[at + 2]) & 0x7FFF; };
    auto remember = [&](size_t at) {
        if (at + kShortest > size) return;
        before[at % kWindow] = last[key(at)];
        last[key(at)] = static_cast<int64_t>(at);
    };

    put(1, 1);  // the only block
    put(1, 2);  // with the fixed codes
    for (size_t at = 0; at < size;) {
        size_t best = 0, reach = 0;
        const size_t limit = std::min(kLongest, size - at);
        if (limit >= kShortest) {
            int64_t from = last[key(at)];
            for (int tries = 0; from >= 0 && at - static_cast<size_t>(from) <= kWindow && tries < kTries && best < limit; tries++) {
                size_t n = 0;
                while (n < limit && data[from + n] == data[at + n]) n++;
                if (n > best) best = n, reach = at - static_cast<size_t>(from);
                const int64_t next = before[from % kWindow];
                if (next >= from) break;  // that place in the ring belongs to a newer one
                from = next;
            }
        }
        if (best < kShortest) {
            symbol(data[at]);
            remember(at++);
            continue;
        }
        int l = 28, d = 29;
        while (kLengths[l] > static_cast<int>(best)) l--;
        while (kReaches[d] > static_cast<int>(reach)) d--;
        symbol(257 + l);
        put(static_cast<uint32_t>(best) - kLengths[l], kLengthBits[l]);
        code(d, 5);
        put(static_cast<uint32_t>(reach) - kReaches[d], d < 4 ? 0 : d / 2 - 1);
        for (size_t end = at + best; at < end;) remember(at++);
    }
    symbol(256);
    if (bits) put(0, 8 - bits);

    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < size; i++) {
        a = (a + data[i]) % 65521;
        b = (b + a) % 65521;
    }
    for (uint32_t half : {b, a}) {
        out.push_back(static_cast<uint8_t>(half >> 8));
        out.push_back(static_cast<uint8_t>(half));
    }
    return out;
}

}  // namespace gm
