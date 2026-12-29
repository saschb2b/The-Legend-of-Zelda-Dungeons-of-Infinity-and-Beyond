// Every datagram names the invitation and this particular knock. A late answer from last time does not count.
#pragma once

#include "core/bytes.h"
#include "net/wire.h"

namespace beyond::home {

enum Kind : uint8_t { kKnock, kWait, kYes, kNo, kWrong, kBusy, kGame, kLeft };
constexpr size_t kHeader = 18, kGreeting = kHeader + 4, kName = 12, kMost = 1100;
constexpr uint32_t kMagic = 0x59444e42;

inline bool valid(Bytes message, const uint8_t* things) {
    if (message.size < kHeader || message.u32(0) != kMagic || std::memcmp(message.data + 6, things, 4)) return false;
    switch (message.u8(5)) {
        case kKnock:
        case kWait:
        case kYes: {
            // Older games sent only a name. Let them hear why they cannot join.
            const size_t first = message.u8(4) < 4 ? kHeader : kGreeting;
            if (message.size <= first || message.size > first + kName) return false;
            for (size_t i = first; i < message.size; ++i) if (message.u8(i) < ' ' || message.u8(i) > '~') return false;
            return true;
        }
        case kNo:
        case kWrong:
        case kBusy:
        case kLeft: return message.size == kHeader;
        case kGame: return message.size > kHeader && message.size <= kHeader + kMost;
        default: return false;
    }
}

}  // namespace beyond::home
