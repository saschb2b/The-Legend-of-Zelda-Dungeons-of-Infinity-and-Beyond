#include "view/borders.h"

#include <algorithm>
#include <cmath>

#include "view/along.h"
#include "view/carvings.h"
#include "view/cells.h"
#include "view/chance.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

struct Kind {
    bool waves;  // or a cord that is wound of two strands, between two rims
    Matter::Kind matter, inlay;
    int step = 0;  // the row with the paler stone in the drawing of its steps
};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress
constexpr Kind kBorderKinds[kFloorKinds] = {
    {false, Matter::kStone, Matter::kGold}, {false, Matter::kStone, Matter::kStone}, {false, Matter::kStone, Matter::kIron}, {true, Matter::kStone, Matter::kStone},
    {false, Matter::kStone, Matter::kStone}, {false, Matter::kRough, Matter::kStone}, {true, Matter::kStone, Matter::kStone, 2}, {false, Matter::kStone, Matter::kStone},
    {true, Matter::kGlaze, Matter::kGlaze}, {false, Matter::kWood, Matter::kIron}, {false, Matter::kRough, Matter::kRough, 2}, {true, Matter::kMarble, Matter::kMarble, 2},
};

struct Tones {
    Paint dark, mid, light, inlay;
    Paint rim;
};
// The drawings of all kinds are two, in other colours. Their right column is the left one mirrored.
Tones tones_of(const Kind& kind, int place, double quiet) {
    const int column = place % BorderTile::kColumns, row = place / BorderTile::kColumns;
    const bool between = column == 1, below = row == 3, at_corner = !between && (row == 1 || below);
    const auto paint = [&](int x, int y, Matter::Kind matter) {
        return Paint{static_cast<double>(column == 2 ? kTile - 1 - x : x), static_cast<double>(y), matter, matter == Matter::kGold ? 1 : quiet};
    };
    const Paint dark = between ? paint(2, below || !kind.waves ? 7 : 0, kind.matter) : paint(0, 1, kind.matter);
    if (kind.waves) {
        const Paint light = between ? paint(2, 1, kind.matter) : paint(2, 3, kind.matter);
        return {dark, between ? paint(0, below ? 2 : 3, kind.matter) : paint(5, below ? 2 : 4, kind.matter), light,
                between ? paint(0, below ? 2 : 3, kind.inlay) : paint(5, below ? 2 : 4, kind.inlay), dark};
    }
    const Paint rim = paint(1, 1, kind.inlay);
    return {dark, paint(2, 2, kind.matter), at_corner ? paint(2, below ? 4 : 0, kind.matter) : paint(2, 2, kind.matter), rim, rim};
}

constexpr double kJoint = 0.12, kHalf = 2.9, kHigh = 5;
// Its rims stand out a little on both sides, and are a pixel wide and higher than the rest.
constexpr double kSide = kHalf + 0.2, kRim = 1, kRimFrom = 3.8, kRimHigh = 5.6;
constexpr double kLess = 0.2;  // where two of them meet one is so much shorter
constexpr double kNotch = 4;   // as wide is one of these, between two tiles
// The drawing shows it from above, so it stands a little further south than there.
constexpr double kMiddle = kTile / 2.0, kDown = 5.4;
constexpr double kAside = 1.15, kStrandThick = 0.62;              // of a strand of the cord: so far from the middle, and half as wide as it is
constexpr double kSwing = 1.1, kWaveHigh = 5, kWaveThick = 0.95;  // and the same of a wave

// Whether it ends there, or goes on with the next tile
struct Ends { bool first, last; };

void add_wave(Along& piece, const Tones& tones) {
    const double long_ = piece.length();
    piece.block(kJoint, long_ - kJoint, kHalf, 0, kHigh, 1.5, tones.light);
    const auto knot = [&](double along) {
        constexpr double kTurn = 6.283185307179586 / kTile;
        return Modeller::Knot{piece.at(along, kSwing * std::cos(along * kTurn), kWaveHigh), kWaveThick};
    };
    if (piece.to().is_fine()) piece.to().rod({knot(0), knot(long_ / 6), knot(long_ / 3), knot(long_ / 2), knot(long_ * 2 / 3), knot(long_ * 5 / 6), knot(long_)}, tones.inlay);
    else piece.to().rod({knot(0), knot(long_ / 2), knot(long_)}, tones.inlay);
}

