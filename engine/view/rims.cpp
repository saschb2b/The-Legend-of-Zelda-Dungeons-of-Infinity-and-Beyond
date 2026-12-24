#include "view/rims.h"

#include <algorithm>

#include "view/cells.h"
#include "view/chance.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// The drawing shows the top of the ring, so its foot is further south by a part of its height.
constexpr double kHigh = 4.2, kDown = 2.8;
constexpr double kMargin = 0.9, kRound = 4.6;  // beside it in its tiles, and of its outer corners
constexpr double kFront = 7.9;                 // where it ends in its last row

struct Tones {
    Paint top, foot;
};
// A pixel of its left side. The right one is the same mirrored.
Tones tones_of(const RimTile& tile) {
    const auto paint = [&](double column, double row) { return Paint{tile.column == RimTile::kRight ? kTile - 1 - column : column, row, Matter::kStone, 1, 0.7}; };
    const bool between = tile.column == RimTile::kBetween;
    if (tile.row == RimTile::kTop) return between ? Tones{paint(3, 5), paint(3, 1)} : Tones{paint(5, 3), paint(4, 3)};
    if (tile.row == RimTile::kSide) return {paint(3, 1), paint(2, 1)};
    return between ? Tones{paint(3, 0), paint(3, 5)} : Tones{paint(4, 1), paint(2, 1)};
}

class Ring {
public:
    Ring(Modeller& to, const RimTile& tile, int seed) : to_(to), tile_(tile), tones_(tones_of(tile)), seed_(seed) {}

    // A stone from corner to corner. Those on the right are the left ones mirrored.
    void add(Outline outline, double shade = 1) {
        if (tile_.column == RimTile::kRight) {
            for (Dot& dot : outline) dot.x = kTile - dot.x;
            std::reverse(outline.begin(), outline.end());
        }
        Dot middle{0, 0};
        for (const Dot& dot : outline) middle = {middle.x + dot.x / static_cast<double>(outline.size()), middle.y + dot.y / static_cast<double>(outline.size())};
        const auto grown = [&](double by) {
            Outline other = outline;
            for (Dot& dot : other) {
                const double x = dot.x - middle.x, y = dot.y - middle.y, size = std::max(length({x, y, 0}), 0.1);
                dot = {dot.x + x / size * by, dot.y + y / size * by};
            }
            return other;
        };
        Paint top = tones_.top;
        top.light *= shade * (0.94 + 0.12 * chance(seed_, stones_, 1));
        const double foot = kHigh * 0.36, high = kHigh + 0.5 * chance(seed_, stones_++, 2);
        to_.plate(grown(0.35), middle, 0, foot + 0.4, 0.5, tones_.foot);
        to_.plate(grown(-0.05), middle, foot, high, 1.1, top, 0.35);
    }
    void add_across(double from, double until, double top, double bottom) { add({{from, top}, {until, top}, {until, bottom}, {from, bottom}}); }

    // The part of the ring to the north or to the south of what is within it
    void add_row(double top, double bottom) {
        if (tile_.column == RimTile::kBetween) {
            constexpr double kJoint = kTile / 2.0;
            add_across(0, kJoint, top, bottom);
            add_across(kJoint, kTile, top, bottom);
            return;
        }
        constexpr double left = kMargin, round = kRound, in = 0.3 * round;
        if (tile_.row == RimTile::kTop) add({{left, bottom}, {left, top + round}, {left + in, top + in}, {left + round, top}, {kTile, top}, {kTile, bottom}});
        else add({{left, bottom - round}, {left, top}, {kTile, top}, {kTile, bottom}, {left + round, bottom}, {left + in, bottom - in}});
    }
    void add_side(double from) {
        constexpr double kHalf = kTile / 2.0;
        for (const double at : {from, from + kHalf}) add_across(kMargin, kTile, at, at + kHalf);
    }
    // What one sees of the wall below the ring, until it is too dark.
    void add_shaft(double at) {
        constexpr int kCourses = 3;
        constexpr double kDeep = 4.2;
        for (int course = kCourses - 1; course >= 0; course--) {
            Paint paint = tones_.foot;
            paint.light = 0.72 - 0.24 * course;
            const double top = 0.4 - course * kDeep, joint = course % 2 ? 3 : 5.5;
            to_.block({0, at - 1, top - kDeep}, {joint, at, top}, 0.6, paint);
            to_.block({joint, at - 1, top - kDeep}, {kTile, at, top}, 0.6, paint);
        }
    }

private:
    Modeller& to_;
    const RimTile tile_;
    const Tones tones_;
    const int seed_;
    int stones_ = 0;
};

}  // namespace

void build_rim(Modeller& to, const RimTile& tile, int seed) {
    constexpr double kInner = kDown - 0.3;  // so far into each of its tiles the row before it reaches
    Ring ring(to, tile, seed);
    const bool between = tile.column == RimTile::kBetween;
    if (tile.row == RimTile::kTop) {
        if (between) ring.add_shaft(kTile + kInner);
        ring.add_row(kMargin + kDown, kTile + kInner);
    } else if (tile.row == RimTile::kSide) {
        if (!between) ring.add_side(kInner);
    } else {
        ring.add_row(kInner, kFront);
    }
}

}  // namespace beyond
