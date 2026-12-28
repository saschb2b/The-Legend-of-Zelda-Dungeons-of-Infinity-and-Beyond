#include "view/gleam.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

constexpr float kOpens = 0.26f, kStays = 0.34f;  // parts of its time

float smooth(float from, float to, float at) {
    const float part = std::clamp((at - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

// From 0 to 1, always the same for the same number
float dice(uint32_t number) {
    number = (number ^ 61) ^ (number >> 16);
    number *= 9;
    number ^= number >> 4;
    number *= 0x27d4eb2d;
    number ^= number >> 15;
    return static_cast<float>(number & 0xffff) / 65536.0f;
}

}  // namespace

Gleam::Way Gleam::mirrored(const Way& lamp) {
    const float ahead = std::max(lamp.ahead, -0.6f) + 1, far = std::sqrt(lamp.across * lamp.across + lamp.down * lamp.down + ahead * ahead);
    return {lamp.across / far, lamp.down / far, ahead / far};
}

float Gleam::bright(float part) { return smooth(0, kOpens, part) * (1 - smooth(kStays, 1, part)); }

// They begin when the light has swollen half way, and are not yet drawn in when it goes out.
float Gleam::rays(float part) { return smooth(kOpens * 0.3f, kOpens * 1.15f, part) * (1 - 0.6f * smooth(kStays, 1, part)); }

Gleam::Beat Gleam::beat(int64_t number, int whose) {
    constexpr int64_t kRound = 5;  // beats
    constexpr float kLittle = 0.4f, kMore = 0.7f;  // so far their turns are apart
    const uint32_t round = static_cast<uint32_t>(number / kRound) * 8 + static_cast<uint32_t>(whose) * 131;
    const auto own = [&](uint32_t which) { return dice(round * 16 + which); };
    switch (number % kRound) {
        case 0: return {0.86f + 0.14f * own(0), (own(1) - 0.5f) * kLittle};
        case 1: return {0.36f + 0.16f * own(2), (own(3) - 0.5f) * kMore};
        case 2: return own(4) < 0.5f ? Beat{} : Beat{0.28f + 0.12f * own(5), (own(6) - 0.5f) * kMore};
        default: return {};
    }
}

}  // namespace beyond