// Every tile has half a turn of the cord, and one strand comes over the other in its middle.
void add_cord(Along& piece, const Tones& tones, const Ends& ends) {
    const double long_ = piece.length();
    piece.block(kJoint, long_ - kJoint, kHalf, 0, kHigh, 0.5, tones.mid);
    for (const double side : {-1.0, 1.0}) piece.strip(0, long_, side < 0 ? -kSide : kSide - kRim, side < 0 ? kRim - kSide : kSide, kRimFrom, kRimHigh, 0.4, tones.rim);
    if (ends.first) piece.strip(0, kRim, kLess - kSide, kSide - kLess, kRimFrom, kRimHigh, 0.4, tones.rim);
    const auto strand = [&](double from, double until, double side, double high) {
        constexpr double kTurn = 3.14159265 / kTile;
        std::vector<Modeller::Knot> knots;
        const int parts = std::max(static_cast<int>((until - from) / (piece.to().is_fine() ? 1.6 : 4) + 0.5), 1);
        for (int i = 0; i <= parts; i++) {
            const double along = from + (until - from) * i / parts;
            knots.push_back({piece.at(along, side * kAside * std::cos(along * kTurn), high), kStrandThick});
        }
        piece.to().rod(knots, tones.inlay);
    };
    const double from = ends.first ? 1.6 : 0, until = long_ - (ends.last ? 1.6 : 0);
    strand(from, std::max(long_ * 0.34, from + 1), 1, kHigh);
    strand(std::min(long_ * 0.66, until - 1), until, 1, kHigh);
    strand(from, until, -1, kHigh + 0.1);
    if (ends.last) piece.strip(long_ - kRim, long_, kLess - kSide, kSide - kLess, kRimFrom, kRimHigh, 0.4, tones.rim);
}

// Where it turns, all of it goes around the corner.
void add_corner(Modeller& to, const Kind& kind, const Tones& tones, const BorderTile& tile) {
    const double left = tile.west ? 0 : kMiddle - kSide, right = tile.east ? kTile : kMiddle + kSide, top = tile.north ? 0 : kDown - kSide, bottom = tile.south ? kTile : kDown + kSide;
    to.block({left, top, 0}, {right, bottom, kHigh}, kind.waves ? 1.5 : 0.5, kind.waves ? tones.light : tones.mid);
    // From one of its two ways to the other. `side` is so far on its outer side.
    const auto around = [&](double side, double at_ends, double z, double thick, const Paint& paint) {
        const double outer_x = tile.east ? -1 : 1, outer_y = tile.south ? -1 : 1, end_x = tile.east ? kTile : 0, end_y = tile.south ? kTile : 0;
        const double x = kMiddle + side * outer_x, y = kDown + side * outer_y, soft = 1.2;
        to.rod({{{kMiddle + at_ends * outer_x, end_y, z}, thick}, {{x, y - outer_y * soft, z}, thick}, {{x - outer_x * soft, y, z}, thick}, {{end_x, kDown + at_ends * outer_y, z}, thick}}, paint);
    };
    if (kind.waves) {
        around(1.7, tile.east && tile.south ? -kSwing : kSwing, kWaveHigh, kWaveThick, tones.inlay);
        return;
    }
    const auto rim = [&](double x0, double y0, double x1, double y1) { to.block({x0, y0, kRimFrom}, {x1, y1, kRimHigh}, 0.4, tones.rim); };
    if (!tile.north) rim(left + kLess, top, right - kLess, top + kRim);
    // On the inner side of a turn the rims of both its ways meet.
    for (int i = 0; i < 4; i++) {
        const bool east = i % 2, south = i / 2;
        if (!(east ? tile.east : tile.west) || !(south ? tile.south : tile.north)) continue;
        const double x = kMiddle + (east ? kSide - kRim : -kSide), y = kDown + (south ? kSide - kRim : -kSide);
        rim(x, south ? y : 0, x + kRim, south ? kTile : y + kRim);
        rim(east ? x + kLess : 0, y, east ? kTile : x + kRim - kLess, y + kRim);
    }
    if (!tile.west) rim(left, top, left + kRim, bottom);
    if (!tile.east) rim(right - kRim, top, right, bottom);
    around(-kAside, -kAside, kHigh, kStrandThick, tones.inlay);
    around(kAside, kAside, kHigh, kStrandThick, tones.inlay);
    if (!tile.south) rim(left + kLess, bottom - kRim, right - kLess, bottom);
    // Its outermost corner is of the palest stone.
    const double from_x = tile.east ? left - 0.1 : right - 3.4, from_y = tile.south ? top - 0.1 : bottom - 1.2;
    to.block({from_x, from_y, kRimFrom}, {from_x + 3.5, from_y + 1.3, kRimHigh + 0.2}, 0.5, tones.light);
}

}  // namespace

