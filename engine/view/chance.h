// Random numbers: some that are always the same for the same place, and some one after the other. The game knows nothing of either.
#pragma once

#include <cstdint>

namespace beyond {

// From 0 to 1. `which` tells apart what is asked about one place.
inline double chance(int x, int y, int which) {
    uint32_t number = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + static_cast<uint32_t>(which) *
        2246822519u;
    number = (number ^ number >> 13) * 1274126177u;
    return ((number ^ number >> 16) & 0xffff) / 65536.0;
}

// Marsaglia's xorshift.
class Dice {
public:
    float roll() {  // from 0 to 1
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return static_cast<float>(state_ >> 8) / 16777216.0f;
    }
    float between(float least, float most) { return least + (most - least) * roll(); }
    float around(float middle, float far) { return middle + (roll() * 2 - 1) * far; }

private:
    uint32_t state_ = 0x2545F491;
};

}  // namespace beyond
