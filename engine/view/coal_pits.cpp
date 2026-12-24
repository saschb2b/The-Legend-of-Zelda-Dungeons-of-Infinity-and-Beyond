#include "view/coal_pits.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/chance.h"
#include "view/furniture.h"
#include "view/gleams.h"
#include "view/models.h"
#include "view/prop_builder.h"
#include "view/rocks.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Box = PaintBox;
constexpr int kLeft = 118, kTop = 76, kSize = 4;  // where the sheet has them

// The row of the picture that a tile of a pit belongs to, or -1.
int row_in_pit(const Props& props, int plane, int column, int row) {
    const PropCell& cell = props.cell(plane, column, row);
    const int across = cell.tile % Sheet::kColumns - kLeft, down = cell.tile / Sheet::kColumns - kTop;
    return cell.prop.shape == Prop::kBuilt && across >= 0 && across < kSize && down >= 0 && down < kSize ? down : -1;
}
bool begins(const Props& props, int plane, int column, int row) {
    return row_in_pit(props, plane, column, row) == 0 && props.cell(plane, column, row).tile % Sheet::kColumns == kLeft;
}

}  // namespace

// Its upper edge says how wide it is, and its left one how deep. What lies between them is no part of it.
std::vector<CoalPit> find_coal_pits(const Props& props, int plane) {
    std::vector<CoalPit> pits;
    for (int row = 0; row < props.height; row++) {
        for (int column = 0; column < props.width; column++) {
            if (!begins(props, plane, column, row)) continue;
            CoalPit pit{column, row, 1, 1};
            while (row_in_pit(props, plane, column + pit.columns, row) == 0 && !begins(props, plane, column + pit.columns, row)) pit.columns++;
            while (row_in_pit(props, plane, column, row + pit.rows) > 0) pit.rows++;
            if (pit.columns >= kSize && pit.rows >= kSize) pits.push_back(pit);
        }
    }
    return pits;
}

void add_coal_pit(Modeller& to, double wide, double deep, int seed) {
    constexpr double kStone = 4.6, kApart = 8, kBed = 3;
    const double left = kStone, right = wide - kStone, back = 7.6, front = deep - 6;
    // Rocks beside each other, no two alike. They are black with soot, and the light of the embers is on their inner sides.
    int number = 0;
    const auto lay = [&](double x, double y) {
        const int own = seed + 11 * number++;
        const auto roll = [&](int which) { return chance(own, which, 262); };
        const Modeller::Paint paint = painted(roll(0) < 0.6 ? Box::kSootyStone : roll(0) < 0.85 ? Box::kBlack : Box::kSoot, Matter::kRough, 0.6 + 0.3 * roll(1), 0.4);
        const Fireside fire{{std::clamp(x, left + 12, right - 12), std::clamp(y, back + 10, front - 10), kBed}, painted(Box::kGlow, Matter::kRough, 0.8, 0.9)};
        add_rock(to, {x + roll(2) - 0.5, y + roll(3) - 0.5, 0}, {kStone * (1 + 0.24 * roll(4)), kStone * (0.84 + 0.22 * roll(5)), 7.4 + 3 * roll(6)}, paint, own, false, &fire);
    };
    const auto lay_row = [&](double y) {
        const int steps = std::max(static_cast<int>(std::lround((right - left) / kApart)), 1);
        for (int i = 0; i <= steps; i++) lay(left + (right - left) * i / steps, y);
    };
    lay_row(back);
    add_coals(to, {left + 1.4, back + 2.4}, {right - 1.4, front}, kBed, 2.7, seed, Box::kCoal);
    const int steps = std::max(static_cast<int>(std::lround((front - back) / kApart)), 2);
    for (int i = 1; i < steps; i++) {
        for (const double x : {left, right}) lay(x, back + (front - back) * i / steps);
    }
    lay_row(front);
}

void build_coal_pits(PropBuilder& builder, Props& props, bool fine) {
    for (const int plane : {Props::kLower, Props::kUpper}) {
        for (const CoalPit& pit : find_coal_pits(props, plane)) {
            for (int at = 0; at < pit.columns * pit.rows; at++) {
                const int column = pit.left + at % pit.columns, row = pit.top + at / pit.columns;
                if (row_in_pit(props, plane, column, row) >= 0) props.cells[static_cast<size_t>((plane * props.height + row) * props.width + column)].whole = true;
            }
            const double x = props.x + pit.left * kTile, y = props.y + pit.top * kTile, wide = pit.columns * kTile, deep = pit.rows * kTile, z = plane == Props::kLower ? kLowerFloor : 0;
            const int foot = pit.top + pit.rows;
            std::vector<Corner> corners;
            Modeller to(space_on_floor(x, y, z, 0, 0), fine, corners);
            add_coal_pit(to, wide, deep, static_cast<int>(chance(static_cast<int>(x), static_cast<int>(y), 263) * 4096));
            // The rocks and the ground around it have some of its light.
            add_gleam(corners, {x + wide / 2, y + deep / 2, z + 3}, {wide * 0.8, 0, 0}, {0, -deep * 0.85, 0}, PaintBox::kHotGlow, 0.24);
            builder.add_body({plane == Props::kLower ? Props::kOnLower : Props::kOnUpper, foot, PropBuilder::kBodyTurn, y + deep, x}, corners);
            builder.add_foot(foot, x + wide / 2, y + deep / 2, z, wide / 2 + 3, deep / 2 + 1, 200, false);
        }
    }
}

}  // namespace beyond
