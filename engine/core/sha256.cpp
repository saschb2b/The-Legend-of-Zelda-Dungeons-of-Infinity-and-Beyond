#include "core/sha256.h"

#include <algorithm>
#include <cstring>

namespace beyond {
namespace {

// The first 32 bits behind the point of the cube roots of the first 64 prime numbers (4.2.2).
constexpr uint32_t kRoots[64] = {
    0x428A2F98, 0x71374491, 0xB5C0FBCF, 0xE9B5DBA5, 0x3956C25B, 0x59F111F1, 0x923F82A4, 0xAB1C5ED5, 0xD807AA98, 0x12835B01, 0x243185BE,
    0x550C7DC3, 0x72BE5D74, 0x80DEB1FE, 0x9BDC06A7, 0xC19BF174, 0xE49B69C1, 0xEFBE4786, 0x0FC19DC6, 0x240CA1CC, 0x2DE92C6F, 0x4A7484AA,
    0x5CB0A9DC, 0x76F988DA, 0x983E5152, 0xA831C66D, 0xB00327C8, 0xBF597FC7, 0xC6E00BF3, 0xD5A79147, 0x06CA6351, 0x14292967, 0x27B70A85,
    0x2E1B2138, 0x4D2C6DFC, 0x53380D13, 0x650A7354, 0x766A0ABB, 0x81C2C92E, 0x92722C85, 0xA2BFE8A1, 0xA81A664B, 0xC24B8B70, 0xC76C51A3,
    0xD192E819, 0xD6990624, 0xF40E3585, 0x106AA070, 0x19A4C116, 0x1E376C08, 0x2748774C, 0x34B0BCB5, 0x391C0CB3, 0x4ED8AA4A, 0x5B9CCA4F,
    0x682E6FF3, 0x748F82EE, 0x78A5636F, 0x84C87814, 0x8CC70208, 0x90BEFFFA, 0xA4506CEB, 0xBEF9A3F7, 0xC67178F2};

constexpr uint32_t turned(uint32_t value, int bits) { return value >> bits | value << (32 - bits); }

// Numbers stand with their highest byte first.
uint32_t big_u32(const uint8_t* at) { return uint32_t{at[0]} << 24 | uint32_t{at[1]} << 16 | uint32_t{at[2]} << 8 | at[3]; }

}  // namespace

// Section 6.2.2, with its names.
void Sha256::add_blocks(const uint8_t* at, size_t count) {
    for (; count > 0; --count, at += 64) {
        uint32_t w[64];
        for (size_t t = 0; t < 16; ++t) w[t] = big_u32(at + 4 * t);
        for (size_t t = 16; t < 64; ++t) {
            const uint32_t near = w[t - 2], far = w[t - 15];
            w[t] = (turned(near, 17) ^ turned(near, 19) ^ near >> 10) + w[t - 7] + (turned(far, 7) ^ turned(far, 18) ^ far >> 3) + w[t - 16];
        }
        uint32_t a = state_[0], b = state_[1], c = state_[2], d = state_[3], e = state_[4], f = state_[5], g = state_[6], h = state_[7];
        for (size_t t = 0; t < 64; ++t) {
            const uint32_t t1 = h + (turned(e, 6) ^ turned(e, 11) ^ turned(e, 25)) + ((e & f) ^ (~e & g)) + kRoots[t] + w[t];
            const uint32_t t2 = (turned(a, 2) ^ turned(a, 13) ^ turned(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        const uint32_t added[8] = {a, b, c, d, e, f, g, h};
        for (size_t i = 0; i < 8; ++i) state_[i] += added[i];
    }
}

void Sha256::add(Bytes in) {
    size_t filled = static_cast<size_t>(size_ % 64);
    size_ += in.size;
    if (filled > 0) {
        const size_t count = std::min(in.size, 64 - filled);
        if (count > 0) memcpy(rest_ + filled, in.data, count);
        in = in.part(count, in.size);
        filled += count;
        if (filled < 64) return;
        add_blocks(rest_, 1);
    }
    add_blocks(in.data, in.size / 64);
    in = in.part(in.size / 64 * 64, 64);
    if (in.size > 0) memcpy(rest_, in.data, in.size);
}

std::string Sha256::finish() {
    // A one, zeros, and the number of bits, so that it ends with a full block (5.1.1).
    const uint64_t bits = size_ * 8;
    const size_t filled = static_cast<size_t>(size_ % 64);
    uint8_t end[72] = {0x80};
    const size_t zeros = (filled < 56 ? 56 : 120) - filled;
    for (size_t i = 0; i < 8; ++i) end[zeros + i] = static_cast<uint8_t>(bits >> (56 - 8 * i));
    add({end, zeros + 8});

    std::string text;
    for (const uint32_t part : state_) {
        for (int shift = 28; shift >= 0; shift -= 4) text += "0123456789abcdef"[part >> shift & 15];
    }
    return text;
}

}  // namespace beyond
