#include "view/hedge_walls.h"

#include <algorithm>
#include <cmath>

#include "view/carpentry.h"
#include "view/cells.h"
#include "view/chance.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

constexpr int kCourses = 2;
constexpr double kIn = 1.1, kEach = kTile / 2.0, kTall = HedgeTile::kStones / kCourses;  // so far under the leaves, and how large a stone is

// One, as round as the many feet that have passed it left it. In the smallest quality it is flat, because a village has hundreds of them.
void add_stone(Modeller& side, double from, double till, double low, const Modeller::Paint& paint, double out) {
    constexpr double kGap = 0.22;
    if (!side.is_fine()) {
        const double upper = -low - kTall + kGap * 0.6, lower = upper + kTall - kGap, before = -0.7 + 0.6 * out;
        add_sheet(side, {from + kGap, upper, before}, {till - kGap, upper, before}, {from + kGap, lower, before}, {till - kGap, lower, before}, paint);
        return;
    }
    const auto rounded = [](double part) { return 1 - std::pow(std::fabs(2 * part - 1), 5); };
    side.surface(3, 3, paint, [&](double across, double below) {
        // Its outer faces are narrow.
        const auto place = [](double part) { return part < 0.5 ? part * 0.66 : 1 - (1 - part) * 0.66; };
        const double x = place(across), y = place(below);
        return Vector{from + kGap + (till - from - 2 * kGap) * x, -low - kTall + kGap * 0.6 + (kTall - kGap) * y, -0.7 + out * std::min(rounded(x), rounded(y))};
    });
}

}  // namespace

void add_hedge_wall(Modeller& to, const HedgeTile& tile) {
    using Box = PaintBox;
    const Modeller::Paint dark = painted(Box::kDarkStone, Matter::kStone, 1.05, 0.8), light = painted(Box::kStone, Matter::kStone, 0.86, 0.8), joint = painted(Box::kHollow, Matter::kStone, 1, 0.8);
    constexpr HedgeTile::Side kSides[] = {HedgeTile::kNorth, HedgeTile::kEast, HedgeTile::kWest, HedgeTile::kSouth};
    constexpr Side kFaces[] = {Side::kBack, Side::kEast, Side::kWest, Side::kFront};
    const int column = static_cast<int>(std::floor(tile.x / kTile)), row = static_cast<int>(std::floor(tile.y / kTile));
    const auto in = [&](HedgeTile::Side side) { return tile.open[side] ? kIn : 0.0; };
    const double left = in(HedgeTile::kWest), back = in(HedgeTile::kNorth), wide = kTile - left - in(HedgeTile::kEast), deep = kTile - back - in(HedgeTile::kSouth);
    for (int i = 0; i < HedgeTile::kSides; i++) {
        if (!tile.open[kSides[i]] && !tile.meets[kSides[i]]) continue;
        const bool across = kFaces[i] == Side::kFront || kFaces[i] == Side::kBack;
        const double broad = across ? wide : deep;
        Modeller side = seen_from(to, kFaces[i], left, back, wide, deep);
        add_sheet(side, {0, -HedgeTile::kStones, -0.7}, {broad, -HedgeTile::kStones, -0.7}, {0, 0, -0.7}, {broad, 0, -0.7}, joint);
        for (int course = 0; course < kCourses; course++) {
            // The upper ones lie over the joints of the lower ones, and both go on in the next tile.
            for (double from = course ? -kEach / 2 : 0; from < broad - 0.6; from += kEach) {
                const double start = std::max(from, 0.0), end = from + kEach > broad - 0.9 ? broad : from + kEach;
                if (end - start < 0.8) continue;
                const int number = i * 40 + course * 10 + static_cast<int>(std::lround(from));
                const double own = chance(column, row, 270 + number), more = chance(column, row, 471 + number);
                Modeller::Paint paint = own < 0.30 ? light : dark;
                paint.light *= 0.90 + 0.20 * more;
                add_stone(side, start, end, course * kTall, paint, 0.7 + 0.25 * more);
                if (end >= broad) break;
            }
        }
    }
}

}  // namespace beyond
