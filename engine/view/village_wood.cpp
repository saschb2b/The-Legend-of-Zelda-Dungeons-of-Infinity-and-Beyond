#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/paint_box.h"
#include "view/solids.h"
#include "view/village_models.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Knot = Modeller::Knot;
using Box = PaintBox;

Paint wood(PaintBox::Colour colour, double light = 1, double foot = 0.75) { return painted(colour, Matter::kWood, light, foot); }
// Its grain runs from below to above.
Paint upright(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.75, kGrownUp); }

// Water that has stood in wood for long: dark, and it shines where the light falls on its small waves.
void add_still_water(Modeller& to, double left, double top, double right, double bottom, double z) {
    to.surface(to.is_fine() ? 16 : 8, to.is_fine() ? 12 : 6, painted(Box::kDarkSlate, Matter::kGlass, 0.5, 1), [&](double across, double below) {
        const double x = left + (right - left) * across, y = top + (bottom - top) * below;
        return Vector{x, y, z + 0.10 * std::sin(y * 2.1 + std::sin(x * 0.5) * 1.6) + 0.05 * std::sin(x * 0.9 + y * 0.7)};
    });
}

// Boards around a long trough on four feet
void add_trough(Modeller& to, int seed) {
    const Paint light = wood(Box::kStraw), board = wood(Box::kBrown), dark = wood(Box::kBark), deep = wood(Box::kHollow, 1, 0.8);
    for (const double y : {10.0, 20.4}) {
        for (const double x : {4.4, 24.8}) to.tapered({x - 0.4, y - 0.4, x + 3.2, y + 2.4, 0}, {x, y, x + 2.8, y + 2, 5}, 0.6, dark);
    }
    to.tapered({3, 9.6, 29, 21.6, 3.6}, {1.6, 8.6, 30.4, 22.4, 9.6}, 0.8, dark);
    // Two boards on its long side, held by straps
    Modeller front = to.upright({0, 22.4, 0});
    front.block({1.8, -9.6, -0.6}, {30.2, -7, 0.5}, 0.5, board);
    front.block({2.4, -6.8, -1.2}, {29.6, -4.2, 0.1}, 0.5, wood(Box::kBark, 1.1));
    for (const double x : {5.6 + chance(seed, 0, 41), 24.4 - chance(seed, 0, 42)}) front.block({x, -10, -0.6}, {x + 2, -3.8, 1}, 0.4, light);
    to.block({4, 11, 9}, {28, 20, 9.7}, 0.2, deep);
    to.block({0.8, 7.8, 9.2}, {31.2, 10.8, 12}, 0.8, light);
    add_still_water(to, 3.4, 10.6, 28.6, 20.6, 10.2);
    to.block({0.9, 9.6, 9.2}, {3.7, 21.6, 11.9}, 0.8, board);
    to.block({28.3, 9.6, 9.2}, {31.1, 21.6, 11.9}, 0.8, board);
    to.block({0.6, 20.2, 9.2}, {31.4, 23, 12.1}, 0.8, light);
}

// A square tub of staves
void add_square_tub(Modeller& to, int) {
    const Paint light = wood(Box::kTan, 0.9), stave = upright(Box::kBrown), dark = upright(Box::kDark), hoop = painted(Box::kIron, Matter::kIron, 0.8), deep = wood(Box::kHollow, 1, 0.8);
    to.tapered({2.6, 8.6, 21.4, 23, 0}, {1.8, 7.8, 22.2, 23.6, 9.4}, 1, dark);
    Modeller front = to.upright({0, 23.4, 0});
    for (int i = 0; i < 5; i++) front.block({2.4 + i * 3.9, -9.6, -0.5}, {6 + i * 3.9, -0.4, 0.5 - 0.2 * (i % 2)}, 0.6, i % 2 ? stave : dark);
    front.block({1.8, -7.6, 0.3}, {22.2, -6.2, 1}, 0.4, hoop);
    front.block({2, -2.8, 0.3}, {22, -1.5, 1}, 0.4, hoop);
    to.block({4, 10, 9}, {20, 21, 9.4}, 0.2, deep);
    to.block({0.8, 6.8, 9}, {23.2, 9.8, 12}, 0.9, light);
    add_still_water(to, 3.4, 9.6, 20.6, 21.6, 9.9);
    to.block({0.9, 8.6, 9}, {3.9, 22.6, 11.9}, 0.9, stave);
    to.block({20.1, 8.6, 9}, {23.1, 22.6, 11.9}, 0.9, stave);
    to.block({0.7, 21.4, 9}, {23.3, 24.2, 12.1}, 0.9, light);
}

