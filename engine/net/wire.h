// One friend. At most 1,100 bytes at a time. Packets may get lost, come twice or in another order.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace beyond {

inline constexpr int kWireVersion = 3;
inline constexpr std::uint8_t kPackedState = 1;  // first byte of packets to send reliably where possible

struct Wire {
    enum class State { kOpening, kOpen, kSilent, kClosed };
    virtual ~Wire() = default;
    virtual void step(double now) = 0;  // seconds, once for every picture, never waits
    virtual void send(const std::uint8_t* bytes, std::size_t size) = 0;
    virtual bool take(std::vector<std::uint8_t>& packet) = 0;
    virtual State state() const = 0;
    virtual double interval() const { return 0; }  // seconds between sets of buttons
    virtual bool relayed() const { return false; }
};

}  // namespace beyond
