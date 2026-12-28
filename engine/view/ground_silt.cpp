#include "view/ground_silt.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

struct Drawn {
    float x, y;                          // the middle of a pebble in the pattern,
    float wide, tall;                    // half of its size,
    float high;                          // and how far it looks out
};
constexpr Drawn kPebbles[] = {
    {5.5f, 5.0f, 2.3f, 1.9f, 0.80f}, {11.6f, 9.9f, 2.2f, 1.8f, 0.72f}, {6.0f, 12.9f, 1.8f, 1.1f, 0.46f}, {12.0f, 4.0f, 1.4f, 1.0f, 0.36f},
    {15.5f, 5.9f, 0.75f, 0.65f, 0.24f}, {14.7f, 12.8f, 0.85f, 0.70f, 0.24f}, {10.8f, 14.9f, 0.90f, 0.70f, 0.24f}, {1.2f, 2.2f, 0.95f, 0.75f, 0.26f},
};
constexpr float kWashed = 1.7f;          // so far around each, 1 at its edge, the water has washed,
constexpr float kLeast = 0.86f;          // and no more than so much smaller does the grit make that

float part_of(float number) { return number - static_cast<float>(static_cast<int>(number)); }  // of one above 0

}  // namespace

GroundSilt::GroundSilt() : pebbles_(kPatterns * kDrawn), near_(kPatterns * kSide * kSide) {
    uint8_t taken[kPatterns] = {};       // by the water
    for (int at = 0; at < kPatterns * kDrawn; at++) {
        const Drawn& drawn = kPebbles[at % kDrawn];
        Pebble& pebble = pebbles_[static_cast<size_t>(at)];
        const auto roll = [&](int which) { return static_cast<float>(chance(at / kDrawn, at % kDrawn, 900 + which)); };
        if (roll(0) < 0.20f) taken[at / kDrawn] |= static_cast<uint8_t>(1 << at % kDrawn);
        const float size = 1 / (0.58f + 0.68f * roll(1)), lean = 0.9f * (roll(2) - 0.5f), off_x = 2.6f * (roll(3) - 0.5f), off_y = 2.6f * (roll(4) - 0.5f);
        pebble.across_x = size / drawn.wide, pebble.down_x = lean * pebble.across_x, pebble.x = -off_x * pebble.across_x - off_y * pebble.down_x;
        pebble.down_y = size / drawn.tall, pebble.across_y = -lean * pebble.down_y, pebble.y = -off_x * pebble.across_y - off_y * pebble.down_y;
        pebble.high = drawn.high * (0.55f + 0.6f * roll(5)), pebble.own = roll(6);
    }
    for (int at = 0; at < kSide * kSide * kDrawn; at++) {
        const int pixel = at / kDrawn, i = at % kDrawn;
        const float in_x = static_cast<float>(pixel % kSide) + 0.5f, in_y = static_cast<float>(pixel / kSide) + 0.5f;
        const Near first = nearest(i, in_x, in_y, 0);
        if (std::fabs(first.across) > 2.5f * kPebbles[i].wide + 2.2f || std::fabs(first.down) > 2.5f * kPebbles[i].tall + 2.2f) continue;  // in every pattern
        for (int pattern = 0; pattern < kPatterns; pattern++) {
            const Near near = nearest(i, in_x, in_y, pattern);
            if (taken[near.which / kDrawn] >> i & 1) continue;
            // As near as any place in this pixel comes
            const Pebble& pebble = pebbles_[static_cast<size_t>(near.which)];
            const float to_x = std::fabs(pebble.across_x * near.across + pebble.down_x * near.down + pebble.x) - 0.5f * (std::fabs(pebble.across_x) + std::fabs(pebble.down_x));
            const float to_y = std::fabs(pebble.across_y * near.across + pebble.down_y * near.down + pebble.y) - 0.5f * (std::fabs(pebble.across_y) + std::fabs(pebble.down_y));
            if (square(std::max(to_x, 0.0f)) + square(std::max(to_y, 0.0f)) < square(kWashed / kLeast)) near_[static_cast<size_t>(pattern * kSide * kSide + pixel)] |= static_cast<uint8_t>(1 << i);
        }
    }
}

