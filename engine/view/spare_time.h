// How much work for rooms that come near is done before a picture. It is counted in the time that things take on a PC, so a scene looks the same
// whenever it is played. The program itself also measures how long they really take, and on a slow device it does less at once: a room gets its
// skin some pictures later, but hardly any of these comes late.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <algorithm>

namespace beyond {

class SpareTime {
public:
    void measure(bool on) { is_on_ = on; }
    bool measures() const { return is_on_; }

    // So much of the counted work that it takes no more than `most` here, but never less than a sixth: every start takes some time by itself.
    // All in thousandths of a millisecond.
    float of(float counted, float most) const {
        constexpr float kLeast = 1.0f / 6;
        return is_on_ && counted_ > 0 ? std::clamp(most * counted_ / std::max(took_, 1.0f), counted * kLeast, counted) : counted;
    }
    // That much was done, in so many seconds.
    void add(float counted, double seconds) {
        constexpr float kKept = 0.9f, kSlowest = 50;  // times as slow as the PC. One long wait says little about the others
        if (!is_on_ || counted <= 0) return;
        counted_ = counted_ * kKept + counted;
        took_ = took_ * kKept + std::min(static_cast<float>(seconds * 1e6), counted * kSlowest);
    }

private:
    bool is_on_ = false;
    float counted_ = 0, took_ = 0;  // of the last pictures, the latest one counts most
};

}  // namespace beyond