// Half a trunk on two feet. Many have sat there.
void add_bench(Modeller& to, int seed) {
    const Paint light = wood(Box::kStraw), bark = wood(Box::kBark), dark = wood(Box::kOlive, 0.8);
    for (const double x : {4.0, 22.0}) to.tapered({x, 6, x + 6, 14.6, 0}, {x + 0.6, 6.4, x + 5.4, 14, 5}, 1, bark);
    to.rod({{{1.6, 10.2, 5.4}, 3.4}, {{16, 10.2, 5.4}, 3.6}, {{30.4, 10.2, 5.4}, 3.4}}, bark);
    to.block({0.6, 4.8, 5.8}, {31.4, 15.4, 8.2}, 1, light);
    if (!to.is_fine()) return;
    // The rings of its years run along it, around a knot.
    const double knot = 9 + 14 * chance(seed, 0, 43);
    for (int i = 0; i < 4; i++) {
        const double y = 6.6 + i * 2.3, away = i < 2 ? -1 : 1;
        std::vector<Knot> line;
        for (int step = 0; step <= 8; step++) {
            const double x = 2.2 + step * 3.45, near = std::exp(-(x - knot) * (x - knot) / 9);
            line.push_back({{x, y + away * near * (i == 1 || i == 2 ? 1.2 : 0.6), 8.15}, 0.16});
        }
        to.rod(line, dark);
    }
    to.cord(oval({knot, 10.1}, 1.3, 0.8, 10), 8.15, 0.2, dark);
}

// This one ends a fence, or stands in one from west to east.
void add_fence_post(Modeller& to, int seed) { add_post(to, 3.8 + 0.4 * chance(seed, 0, 44), 11, 12.4 - 1.4 * chance(seed, 0, 45)); }
// From this one a rail goes on to the south.
void add_fence_way(Modeller& to, int seed) {
    add_fence_post(to, seed);
    to.rod({{{4, 14, 8.6}, 1.6}, {{4.3, 18, 8.4}, 1.7}, {{4, 24, 8.6}, 1.6}}, wood(Box::kStraw, 0.92));
}
void add_fence_rail(Modeller& to, int seed) {
    const double sunk = 0.5 * chance(seed, 0, 46);
    to.rod({{{-1.4, 11, 8.8}, 1.7}, {{4, 11.2, 8.6 - sunk}, 1.9}, {{9.4, 11, 8.8}, 1.7}}, wood(Box::kStraw, 0.92));
    if (to.is_fine()) to.rod({{{0.6, 12.5, 9.2}, 0.25}, {{4.4, 12.8, 8.5 - sunk}, 0.3}, {{7.6, 12.6, 9}, 0.25}}, wood(Box::kBark));
}