GroundSilt::Near GroundSilt::nearest(int i, float in_x, float in_y, int pattern) {
    constexpr float kHalf = kSide / 2;
    const float across = in_x - kPebbles[i].x, down = in_y - kPebbles[i].y;
    const int right = (across > kHalf) - (across < -kHalf), below = (down > kHalf) - (down < -kHalf);
    return {across - static_cast<float>(right * kSide), down - static_cast<float>(below * kSide), pattern_at(pattern + right, below) * kDrawn + i};
}

Silt GroundSilt::at(const GroundPlace& here, int phase) const {
    const float x = here.at_x + (phase & 1 ? 8.0f : 0.0f), y = here.at_y + (phase & 2 ? 8.0f : 0.0f);
    Silt silt;
    // The ridges: each rises slowly from the upper left, and falls off behind its crest into a furrow.
    const float swing = std::fabs(2 * part_of((x - y + 4 * here.blotch) * (1.0f / kSide) + 256) - 1);
    const float crest = 13.7f + 2.6f * (swing * swing * (3 - 2 * swing) - 0.5f), bent = x + y + 3.4f * here.warp + 1.9f * here.wide + 0.5f * here.rough;
    const float over = (part_of((bent - crest) * (1.0f / kSide) + 4.5f) - 0.5f) * (kSide * 0.7071f);
    // Feet and water wear them down, but one always sees where they run.
    const float left = std::clamp(0.74f + 0.60f * here.blotch - 0.40f * here.warp + 0.40f * here.wide - 0.22f * here.walked, 0.46f, 1.0f);
    const float ridge = over < 0 ? soft_step(-3.6f, 0, over) : 1 - soft_step(0, 2.0f, over), furrow = bell((over - 2.3f) * (1 / 1.9f));
    silt.high = left * (0.62f * ridge - 0.26f * furrow);
    silt.light = left * (0.95f * bell((over + 0.8f) * (1 / 1.3f)) - 1.0f * bell((over - 1.1f) * (1 / 1.5f)));
    silt.wet = left * furrow;
    const int column = static_cast<int>(x) / kSide, row = static_cast<int>(y) / kSide, pattern = pattern_at(column, row);
    const float in_x = x - static_cast<float>(column * kSide), in_y = y - static_cast<float>(row * kSide);
    int left_over = near_[static_cast<size_t>((pattern * kSide + static_cast<int>(in_y)) * kSide + static_cast<int>(in_x))];
    const float grown = square(1 + 0.16f * here.wide + 0.10f * here.rough);  // none is quite round
    for (int i = 0; left_over; i++, left_over >>= 1) {
        if (!(left_over & 1)) continue;
        const Near near = nearest(i, in_x, in_y, pattern);
        const Pebble& pebble = pebbles_[static_cast<size_t>(near.which)];
        const float to_x = pebble.across_x * near.across + pebble.down_x * near.down + pebble.x, to_y = pebble.across_y * near.across + pebble.down_y * near.down + pebble.y;
        const float squared = (to_x * to_x + to_y * to_y) * grown;
        if (squared > square(kWashed)) continue;
        // Half of it is in the silt, and that has been washed out a little on the lower side.
        const float far = std::sqrt(squared), part = 1 - soft_step(0.72f, 1.10f, far), side = 0.7071f * (to_x + to_y);
        const float washed = bell((far - 1.15f) * (1 / 0.55f)) * unit(0.05f + 0.85f * side) * (1 - part);
        silt.high += (silt.high * -0.6f + pebble.high * std::max(1 - 0.92f * squared, 0.0f) - 0.05f) * part - 0.10f * washed;
        silt.light += (0.22f - 0.95f * side - silt.light) * part - 0.80f * washed;
        silt.wet = std::max(silt.wet * (1 - part), 0.35f * washed);
        if (part > silt.stone) silt.stone = part, silt.own = pebble.own;
    }
    return silt;
}

}  // namespace beyond
