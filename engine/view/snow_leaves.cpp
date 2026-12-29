#include "view/snow_leaves.h"

#include <algorithm>
#include <cmath>

#include "view/all_around.h"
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

// A clump seen edge on would be a disc in the air. Fit one skin to the crown, with a round shoulder just inside its uneven edge.
// The end of a stake or a blossom is a small crown of no rise. All its snow bends with the same bough.
void add_snow_cap(Leaves& leaves, const SnowyDome& dome, double thick) {
    constexpr int kSides = 16;
    const bool small = dome.radius < 3;
    const int sides = small ? 8 : kSides;
    const auto at = [&](int side, double part) {
        const double turn = -2 * kPi * side / sides, x = std::cos(turn), y = std::sin(turn);
        const double end = std::clamp(dome.line_at(turn), 0.0, 0.97);
        const double out = part * std::sqrt(1 - end * end), up = std::sqrt(1 - out * out);
        const double deep = std::sqrt(1 - part * part);
        PlantCorner corner = dome.like;
        corner.shape = PlantShape::kBlossom;
        corner.form = LeafForm::kClump;
        corner.colours = kWhiteColours;
        corner.along = 0.5;
        corner.own = 0.84;
        corner.light = 0.78 + 0.22 * deep;
        corner.x += dome.middle.x + dome.radius * out * x;
        corner.y += dome.middle.y + dome.radius * out * y;
        corner.z += dome.middle.z + dome.rise * up + thick * deep - (small ? 0.3 : 1.0) * part * part * part;
        const Vector normal = unit({x * out, y * out, up * deep});
        corner.turned_x = normal.x;
        corner.turned_y = normal.y;
        return corner;
    };
    PlantCorner ring[kSides], next[kSides];
    const PlantCorner peak = at(0, 0);
    for (int i = 0; i < sides; i++) ring[i] = at(i, small ? 0.76 : 0.42);
    for (int i = 0; i < sides; i += 2) leaves.add(dome.nearer, {peak, ring[i], ring[i + 1], ring[(i + 2) % sides]});
    for (const double part : {0.76, 0.94, 1.0}) {
        if (small && part < 1) continue;
        for (int i = 0; i < sides; i++) next[i] = at(i, part);
        for (int i = 0; i < sides; i++) {
            const int j = (i + 1) % sides;
            leaves.add(dome.nearer, {ring[i], next[i], next[j], ring[j]});
        }
        std::copy_n(next, sides, ring);
    }
}

void add_snow(Leaves& leaves, const SnowyDome& dome) {
    if (AllAround::is_on()) return add_snow_cap(leaves, dome, 2.2);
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
