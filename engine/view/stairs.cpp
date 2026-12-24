#include "view/stairs.h"

#include <algorithm>
#include <cmath>

#include "view/carvings.h"
#include "view/cells.h"
#include "view/chance.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/prop_builder.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kWide = 4 * kTile, kLong = kStairRows[kStairSteps], kFloor = kLowerFloor, kStepHigh = -kFloor / kStairSteps;
constexpr double kSide = 6.8;     // so wide are the walls beside the steps
constexpr double kHigher = 4.4;   // and so much higher than those. They stay below the upper floor, which is drawn after them
constexpr double kEndHigh = 4.8;  // of what stands at its edge
// A rail begins in that row behind it, so high, and ends on the lower floor.
constexpr double kRailFrom = 6, kRailHigh = 2.6, kRailFoot = -16.2;
constexpr double rail_at(double row) { return kRailHigh + (kRailFoot - kRailHigh) * (row - kRailFrom) / (kLong - kRailFrom); }

struct Look {
    enum Sides : uint8_t { kRails, kBoulders, kDrums } sides;
    bool rough;  // so are the steps
    Matter::Kind matter;
};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress
constexpr Look kLooks[kFloorKinds] = {
    {Look::kRails, false, Matter::kStone}, {Look::kRails, false, Matter::kStone}, {Look::kRails, false, Matter::kStone}, {Look::kBoulders, true, Matter::kRough},
    {Look::kRails, false, Matter::kStone}, {Look::kBoulders, true, Matter::kRough}, {Look::kRails, false, Matter::kStone}, {Look::kRails, false, Matter::kStone},
    {Look::kDrums, false, Matter::kGlaze}, {Look::kBoulders, true, Matter::kRough}, {Look::kBoulders, true, Matter::kRough}, {Look::kRails, false, Matter::kMarble},
};

class Mason {
public:
    Mason(Modeller& to, const Flight& flight) : to_(to), flight_(flight), look_(kLooks[std::clamp(flight.kind, 0, kFloorKinds - 1)]) {
        // Pixels that have the same tone in the drawings of all kinds, or the tones of the wall
        const int kind = std::clamp(flight.kind, 0, kFloorKinds - 1);
        const double quiet = kQuiet[kind];
        const auto paint = [&](double column, double row) { return Paint{column, row, look_.matter, quiet}; };
        const bool north = flight.north;
        light_ = kOfTheWall[kind] ? wall_paint(kind, 3, 0.85) : north ? paint(13, 4) : paint(10, 20);
        mid_ = kOfTheWall[kind] ? wall_paint(kind, 2, 0.8) : north ? paint(15, 15) : paint(15, 16);
        shade_ = kOfTheWall[kind] ? wall_paint(kind, 1, 0.8) : north ? paint(15, 9) : paint(15, 22);
        edge_ = kOfTheWall[kind] ? wall_paint(kind, 4, 0.7) : light_;
    }

    // What is further north comes first.
    void lay_all() {
        for (int i = 0; i < kStairSteps; i++) {
            const int step = flight_.north ? i : kStairSteps - 1 - i;
            lay_step(step);
            for (const bool right : {false, true}) {
                if (step > 0) lay_side(step, right);
            }
        }
        for (const bool right : {false, true}) {
            if (look_.sides == Look::kRails) lay_rail(right);
        }
    }
    void lay_ends() {
        for (const bool right : {false, true}) lay_end(right);
    }

private:
    double any(int step, int which) const { return chance(flight_.seed * 8 + step, which, 71); }
    static double high(int step) { return -kStepHigh * step; }
    // The further down a step of a flight lies whose front one does not see, the darker it is.
    Paint seen_from_above(const Paint& paint, int step) const {
        constexpr double kDarker = 0.11;
        Paint seen = paint;
        if (!flight_.north) seen.light *= 0.9 - kDarker * step;
        return seen;
    }
    // Rows count from the upper end, whether that is in the north or in the south.
    double y(double row) const { return flight_.north ? row : kLong - row; }
    void block(double left, double right, double from, double until, double low, double top, double round, const Paint& paint, double bulge = 0) {
        to_.block({left, std::min(y(from), y(until)), low}, {right, std::max(y(from), y(until)), top}, round, paint, bulge);
    }
    void lay_step(int step);
    void lay_stone(int step, double left, double right, int which);
    void lay_side(int step, bool right);
    void lay_rail(bool right);
    void lay_end(bool right);

