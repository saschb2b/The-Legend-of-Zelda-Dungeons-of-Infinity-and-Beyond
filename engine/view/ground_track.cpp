#include "view/ground_track.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "view/ground_paint.h"

namespace beyond {

namespace {

constexpr float kHalf = 11, kSoft = 4;             // half as wide as it is, and as soft as its edges are,
constexpr float kAway = 32;                        // so far they stay away from every wall,
constexpr float kMiddle = kHalf + kAway + kSoft;   // and so far the line in its middle
constexpr float kLeast = 65;                       // half as wide as the narrowest room with one
constexpr float kWidest = 112, kTallest = 76;      // half as large as it gets
constexpr float kRound = 6.2832f;
constexpr int kParts = 128;                        // of its line

struct Place {
    float x = 0, y = 0;
};
struct Shape {
    Place middle;
    float across = 0, down = 0;                    // half as large as it is
    bool is_eight = false;
    // Along its line, from 0 to 1. Nothing that crawls draws an even one.
    Place at(float along) const {
        const float turn = along * kRound, sways = 1 + 0.07f * std::sin(2 * turn + middle.x) + 0.05f * std::sin(3 * turn + middle.y);
        const float right = is_eight ? std::sin(turn) : std::cos(turn), below = is_eight ? std::sin(2 * turn) : std::sin(turn);
        return {middle.x + across * right * sways, middle.y + down * below * sways};
    }
};

// The widest place of a room: of all that are as far from its walls as any the one in their middle
Place find_middle(const GroundUse& use, float most) {
    const std::vector<float>& near = use.near();
    const auto place_of = [&](size_t node) { return Place{static_cast<float>(static_cast<int>(node) % use.across() * GroundUse::kStep), static_cast<float>(static_cast<int>(node) / use.across() * GroundUse::kStep)}; };
    Place sum, found;
    float count = 0, least = 1e9f;
    for (size_t node = 0; node < near.size(); node++) {
        if (near[node] < most - 1) continue;
        const Place place = place_of(node);
        sum.x += place.x, sum.y += place.y, count++;
    }
    for (size_t node = 0; node < near.size(); node++) {
        if (near[node] < most - 1) continue;
        const Place place = place_of(node);
        const float far = square(place.x - sum.x / count) + square(place.y - sum.y / count);
        if (far < least) least = far, found = place;
    }
    return found;
}

bool fits(const Shape& shape, const GroundUse& use) {
    for (int i = 0; i < kParts; i++) {
        const Place place = shape.at(static_cast<float>(i) / kParts);
        if (place.x < 0 || place.y < 0 || use.near()[use.node(place.x, place.y)] < kMiddle) return false;
    }
    return true;
}

}  // namespace

std::vector<float> find_track(const GroundUse& use) {
    constexpr float kGrows = 4, kSmallest = 18, kLong = 1.7f, kEight = 58, kFlattest = 24;
    const float most = use.near().empty() ? 0 : *std::max_element(use.near().begin(), use.near().end());
    if (most < kLeast) return {};
    Shape shape;
    shape.middle = find_middle(use, most);
    shape.across = shape.down = kSmallest;
    if (!fits(shape, use)) return {};
    // As large as the room lets it be
    for (bool grows = true; grows;) {
        grows = false;
        for (float Shape::* const side : {&Shape::across, &Shape::down}) {
            Shape larger = shape;
            larger.*side += kGrows;
            if (larger.*side > (side == &Shape::across ? kWidest : kTallest) || !fits(larger, use)) continue;
            shape = larger, grows = true;
        }
    }
    if (shape.across > kEight && shape.across > kLong * shape.down) {
        Shape eight = shape;
        eight.is_eight = true;
        while (eight.down > kFlattest && !fits(eight, use)) eight.down -= kGrows;
        if (eight.down > kFlattest) shape = eight;
    }
    std::vector<float> track(use.near().size());
    for (int i = 0; i < kParts; i++) {
        const float along = static_cast<float>(i) / kParts, half = kHalf * (0.90f + 0.10f * std::sin(5 * along * kRound));
        const Place place = shape.at(along);
        const int reach = static_cast<int>(kHalf + kSoft) / GroundUse::kStep + 1, column = static_cast<int>(place.x) / GroundUse::kStep, row = static_cast<int>(place.y) / GroundUse::kStep;
        for (int y = std::max(row - reach, 0); y <= std::min(row + reach + 1, use.down() - 1); y++) {
            for (int x = std::max(column - reach, 0); x <= std::min(column + reach + 1, use.across() - 1); x++) {
                const float far = std::hypot(static_cast<float>(x * GroundUse::kStep) - place.x, static_cast<float>(y * GroundUse::kStep) - place.y);
                float& much = track[static_cast<size_t>(y * use.across() + x)];
                much = std::max(much, 1 - soft_step(half - kSoft, half + kSoft, far));
            }
        }
    }
    return track;
}

}  // namespace beyond
