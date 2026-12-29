// iPhones publish a service instead of broadcasting. Ask only for this game, from our own port.
// The reply comes back to the same socket, even where another program already listens on 5353.
#pragma once

#include <memory>

#include "core/bytes.h"

namespace beyond::home {

constexpr uint16_t kPort = 43877, kVisitor = 43878;
constexpr char kHere[] = "Beyond here";
constexpr uint8_t kQuestion[] = {
    0x42, 0x59, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0,
    7, '_','b','e','y','o','n','d', 4, '_','u','d','p', 5, 'l','o','c','a','l', 0,
    0, 12, 0, 1  // PTR, IN
};

inline bool nearby(Bytes reply, bool host) {
    // A one-shot answer echoes the question. Accept the full service name or a pointer to it.
    if (!reply.has(0, sizeof kQuestion) || reply.u16(0) != Bytes{kQuestion, sizeof kQuestion}.u16(0) ||
        (reply.u8(2) & 0x80) == 0 || reply.u8(3) != 0 || reply.u8(4) != 0 || reply.u8(5) != 1 ||
        std::memcmp(reply.data + 12, kQuestion + 12, sizeof kQuestion - 12) != 0) return false;
    const auto number = [&](size_t i) { return size_t(reply.u8(i)) * 256 + reply.u8(i + 1); };
    const auto name = [&](size_t i) -> size_t {
        constexpr size_t length = sizeof kQuestion - 16;
        if (reply.u8(i) == 0xc0 && reply.u8(i + 1) == 12) return 2;
        return reply.has(i, length) && !std::memcmp(reply.data + i, kQuestion + 12, length) ? length : 0;
    };
    size_t i = sizeof kQuestion;
    for (size_t left = number(6); left; --left) {
        const auto skip = name(i);
        if (!skip) return false;
        i += skip;
        if (!reply.has(i, 10)) return false;
        const bool pointer = number(i) == 12 && (number(i + 2) & 0x7fff) == 1 && reply.u32(i + 4);
        const size_t size = number(i + 8);
        i += 10;
        if (!reply.has(i, size)) return false;
        const size_t label = reply.u8(i);
        if (pointer && label == 34 && size > label + 1 && name(i + label + 1) == size - label - 1 &&
            reply.u8(i + 1) == (host ? 'G' : 'H') && reply.u8(i + 2) == '-') {
            for (size_t j = i + 3; j <= i + label; ++j) {
                const auto c = reply.u8(j);
                if (!(c >= '0' && c <= '9') && !(c >= 'A' && c <= 'F')) return false;
            }
            return true;
        }
        i += size;
    }
    return false;
}

#ifdef __IPHONEOS__
struct Bonjour {
    virtual ~Bonjour() = default;
    virtual bool denied() const = 0;
    virtual uint32_t next() = 0;  // a host on this network
};
std::unique_ptr<Bonjour> publish(bool host);
#endif

}  // namespace beyond::home
