#include "view/borders.h"

#include <algorithm>
#include <cmath>

#include "view/along.h"
#include "view/carvings.h"
#include "view/cells.h"
#include "view/chance.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

struct Kind {
    bool waves;  // or a row of long lozenges between two bars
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
                between ? paint(0, below ? 2 : 3, kind.inlay) : paint(5, below ? 2 : 4, kind.inlay)};
    }
    return {dark, paint(2, 2, kind.matter), at_corner ? paint(2, below ? 4 : 0, kind.matter) : paint(2, 2, kind.matter), paint(1, 1, kind.inlay)};
}

constexpr double kJoint = 0.12, kHalf = 2.9;

void add_kerb(Along& piece, const Kind& kind, const Tones& tones) {
    const double long_ = piece.length(), end = long_ - kJoint;
    if (kind.waves) {
        piece.block(kJoint, end, kHalf, 0, 5, 1.5, tones.light);
        constexpr double kThick = 0.75, kSwing = 1.1, kHigh = 5;
        const auto knot = [&](double along) {
            constexpr double kTurn = 6.283185307179586 / kTile;
            return Modeller::Knot{piece.at(along, kSwing * std::cos(along * kTurn), kHigh), kThick};
        };
        if (piece.to().is_fine()) piece.to().rod({knot(0), knot(long_ / 6), knot(long_ / 3), knot(long_ / 2), knot(long_ * 2 / 3), knot(long_ * 5 / 6), knot(long_)}, tones.inlay);
        else piece.to().rod({knot(0), knot(long_ / 2), knot(long_)}, tones.inlay);
        return;
    }
    piece.block(0, long_, kHalf + 0.2, 0, 1.6, 0.6, tones.inlay);
    piece.block(kJoint, end, kHalf, 1.2, 5, 0.5, tones.mid);
    for (const double side : {-1.0, 1.0}) {
        const double left = side < 0 ? -kHalf - 0.1 : 1.4, right = left + kHalf - 1.3;
        piece.strip(0, long_, left, right, 4.2, 5.7, 0.6, tones.light);
    }
    piece.block(long_ / 2 - 2.7, long_ / 2 + 2.7, 1.1, 4.4, 6.2, 0.7, tones.inlay);
}

void add_corner(Modeller& to, const Kind& kind, const Tones& tones, const Vector& at) {
    if (kind.waves) {
        to.turned(at.x, at.y, {{3.6, 0}, {3.9, 1.2}, {3.9, 5.2}, {3.2, 6.6}, {2.4, 7}, {0.2, 7.1}}, tones.light);
        to.ball({at.x, at.y, 7}, {1.8, 1.8, 1.5}, tones.inlay);
        return;
    }
    const auto block = [&](double half, double low, double high, double round, const Paint& paint) {
        to.block({at.x - half, at.y - half, low}, {at.x + half, at.y + half, high}, round, paint);
    };
    block(3.7, 0, 1.8, 0.6, tones.inlay);
    block(3.4, 1.4, 6.6, 0.7, tones.mid);
    block(3.8, 6.2, 7.6, 0.7, tones.light);
    to.turned(at.x, at.y, {{2.2, 7.5}, {2, 8.2}, {0.2, 8.3}}, tones.inlay);
    to.ball({at.x, at.y, 8.2}, {1.1, 1.1, 0.9}, tones.light);
}

}  // namespace

void build_border(Modeller& to, const BorderTile& tile) {
    const int number = std::clamp(tile.kind, 0, kFloorKinds - 1);
    const Kind& kind = kBorderKinds[number];
    const Tones tones = tones_of(kind, tile.place, kQuiet[number]);
    // The drawing shows it from above, so it stands a little further south. The block at a corner is as large as its tile.
    constexpr double kMiddle = kTile / 2.0, kDown = 5.4, kPast = 1.2;
    const bool along = tile.north || tile.south, across = tile.west || tile.east;
    if (along && across) {
        add_corner(to, kind, tones, {kMiddle, kDown, 0});
        return;
    }
    const double from = along ? tile.after_corner ? kPast : tile.north ? 0 : 1 : tile.west ? 0 : 1, until = (along ? tile.south : tile.east) ? kTile : kTile - 1;
    Along piece(to, along ? Vector{kMiddle, from, 0} : Vector{from, kDown, 0}, !along, until - from);
    add_kerb(piece, kind, tones);
}

void build_platform_steps(Modeller& to, const PlatformSteps& steps) {
    constexpr double kDeep = kTile / 2.0, kThick = 1.1, kUp = 0.2, kLevel = 0.98, kGap = 0.16, kLong = 14, kLeast = 6;
    const int number = std::clamp(steps.kind, 0, kFloorKinds - 1);
    const auto paint = [&](int row, double light) { return Paint{1, static_cast<double>(row), kBorderKinds[number].matter, light, 0, kLies}; };
    const double wide = steps.columns * kTile;
    for (int step = 0; step < steps.rows * 2; step++) {
        const double back = step * kDeep;
        const auto any = [&](int which) { return chance(steps.seed + step, which, 83); };
        to.block({kGap, back + 1.6, 0}, {wide - kGap, back + kDeep - 0.1, 0.9}, 0.1, paint(3, 1));
        // Cut stones, none like the one beside it, and no joint over that of the step before
        Modeller aslant = to.laid({0, back, 0.1}, {0, kLevel, kUp}, {0, -kUp, kLevel});
        double left = 0, next = kLong * (step % 2 ? 0.55 : 1) * (0.85 + 0.4 * any(0));
        for (int stone = 1; left < wide; stone++) {
            const double right = wide - next < kLeast ? wide : next, sunk = 0.3 * any(stone * 3);
            aslant.block({left + kGap, 0.1 * any(stone * 3 + 1), 0}, {right - kGap, kDeep - 0.45, kThick - sunk}, 0.55, paint(kBorderKinds[number].step, 0.92 - 0.16 * any(stone * 3 + 2)), 0.15);
            left = right;
            next = right + kLong * (0.75 + 0.6 * any(stone * 3 + 2));
        }
    }
}

}  // namespace beyond