void build_border(Modeller& to, const BorderTile& tile) {
    const int number = std::clamp(tile.kind, 0, kFloorKinds - 1);
    const Kind& kind = kBorderKinds[number];
    Tones tones = tones_of(kind, tile.place, kQuiet[number]);
    if (kOfTheWall[number]) tones = {wall_paint(number, 0, 0.6), own_paint(number, 0.86), own_paint(number, 0.86), own_paint(number, kind.waves ? 0.86 : 0.7), own_paint(number, 0.86)};
    const bool along = tile.north || tile.south, across = tile.west || tile.east;
    if (along && across) {
        add_corner(to, kind, tones, tile);
        return;
    }
    // Beside a notch it ends as at its own end, only a little sooner.
    const bool notched_first = tile.notch == BorderTile::kNorth || tile.notch == BorderTile::kWest, notched_last = tile.notch == BorderTile::kSouth || tile.notch == BorderTile::kEast;
    const Ends ends{notched_first || (along ? !tile.north : !tile.west), notched_last || (along ? !tile.south : !tile.east)};
    const double from = notched_first ? kNotch / 2 : ends.first ? 1 : 0, until = kTile - (notched_last ? kNotch / 2 : ends.last ? 1 : 0);
    Along piece(to, along ? Vector{kMiddle, from, 0} : Vector{from, kDown, 0}, !along, until - from);
    if (kind.waves) add_wave(piece, tones);
    else add_cord(piece, tones, ends);
}

void build_platform_steps(Modeller& to, const PlatformSteps& steps) {
    constexpr double kDeep = kTile / 2.0, kThick = 1.1, kUp = 0.2, kLevel = 0.98, kGap = 0.16, kLong = 14, kLeast = 6;
    constexpr int kBase = 3;
    const int number = std::clamp(steps.kind, 0, kFloorKinds - 1);
    const bool smooth = kOfTheWall[number];
    const auto paint = [&](int row, double light) {
        if (!smooth) return Paint{1, static_cast<double>(row), kBorderKinds[number].matter, light, 0, kLies};
        Paint stone = row == kBase ? wall_paint(number, 0, light * 0.6) : own_paint(number, light * 0.86);
        stone.foot = 0;
        stone.flags = kLies;
        return stone;
    };
    const double wide = steps.columns * kTile;
    for (int step = 0; step < steps.rows * 2; step++) {
        const double back = step * kDeep;
        const auto any = [&](int which) { return chance(steps.seed + step, which, 83); };
        to.block({kGap, back + 1.6, 0}, {wide - kGap, back + kDeep - 0.1, 0.9}, 0.1, paint(kBase, 1));
        // Cut stones, none like the one beside it, and no joint over that of the step before. Smooth ones are as long as the step.
        Modeller aslant = to.laid({0, back, 0.1}, {0, kLevel, kUp}, {0, -kUp, kLevel});
        double left = 0, next = smooth ? wide : kLong * (step % 2 ? 0.55 : 1) * (0.85 + 0.4 * any(0));
        for (int stone = 1; left < wide; stone++) {
            const double right = wide - next < kLeast ? wide : next, sunk = 0.3 * any(stone * 3);
            aslant.block({left + kGap, 0.1 * any(stone * 3 + 1), 0}, {right - kGap, kDeep - 0.45, kThick - sunk}, 0.55, paint(kBorderKinds[number].step, 0.92 - 0.16 * any(stone * 3 + 2)), 0.15);
            left = right;
            next = right + kLong * (0.75 + 0.6 * any(stone * 3 + 2));
        }
    }
}

}  // namespace beyond
