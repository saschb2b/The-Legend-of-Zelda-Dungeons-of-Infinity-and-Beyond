// How high the top of a hedge or of a vine on a roof (hedges.h) is at each place, and what changes there from place to place. All of it goes on over the
// edges of tiles.
#pragma once

#include <cmath>

#include "view/chance.h"
#include "view/hedges.h"
#include "view/leaves.h"

namespace beyond {

constexpr double kHedgeRound = 3.0;  // the radius of the edges of a roof
constexpr double kHedgeThick = 2.6;  // so high are the lobes on it
constexpr double kHedgeLump = 13;    // how wide the stretches are that differ a little in colour

// From 0 to 1, changes softly from place to place.
inline double hedge_tone_at(double x, double y) {
    const double across = x / kHedgeLump, down = y / kHedgeLump, left = std::floor(across), top = std::floor(down);
    const auto number = [&](int aside, int below) { return chance(static_cast<int>(left) + aside, static_cast<int>(top) + below, 231); };
    const double right = softly(0, 1, across - left), low = softly(0, 1, down - top);
    return (number(0, 0) * (1 - right) + number(1, 0) * right) * (1 - low) + (number(0, 1) * (1 - right) + number(1, 1) * right) * low;
}

// The vine on a roof lies there in round lobes: how high it is at a place, from 0 between two of them to 1 on top of one, and the way that it falls.
struct HedgeLobe {
    double high = 0;
    Vector falls;
};
inline HedgeLobe hedge_lobe_at(double x, double y) {
    constexpr double kEach = 10.4, kWide = 7.8, kMoved = 0.44;
    const int column = static_cast<int>(std::floor(x / kEach)), row = static_cast<int>(std::floor(y / kEach));
    HedgeLobe best;
    for (int i = 0; i < 9; i++) {
        const int across = column + i % 3 - 1, down = row + i / 3 - 1;
        const auto middle = [&](int at, int which) { return (at + 0.5 + kMoved * (chance(across, down, which) - 0.5)) * kEach; };
        const Vector away = Vector{x - middle(across, 241), y - middle(down, 242), 0} * (1 / kWide);
        const double high = 1 - dot(away, away);
        if (high > best.high) best = {high, away};
    }
    return best;
}

// Of a roof over its lowest edge, from 0 to 1 across the tile and down
inline double hedge_rise_at(const HedgeTile& tile, double across, double down) {
    const double upper = tile.rise[0] * (1 - across) + tile.rise[1] * across, lower = tile.rise[2] * (1 - across) + tile.rise[3] * across;
    return upper * (1 - down) + lower * down;
}

}  // namespace beyond
