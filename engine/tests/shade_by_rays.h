// The shadows of what stands still, found out in the plainest and slowest way, for the tests of the quick one (view/room_shade.h): in a small room of a
// test (view_shade.cpp) and in all rooms of the game (view_owners.cpp).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "view/height_map.h"
#include "view/room_shade.h"

namespace beyond {

// How much of the main light gets to a place so high above the floor. From there a ray goes to many points of that light, and at every half of a pixel of its
// way the room is asked how high it is there.
inline float light_by_rays(const HeightMap& heights, const Slant& fall, double x, double y, double high = 0) {
    constexpr int kRays = 32;
    constexpr double kGolden = 2.39996323, kStep = 0.5, kSteepest = 0.02;
    int highest = 0;
    for (const int16_t rise : heights.rises) highest = std::max<int>(highest, rise);
    const double tallest = static_cast<double>(highest) / HeightMap::kSteps;
    int arrives = 0;
    for (int ray = 0; ray < kRays; ray++) {
        const double far = static_cast<double>(fall.soft) * std::sqrt((ray + 0.5) / kRays);
        const double across = static_cast<double>(fall.across) + std::cos(ray * kGolden) * far, down = static_cast<double>(fall.down) + std::sin(ray * kGolden) * far;
        const double rise = kStep / std::max(std::hypot(across, down), kSteepest);
        bool is_free = true;
        for (double up = high + rise / 2; is_free && up < tallest; up += rise) {
            const int column = static_cast<int>(std::floor(x - across * up - static_cast<double>(heights.x))), row = static_cast<int>(std::floor(y - down * up - static_cast<double>(heights.y)));
            if (column < 0 || row < 0 || column >= heights.width || row >= heights.height) break;
            const size_t place = static_cast<size_t>(row) * static_cast<size_t>(heights.width) + static_cast<size_t>(column);
            const double top = static_cast<double>(heights.rises[place]) / HeightMap::kSteps, under = heights.under.empty() ? 0 : static_cast<double>(heights.under[place]) / HeightMap::kSteps;
            is_free = up >= top || up < under;
        }
        arrives += is_free;
    }
    return static_cast<float>(arrives) / kRays;
}

// What the two say about the floors of a room, place by place.
struct ShadeCompared {
    int places = 0, dark = 0;     // that were asked, and in the shade
    double apart = 0;             // the mean of how far they are from each other
    int without_owner = 0;        // where the quick one is dark, and nothing stands in the way of the light, also not right beside it
    int missing = 0;              // and where something does all around, and it is not dark
    double x = 0, y = 0;          // the last one of these two
};

inline ShadeCompared compare_shade(const HeightMap& heights, const Slant& fall, const RoomShade& shade, int each) {
    ShadeCompared all;
    constexpr double kBeside = 1.5, kLow = 1;
    for (int row = each / 2; row < heights.height; row += each) {
        for (int column = each / 2; column < heights.width; column += each) {
            const double x = static_cast<double>(heights.x) + column + 0.5, y = static_cast<double>(heights.y) + row + 0.5;
            const float high = heights.at(x, y);
            if (static_cast<double>(high) > kLow) continue;  // the top of something, or below it
            // Start both at the surface. A ray from zero can hit the very ripple of sand it starts in.
            const float quick = shade.light_at(x, y, high), slow = light_by_rays(heights, fall, x, y, high);
            all.places++;
            all.dark += slow < 0.5f;
            all.apart += std::fabs(static_cast<double>(quick - slow));
            if (std::fabs(quick - slow) < 0.3f) continue;
            float least = slow, most = slow;
            for (const double across : {-kBeside, 0.0, kBeside}) {
                for (const double down : {-kBeside, 0.0, kBeside}) {
                    const float there = light_by_rays(heights, fall, x + across, y + down, high);
                    least = std::min(least, there);
                    most = std::max(most, there);
                }
            }
            if (quick < least - 0.15f) all.without_owner++, all.x = x, all.y = y;
            if (quick > most + 0.15f) all.missing++, all.x = x, all.y = y;
        }
    }
    all.apart /= std::max(all.places, 1);
    return all;
}

}  // namespace beyond
