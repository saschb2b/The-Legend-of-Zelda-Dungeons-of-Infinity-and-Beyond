// Both parts of a village doorway, the frame of the house and the leaf that the game takes away when he enters.
#pragma once

#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/modeller.h"

namespace beyond {

struct Props;

struct HouseDoor {
    // The opening stays centred on the two tiles of the drawing. In the lane the house is taller by the same factor.
    static constexpr double kMiddle = 8, kHalf = 7.4, kScale = 1.5;
    static constexpr double kHigh = 19, kRound = 4.6, kGoldHigh = 18.8, kGoldFoot = 0.35;
    static constexpr int kGoldSpans = 10;
    static constexpr double kGoldStep = 2 * kHalf / kGoldSpans;
    static double size() { return AllAround::is_on() ? kScale : 1; }
    // A house at its natural size and one raised for the street both take a leaf in the same proportions.
    static double wide(const Modeller& house) { return AllAround::is_on() ? 2 * kHalf * house.space().out.z : 2 * kMiddle; }
    static double left(double door, const Modeller& house) { return door + kMiddle - wide(house) / 2; }
    static bool above(const Props& props, int column, int row);
    static double gold_top(double out, double half, double high) {
        return high * (0.70 + 0.30 * std::sqrt(std::max(1 - out * out / (half * half), 0.0)));
    }
    static int bends(bool fine) { return AllAround::is_on() ? (fine ? 6 : 3) : (fine ? 4 : 2); }
    // One of the two shoulders of the upper rail, from the jamb to the level part.
    static Dot shoulder(double part, double inset) {
        constexpr double kQuarter = 1.5707963267948966;
        return {kHalf - kRound + (kRound - inset) * std::cos(part * kQuarter), kHigh - kRound + (kRound - inset) * std::sin(part * kQuarter)};
    }
};

}  // namespace beyond
