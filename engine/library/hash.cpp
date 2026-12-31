#include "library/hash.h"

#include <cmath>
#include <cstring>

namespace beyond {

namespace {

uint32_t rotated(uint32_t word, uint32_t bits) { return word << bits | word >> (32 - bits); }
uint32_t swapped(uint32_t word) { return rotated(word & 0x00FF00FF, 24) | rotated(word & 0xFF00FF00, 8); }

// Both work on blocks of 16 words. Behind the bytes comes a 1 bit, zeros, and in the last two words the number of bits. MD5
// begins a word with its lowest byte, SHA-1 with its highest.
template <typename Mix>
void for_each_block(Bytes bytes, bool lowest_first, Mix&& mix) {
    const size_t blocks = (bytes.size + 8) / 64 + 1;
    for (size_t block = 0; block < blocks; block++) {
        uint8_t raw[64] = {};
        const Bytes part = bytes.part(block * 64, 64);
        if (part.size > 0) memcpy(raw, part.data, part.size);
        if (part.size < 64 && bytes.size / 64 == block) raw[part.size] = 0x80;
        uint32_t words[16];
        memcpy(words, raw, sizeof words);
        if (lowest_first != kLittleEndian) {
            for (uint32_t& word : words) word = swapped(word);
        }
        if (block + 1 == blocks) {
            const uint64_t bits = uint64_t{bytes.size} * 8;
            words[lowest_first ? 14 : 15] = static_cast<uint32_t>(bits);
            words[lowest_first ? 15 : 14] = static_cast<uint32_t>(bits >> 32);
        }
        mix(words);
    }
}

std::string digits(const uint32_t* words, int count, bool lowest_first) {
    std::string text;
    for (int i = 0; i < count; i++) {
        const uint32_t word = lowest_first ? swapped(words[i]) : words[i];
        for (int shift = 28; shift >= 0; shift -= 4) text += "0123456789abcdef"[word >> shift & 15];
    }
    return text;
}

}  // namespace

std::string md5(Bytes bytes) {
    static constexpr uint8_t kTurns[4][4] = {{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
    uint32_t added[64];  // the RFC defines them by the sine
    for (int i = 0; i < 64; i++) added[i] = static_cast<uint32_t>(std::floor(std::fabs(std::sin(i + 1.0)) * 0x1p32));

    uint32_t state[4] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476};
    for_each_block(bytes, true, [&](const uint32_t* words) {
        uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
        for (uint32_t i = 0; i < 64; i++) {
            uint32_t mixed, word;
            switch (i / 16) {
                case 0: mixed = (b & c) | (~b & d), word = i; break;
                case 1: mixed = (b & d) | (c & ~d), word = 5 * i + 1; break;
                case 2: mixed = b ^ c ^ d, word = 3 * i + 5; break;
                default: mixed = c ^ (b | ~d), word = 7 * i; break;
            }
            const uint32_t sum = a + mixed + words[word % 16] + added[i];
            a = d, d = c, c = b;
            b += rotated(sum, kTurns[i / 16][i % 4]);
        }
        state[0] += a, state[1] += b, state[2] += c, state[3] += d;
    });
    return digits(state, 4, true);
}

std::string sha1(Bytes bytes) {
    uint32_t state[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    for_each_block(bytes, false, [&](const uint32_t* block) {
        uint32_t words[80];
        memcpy(words, block, 64);
        for (int i = 16; i < 80; i++) words[i] = rotated(words[i - 3] ^ words[i - 8] ^ words[i - 14] ^ words[i - 16], 1);
        uint32_t a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
        for (int i = 0; i < 80; i++) {
            uint32_t mixed;
            switch (i / 20) {
                case 0: mixed = ((b & c) | (~b & d)) + 0x5A827999; break;
                case 1: mixed = (b ^ c ^ d) + 0x6ED9EBA1; break;
                case 2: mixed = ((b & c) | (b & d) | (c & d)) + 0x8F1BBCDC; break;
                default: mixed = (b ^ c ^ d) + 0xCA62C1D6; break;
            }
            const uint32_t sum = rotated(a, 5) + mixed + e + words[i];
            e = d, d = c, c = rotated(b, 30), b = a, a = sum;
        }
        state[0] += a, state[1] += b, state[2] += c, state[3] += d, state[4] += e;
    });
    return digits(state, 5, false);
}

}  // namespace beyond
