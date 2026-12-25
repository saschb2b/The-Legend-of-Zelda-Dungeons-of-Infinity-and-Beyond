#include "view/snow_leaves.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"

namespace beyond {

namespace {
constexpr double kPi = 3.14159265358979;
constexpr double kTurn = kPi * 0.763932022500210;  // from one clump to the next, so that they never stand in rows
constexpr double kClump = 2.6, kOver = 3.0;        // half of the size of one, and so many lie over each other
}  // namespace

double SnowyDome::line_at(double turn) const {
    return ends + kEdge * 0.5 * (std::sin(turn * 3 + 6 * chance(seed, 1, 221)) + std::sin(turn * 5 + 6 * chance(seed, 2, 221)));
}

void add_snow(Leaves& leaves, const SnowyDome& dome) {
    const double lowest = std::max(dome.ends - SnowyDome::kEdge, 0.0), area = 2 * kPi * (1 - lowest) * dome.radius * dome.radius;
    const int count = std::max(static_cast<int>(area * kOver / (kPi * kClump * kClump * 0.8)), 5);
    for (int i = 0; i < count; i++) {
        const auto own = [&](int which) { return chance(dome.seed, 10 + i * 5 + which, 221); };
        const double up = 1 - (1 - lowest) * (i + own(0)) / count, turn = i * kTurn + 0.6 * own(1), flat = std::sqrt(std::max(1 - up * up, 0.0)), over = up - dome.line_at(turn);
        if (over < 0) continue;
        // Its edge is thin and lets some of the shade of the leaves through.
        const double deep = std::min(over / 0.16, 1.0), across = std::cos(turn) * flat, down = std::sin(turn) * flat;
        PlantCorner like = dome.like;
        like.light = 0.82 + 0.18 * deep;
        like.own = 0.72 + 0.20 * own(2);
        const Vector at = dome.middle + Vector{across * dome.radius, down * dome.radius, up * dome.rise + 0.4 + 1.4 * deep};
        leaves.add_clump(like, at, unit(Vector{across / dome.radius, down / dome.radius, up / dome.rise}), kClump * (0.74 + 0.34 * own(3)) * (0.66 + 0.34 * deep), dome.nearer + 2 * deep);
    }
}

}  // namespace beyond
