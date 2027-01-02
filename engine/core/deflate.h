// What zip.cpp and unzip.cpp share: the numbers of RFC 1951, "deflate". Sections in the comments of all three are those of
// RFC 1951. RFC 1950 describes the few bytes around it that make a zlib stream.
//
// Packed data is a row of symbols. A symbol is a byte, the end of a block, or the length of a piece that repeats earlier
// output. After a length comes a second symbol for the distance to that piece. Each block has a Huffman code for either.
#pragma once

#include <algorithm>
#include <cstdint>

#include "core/bytes.h"

namespace beyond::deflate {

constexpr int kEndSymbol = 256;           // 0 to 255 are bytes, from 257 on lengths
constexpr int kLengthSymbols = 286;       // with the bytes and the end
constexpr int kDistanceSymbols = 30;
constexpr int kLongestCode = 15;          // bits
constexpr size_t kLongestMatch = 258;     // bytes
constexpr size_t kWindow = 32768;         // the largest distance

// The smallest length or distance that a symbol stands for, and how many bits after it are added to that (3.2.5).
struct Range {
    uint16_t first;
    uint8_t extra;
};
constexpr Range kLengths[kLengthSymbols - kEndSymbol - 1] = {
    {3, 0},  {4, 0},  {5, 0},  {6, 0},  {7, 0},  {8, 0},  {9, 0},   {10, 0},  {11, 1},  {13, 1},
    {15, 1}, {17, 1}, {19, 2}, {23, 2}, {27, 2}, {31, 2}, {35, 3},  {43, 3},  {51, 3},  {59, 3},
    {67, 4}, {83, 4}, {99, 4}, {115, 4}, {131, 5}, {163, 5}, {195, 5}, {227, 5}, {258, 0}};
constexpr Range kDistances[kDistanceSymbols] = {
    {1, 0},    {2, 0},    {3, 0},     {4, 0},     {5, 1},     {7, 1},     {9, 2},     {13, 2},     {17, 3},     {25, 3},
    {33, 4},   {49, 4},   {65, 5},    {97, 5},    {129, 6},   {193, 6},   {257, 7},   {385, 7},    {513, 8},    {769, 8},
    {1025, 9}, {1537, 9}, {2049, 10}, {3073, 10}, {4097, 11}, {6145, 11}, {8193, 12}, {12289, 12}, {16385, 13}, {24577, 13}};

// A block sends the lengths of its codes with a third code. The lengths of that one come in this order (3.2.7).
constexpr int kOrderCount = 19;
constexpr uint8_t kOrder[kOrderCount] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

// The code that needs no description in the block (3.2.6): the lengths of its codes for bytes, end and lengths.
constexpr uint8_t fixed_length(int symbol) { return symbol < 144 ? 8 : symbol < 256 ? 9 : symbol < 280 ? 7 : 8; }

// Huffman codes start with their highest bit, everything else in the stream with its lowest.
constexpr uint32_t reversed(uint32_t code, int bits) {
    code = (code & 0x5555) << 1 | (code >> 1 & 0x5555);
    code = (code & 0x3333) << 2 | (code >> 2 & 0x3333);
    code = (code & 0x0F0F) << 4 | (code >> 4 & 0x0F0F);
    code = (code & 0x00FF) << 8 | code >> 8;
    return code >> (16 - bits);
}

// Gives every symbol its code from the lengths of all codes (3.2.2), ready to be sent: the first bit is the lowest.
// False if there are more codes than bits can tell apart. `codes` has as many places as `lengths`.
inline bool number_codes(const uint8_t* lengths, int count, uint16_t* codes) {
    uint32_t counts[kLongestCode + 1] = {}, next[kLongestCode + 1] = {};
    for (int i = 0; i < count; ++i) ++counts[lengths[i]];
    counts[0] = 0;
    uint32_t code = 0;
    for (int bits = 1; bits <= kLongestCode; ++bits) {
        code = (code + counts[bits - 1]) << 1;
        next[bits] = code;
        if (code + counts[bits] > 1u << bits) return false;
    }
    for (int i = 0; i < count; ++i) {
        const int bits = lengths[i];
        codes[i] = bits ? static_cast<uint16_t>(reversed(next[bits]++, bits)) : uint16_t{0};
    }
    return true;
}

// The checksum at the end of a zlib stream (RFC 1950, 8.2): `a` is the sum of all bytes, `b` the sum of all values that `a`
// had on the way. Written so that compilers turn the inner loop into vector instructions: 32 sums side by side.
inline uint32_t adler32(Bytes in, uint32_t previous = 1) {
    constexpr uint32_t kSums = 32;
    constexpr size_t kMost = 5552 / kSums;  // rounds, before `b` could need more than 32 bits
    uint32_t a = previous & 65535, b = previous >> 16;
    const uint8_t* at = in.data;
    size_t left = in.size;
    while (left >= kSums) {
        const size_t rounds = std::min<size_t>(left / kSums, kMost);
        uint32_t sums[kSums] = {}, earlier[kSums] = {};
        for (size_t round = 0; round < rounds; ++round, at += kSums) {
            for (uint32_t i = 0; i < kSums; ++i) {
                earlier[i] += sums[i];
                sums[i] += at[i];
            }
        }
        b += static_cast<uint32_t>(rounds) * kSums * a;
        for (uint32_t i = 0; i < kSums; ++i) {
            a += sums[i];
            b += kSums * earlier[i] + (kSums - i) * sums[i];
        }
        a %= 65521;
        b %= 65521;
        left -= rounds * kSums;
    }
    for (; left > 0; --left) {
        a += *at++;
        b += a;
    }
    return b % 65521 << 16 | a % 65521;
}

}  // namespace beyond::deflate
