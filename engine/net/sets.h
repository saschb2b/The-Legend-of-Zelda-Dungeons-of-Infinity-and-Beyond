// One set for every step. Each packet starts with empty hands, so losing the one before it costs nothing.
#pragma once

#include <vector>

#include "core/bytes.h"

namespace beyond {

struct Hands {
    uint32_t down = 0;
    int16_t x = 0, y = 0, right_x = 0, right_y = 0;
    bool operator==(const Hands& b) const { return down == b.down && x == b.x && y == b.y && right_x == b.right_x && right_y == b.right_y; }
};

struct StepSet {
    Hands hands[4]{};
    uint32_t word = 0;
    uint8_t places = 0, away = 0;
};

namespace sets {

using Block = std::vector<uint8_t>;

inline void put(Block& packet, uint32_t value) {
    for (int i = 0; i < 4; i++) packet.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

// One bit per step for unchanged buttons. A whole column fits in one packet.
template<class Read>
void write(Block& packet, unsigned count, Read hands) {
    const auto flags = packet.size();
    packet.resize(flags + (count + 7) / 8);
    Hands before;
    for (unsigned i = 0; i < count; ++i) {
        const Hands b = hands(i);
        if (b == before) continue;
        packet[flags + i / 8] |= static_cast<uint8_t>(1u << (i % 8));
        put(packet, b.down);
        put(packet, static_cast<uint16_t>(b.x) | static_cast<uint32_t>(static_cast<uint16_t>(b.y)) << 16);
        put(packet, static_cast<uint16_t>(b.right_x) | static_cast<uint32_t>(static_cast<uint16_t>(b.right_y)) << 16);
        before = b;
    }
}

template<class Store>
bool read(Bytes packet, size_t& at, unsigned count, Store store) {
    const auto flags = at;
    at += (count + 7) / 8;
    if (at > packet.size) return false;
    Hands b;
    for (unsigned i = 0; i < count; ++i) {
        if (packet.u8(flags + i / 8) & (1u << (i % 8))) {
            if (!packet.has(at, 12)) return false;
            b = {packet.u32(at), packet.i16(at + 4), packet.i16(at + 6), packet.i16(at + 8), packet.i16(at + 10)};
            at += 12;
        }
        store(i, b);
    }
    return true;
}

}  // namespace sets
}  // namespace beyond