    Modeller& to_;
    const Flight flight_;
    const Look& look_;
    Paint light_, mid_, shade_, edge_;
};

// Two stones, or one across all of it. They reach a little over the next step.
void Mason::lay_step(int step) {
    constexpr double kLeft = kSide - 0.4, kRight = kWide - kLeft, kJoint = 0.15;
    if (any(step, 1) < 0.25) return lay_stone(step, kLeft, kRight, 0);
    const double middle = kWide / 2 + (any(step, 2) - 0.5) * 9;
    lay_stone(step, kLeft, middle - kJoint, 0);
    lay_stone(step, middle + kJoint, kRight, 1);
}

void Mason::lay_stone(int step, double left, double right, int which) {
    constexpr double kThick = 2.6, kOver = 0.9;
    const double from = kStairRows[step], until = kStairRows[step + 1], top = high(step) - 0.25 * any(step, 3 + which);
    // One sees below it only from the south.
    if (flight_.north) block(left, right, from + 1, until - 0.2, high(step + 1) - 0.4, top - kThick + 0.6, 0.4, shade_);
    if (!look_.rough) {
        block(left, right, from + 0.1, until + (flight_.north ? kOver : 0), top - kThick, top, 1, seen_from_above(light_, step), 0.2);
        if (flight_.north) return;
        // From behind one sees no more of a flight than its upper sides. So each step has a worn light edge and throws a shade on the next one.
        constexpr double kEdge = 1.5, kShade = 1.7;
        if (step > 0) block(left, right, from, from + kShade, top - 0.5, top + 0.3, 0.2, seen_from_above(shade_, step));
        block(left + 0.2, right - 0.2, until - kEdge, until + 0.3, top - 1, top + 0.35, 0.4, seen_from_above(edge_, step));
        return;
    }
    const auto off = [&](int at) { return (any(step, 10 + which * 8 + at) - 0.5) * 1.6; };
    const double upper = std::min(y(from), y(until)), lower = std::max(y(from), y(until)) + (flight_.north ? kOver : 0), middle = (left + right) / 2;
    const Outline outline{{left + 0.4, upper + 0.8 + off(0) * 0.4}, {middle + off(1), upper + 0.2}, {right - 0.4, upper + 0.8 + off(2) * 0.4}, {right, lower - 1.4 + off(3) * 0.5},
                          {middle + off(4), lower + 0.1}, {left, lower - 1.4 + off(5) * 0.5}};
    to_.plate(softened(outline), {middle, (upper + lower) / 2}, top - kThick, top, 1.1, light_, 0.3);
}

void Mason::lay_side(int step, bool right) {
    const double from = kStairRows[step], until = kStairRows[step + 1], top = high(step) + kHigher, middle = right ? kWide - kSide / 2 : kSide / 2;
    const auto wall = [&](double half, double before, double after, double low, double up, double round, const Paint& paint) {
        block(middle - half, middle + half, from - before, until + after, low, up, round, paint);
    };
    switch (look_.sides) {
        case Look::kRails:
            wall(kSide / 2 - 0.3, 0, 0, kFloor, rail_at(until) - 0.6, 0.3, mid_);
            break;
        case Look::kDrums: {
            const double at = y((from + until) / 2 + 0.2);
            to_.turned(middle, at, {{3, kFloor}, {3.2, top - 2.4}, {2.8, top - 1.9}}, mid_);
            to_.turned(middle, at, {{2.9, top - 2.2}, {3.4, top - 1.7}, {3.4, top - 1}, {2.4, top - 0.3}, {0.05, top}}, light_);
            break;
        }
        case Look::kBoulders: {
            const auto off = [&](int at) { return any(step, 40 + 10 * right + at) - 0.5; };
            const double half = kSide / 2 + 0.2, upper = std::min(y(from), y(until)) - 0.8, lower = std::max(y(from), y(until)) + 0.8;
            const Outline outline{{middle - half + 1.4, upper + off(0)}, {middle + half - 1.2, upper + 0.3}, {middle + half, (upper + lower) / 2 - 1 + off(1)}, {middle + half - 0.9, lower - 1},
                                  {middle + off(2), lower}, {middle - half + 0.7, lower - 1.4}, {middle - half, (upper + lower) / 2 + off(3)}};
            to_.rock(outline, {middle + off(4) * 2.4, (upper + lower) / 2 + off(5) * 1.6, top}, kFloor, top - 2.4, step % 2 == right ? light_ : mid_);
            break;
        }
    }
}