// The board over a gate of the palisade. Nobody reads its signs any more.
void add_gate_board(Modeller& to, int) {
    const Paint light = wood(Box::kTan), face_of = wood(Box::kBrown), dark = wood(Box::kBark);
    Modeller board = to.leaning({24, 36, 40}, 0.3);
    const auto bent = [](double x) { return x * x * 0.006; };
    const auto beam = [&](double y, double thick, double z, const Paint& paint) {
        std::vector<Knot> knots;
        for (int i = -4; i <= 4; i++) knots.push_back({{i * 5.9, y + bent(i * 5.9), z}, thick});
        board.rod(knots, paint);
    };
    Outline face;
    for (int i = -4; i <= 4; i++) face.push_back({i * 5.4, -8.6 + bent(i * 5.4)});
    for (int i = 4; i >= -4; i--) face.push_back({i * 5.4, 2.6 + bent(i * 5.4)});
    board.plate(face, {0, -2}, -1.4, 0.4, 0.5, face_of);
    beam(-9.4, 2, 0.4, light);
    beam(3.2, 1.6, 0.4, light);
    for (int i = 0; i < 8; i++) {
        const double x = -16.8 + i * 4.8, y = -3 + bent(x);
        board.block({x - 1.4, y - 2.4, 0.3}, {x + 1.4, y - 1.4, 0.9}, 0.3, dark);
        board.block({x - (i % 3 ? 0.5 : 1.4), y - 2.4, 0.3}, {x + (i % 2 ? 1.4 : 0.4), y + 2.6, 0.9}, 0.3, dark);
    }
    // A smaller one hangs below it.
    for (const double x : {-5.0, 5.0}) board.rod({{{x, 3, 0}, 0.4}, {{x, 7, 0}, 0.4}}, dark);
    board.block({-8, 6.4, -0.8}, {8, 9.8, 0.6}, 0.6, light);
}

constexpr VillageBody kBodies[] = {{26, 86, add_trough, 16, 16.5, 17, 8, false}, {27, 89, add_square_tub, 12, 16.5, 13, 9.5, false}, {26, 82, add_bench, 16, 10.5, 17, 6.5, false},
                                   {26, 84, add_fence_post, 4, 11.6, 5.4, 4.2, true}, {29, 84, add_fence_way, 4, 13, 5, 7, true}, {27, 84, add_fence_rail, 4, 13, 5.4, 2.6, false},
                                   {28, 84, add_fence_rail, 4, 13, 5.4, 2.6, false}, {19, 76, add_gate_board, 0, 0, 0, 0, false}};

}  // namespace

void add_post(Modeller& to, double x, double y, double high) {
    const Paint bark = upright(Box::kOlive, 0.82), cut = wood(Box::kStraw), ring = wood(Box::kBark);
    to.turned(x, y, {{3.5, 0}, {3.3, 1.6}, {3.2, high - 4.4}, {3.5, high - 1}, {3.1, high}, {0.01, high + 0.1}}, bark);
    to.plate(oval({x, y}, 2.9, 2.9, 12), {x, y}, high - 0.4, high + 0.3, 0.3, cut);
    if (!to.is_fine()) return;
    to.cord(oval({x + 0.1, y + 0.1}, 1.9, 1.8, 10), high + 0.28, 0.16, ring);
    to.cord(oval({x + 0.2, y + 0.1}, 0.9, 0.9, 8), high + 0.28, 0.16, ring);
}

// Its point is cut anew from time to time, so it is lighter.
void add_stake(Modeller& to, int rows, int seed) {
    const double high = rows * 8 * kSolidRise - 6 - 3 * chance(seed, 0, 47), aside = 0.5 * chance(seed, 0, 48) - 0.25, thick = 3.8 + 0.3 * chance(seed, 0, 49);
    const Paint bark = upright(Box::kBrown, 0.80 + 0.2 * chance(seed, 0, 50)), cut = upright(Box::kTan);
    to.turned(aside, -4, {{thick + 0.2, 0}, {thick, 4}, {thick, high - 14}, {thick - 0.1, high - 2}, {thick - 0.5, high}}, bark);
    to.turned(aside, -4, {{thick - 0.4, high - 0.4}, {2.2, high + 3.2}, {0.4, high + 6}}, cut);
    if (!to.is_fine()) return;
    // Where the bark has cracked
    Modeller front = to.upright({aside, -4 + thick * 0.9, 0});
    for (int i = 0; i < 2; i++) {
        const double x = -1.8 + 3.2 * chance(seed, i, 51), top = -high + 6 + 20 * chance(seed, i, 52);
        front.rod({{{x, top, 0.1}, 0.14}, {{x + 0.4, top + 5, 0.25}, 0.24}, {{x + 0.1, top + 11, 0.1}, 0.14}}, wood(Box::kBark, 0.8));
    }
}

const VillageBody* find_wooden_body(int column, int row) {
    for (const VillageBody& one : kBodies) {
        if (one.column == column && one.row == row) return &one;
    }
    return nullptr;
}

}  // namespace beyond