// Smooth stone that goes down beside the steps, with a light edge at both sides
void Mason::lay_rail(bool right) {
    constexpr double kThick = 5.4, kEdge = 1.4, kHalf = kSide / 2;
    const double middle = right ? kWide - kHalf : kHalf, run = kLong - kRailFrom, drop = kRailHigh - kRailFoot, all = std::hypot(run, drop), level = run / all, down = drop / all;
    Modeller slope = flight_.north ? to_.laid({0, y(kRailFrom), kRailHigh}, {0, level, -down}, {0, down, level}) : to_.laid({0, y(kLong), kRailFoot}, {0, level, down}, {0, -down, level});
    slope.block({middle - kHalf, 0, -kThick}, {middle + kHalf, all, 0}, 0.7, mid_);
    for (const double side : {-1.0, 1.0}) {
        const double x = middle + side * (kHalf - kEdge / 2);
        slope.block({x - kEdge / 2, 0, -1}, {x + kEdge / 2, all, 0.45}, 0.4, light_);
    }
}

// At both sides of the upper end, on its floor.
void Mason::lay_end(bool right) {
    constexpr double kFrom = 0.4, kUntil = 8.4;
    const double middle = right ? kWide - kSide / 2 : kSide / 2, at = y((kFrom + kUntil) / 2);
    const Vector foot{middle, at, -0.6};
    switch (look_.sides) {
        case Look::kRails:
            block(middle - 3.3, middle + 3.3, kFrom + 0.3, kUntil - 0.3, -0.6, kEndHigh - 1.2, 0.5, mid_);
            block(middle - 3.7, middle + 3.7, kFrom, kUntil, kEndHigh - 1.5, kEndHigh, 0.8, light_);
            break;
        case Look::kDrums:
            to_.turned(foot.x, foot.y, {{3.3, foot.z}, {3.6, foot.z + 1}, {3.6, kEndHigh - 1.6}, {3.1, kEndHigh - 1}}, mid_);
            to_.ball({foot.x, foot.y, kEndHigh - 0.4}, {3, 3, 2.4}, light_);
            break;
        case Look::kBoulders: {
            const auto off = [&](int which) { return any(9, 60 + 10 * right + which) - 0.5; };
            to_.rock({{middle - 2.4, at - 3.9 + off(0)}, {middle + 2.6, at - 3.6}, {middle + 3.9, at - 0.6 + off(1)}, {middle + 3, at + 3.2}, {middle + off(2), at + 4}, {middle - 3.2, at + 2.8}, {middle - 3.9, at + off(3)}},
                     {middle + off(4) * 2, at + off(5) * 2, kEndHigh + 1.4}, foot.z, kEndHigh - 1.6, light_);
            break;
        }
    }
}

}  // namespace

void build_flight(Modeller& to, const Flight& flight) { Mason(to, flight).lay_all(); }
void build_flight_ends(Modeller& to, const Flight& flight) { Mason(to, flight).lay_ends(); }

void PropBuilder::add_stairs(const Tile& tile) {
    constexpr int kStepsNorth = 4;  // the column of its left steps
    const Prop& here = prop(tile.plane, tile.column, tile.row);
    const Flight flight{here.kind, here.across == kStepsNorth, tile.column * 3 + tile.row * 7};
    const double x = props_.x + (tile.column - 1) * kTile, y = props_.y + tile.row * kTile;
    const int row = row_of(y);
    const ModelSpace space = space_on_floor(x, y, 0, x, y);
    std::vector<Corner> corners;
    Modeller lower(space, is_fine(), corners);
    build_flight(lower, flight);
    add_body({Props::kOnLower, row, kBodyTurn, y, x}, corners);
    if (flight.north) add_foot(row, x + kWide / 2, y + kLong, kLowerFloor, kWide / 2, 5, 190, false);
    // The upper end is drawn with the upper floor, after what stands behind it.
    corners.clear();
    Modeller upper(space, is_fine(), corners);
    build_flight_ends(upper, flight);
    add_body({Props::kOnUpper, row + (flight.north ? 1 : 4), kBodyTurn, flight.north ? y : y + kLong, x}, corners);
}

}  // namespace beyond
