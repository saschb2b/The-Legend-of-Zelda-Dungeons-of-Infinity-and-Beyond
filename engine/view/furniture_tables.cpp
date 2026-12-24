#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/chance.h"
#include "view/furniture.h"
#include "view/models_parts.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

Paint wood(PaintBox::Colour colour, double light = 1, double foot = 0.75) { return painted(colour, Matter::kWood, light, foot); }
// Its grain runs from below to above.
Paint upright(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.7, kGrownUp); }

// The rings of a tree, as wide on every side as the tree has grown there. `around(part)` gives the outline of so much of it.
template <typename Around>
void add_rings(Modeller& to, double z, const Paint& paint, double wide, std::initializer_list<double> parts, Around&& around) {
    for (const double part : parts) {
        const Outline outer = around(part), inner = around(part - wide);
        to.surface(static_cast<int>(outer.size()), 1, paint, [&](double across, double below) {
            const size_t at = static_cast<size_t>(std::lround(across * static_cast<double>(outer.size()))) % outer.size();
            const Dot& dot = (below < 0.5 ? outer : inner)[at];
            return Vector{dot.x, dot.y, z};
        });
    }
}

// Four boards with the same waves as those of the dungeons
void add_waved_table(Modeller& to, int) { add_carved_table(to, {wood(Box::kCopper, 0.96), wood(Box::kOchre, 0.9), wood(Box::kCopper, 1.12), wood(Box::kDark, 0.9)}); }

// One slice of an old tree, on two stubby feet. It has grown in waves, its rings follow them, and in its middle there was a branch.
struct SlabTones {
    Paint rim, top, ring, bark, knot;
};
constexpr double kSlabHigh = 13.2;
void add_slab(Modeller& to, const SlabTones& tones) {
    // As in the game's drawing
    constexpr Dot kEdge[] = {{1, 3}, {2.4, 0.6}, {5.6, 0.2}, {8.6, 0.6}, {10.8, 2.2}, {13, 0.6}, {16, 0.2}, {19, 0.6}, {21.2, 2.2}, {23.4, 0.6}, {26.4, 0.2}, {29.6, 0.6},
                             {31, 3}, {31.2, 6}, {30.2, 8.6}, {31.4, 12}, {30.2, 15.4}, {30.6, 17.4}, {31.2, 19.6}, {30.4, 21.8}, {28.2, 23.4}, {25.6, 24}, {23, 22.8}, {20.6, 20.8},
                             {18.4, 22.8}, {16, 23.9}, {13.6, 22.8}, {11.4, 20.8}, {9, 22.8}, {6.4, 24}, {3.8, 23.4}, {1.6, 21.8}, {0.8, 19.6}, {1.4, 17.4}, {1.8, 15.4}, {0.6, 12}, {1.8, 8.6}, {0.8, 6}};
    const auto around = [&](double part) {
        Outline outline;
        for (const Dot& dot : kEdge) outline.push_back({16 + (dot.x - 16) * part, drawn_line(12 + (dot.y - 12) * part, kSlabHigh)});
        return outline;
    };
    const Dot middle{16, drawn_line(12, kSlabHigh)};
    for (const double x : {7.2, 24.8}) {
        to.block({x - 3.4, 9, 0}, {x + 3.4, 13, 5}, 0.8, tones.bark);
        to.tapered({x - 2.6, 24.4, x + 2.6, 30.2, 0}, {x - 3.8, 23.4, x + 3.8, 30.6, 6}, 1.2, tones.bark);
        to.ball({x, 29.2, 2.6}, {2.6, 1.7, 1.7}, tones.top);  // worn by many shoes
    }
    to.plate(around(0.955), middle, 4.6, 11, 1.2, tones.bark);
    to.plate(around(1), middle, 9.8, kSlabHigh, 1.1, tones.rim);
    to.plate(around(0.87), middle, 12.6, kSlabHigh + 0.12, 0.25, tones.top);
    add_rings(to, kSlabHigh + 0.16, tones.ring, 0.055, {0.76, 0.58, 0.40, 0.24}, around);
    to.plate(oval(middle, 2.1, 2.3, 10), middle, kSlabHigh, kSlabHigh + 0.24, 0.1, tones.knot);
    if (!to.is_fine()) return;
    // It has cracked while it dried.
    const auto crack = [&](std::initializer_list<Dot> dots) {
        std::vector<Dot> all;
        for (const Dot& dot : dots) all.push_back({dot.x, drawn_line(dot.y, kSlabHigh)});
        add_groove(to, all, kSlabHigh + 0.16, 0.6, tones.knot, tones.rim);
    };
    crack({{18.4, 11.2}, {21.6, 10.6}, {25.4, 11.4}, {28.6, 10.8}});
    crack({{13.4, 13.4}, {10.4, 15.8}, {7.4, 16.8}});
}
void add_slab_table(Modeller& to, int) { add_slab(to, {wood(Box::kHoney, 0.92), wood(Box::kBrown, 1.02), wood(Box::kDark), wood(Box::kDark, 0.95), wood(Box::kUmber, 0.8)}); }

// Dark, and somebody has not finished what is on the plate. Nobody else wants to.
void add_dark_table(Modeller& to, int) {
    add_slab(to, {wood(Box::kOlive, 0.95), wood(Box::kBark, 0.95), wood(Box::kUmber, 0.72), wood(Box::kUmber, 0.72), wood(Box::kUmber, 0.5)});
    const double y = drawn_line(8.6, kSlabHigh);
    const Paint black = painted(Box::kBlack, Matter::kGlaze, 1.05), skin = painted(Box::kLeaf, Matter::kGlaze, 1.1), bread = painted(Box::kTan, Matter::kClay, 0.95);
    to.turned(10.4, y, {{3.4, kSlabHigh}, {5.6, kSlabHigh + 0.5}, {6.6, kSlabHigh + 1.4}, {6.2, kSlabHigh + 1.7}, {4.6, kSlabHigh + 0.9}, {0.01, kSlabHigh + 0.8}}, black, 0.94);
    if (to.is_fine()) to.rod({{{5.2, y + 3.4, kSlabHigh + 1.5}, 0.3}, {{10.4, y + 5.9, kSlabHigh + 1.6}, 0.5}, {{15.6, y + 3.4, kSlabHigh + 1.5}, 0.3}}, painted(Box::kTan, Matter::kGlaze, 0.9));
    // It still has all of its legs.
    for (const double side : {-1.0, 1.0}) {
        for (const double end : {-1.0, 1.0}) {
            to.ball({10.4 + side * 1.9, y + end * 1.6, kSlabHigh + 1.5}, {0.9, 0.9, 0.7}, bread);
            to.ball({10.4 + side * (end < 0 ? 3.4 : 2), y + (end < 0 ? -0.8 : 2.9), kSlabHigh + 1.3}, {0.9, 0.9, 0.6}, skin);
        }
    }
    to.ball({10.4, y - 0.4, kSlabHigh + 1.6}, {1.9, 2.1, 1.5}, skin);
    add_bottle(to, {23, 24.4, kSlabHigh}, 10.4, Box::kSpice);
}

// Two heavy planks that four pegs hold, as thick as an arm
void add_pegged_table(Modeller& to, int) { add_bench(to, {wood(Box::kHoney, 0.9), wood(Box::kBrown), wood(Box::kPine, 0.95), wood(Box::kUmber, 0.9)}); }

// A slice of a round trunk that still stands on its roots
void add_trunk_table(Modeller& to, int seed) {
    constexpr double kHigh = 13.2, kX = 11.6;
    const double line = drawn_line(12.7, kHigh);
    const Paint bark = upright(Box::kDark, 0.9), root = upright(Box::kDark, 0.62), top = wood(Box::kHoney, 0.92), ring = wood(Box::kBrown, 0.95), dark = wood(Box::kUmber, 0.8), hollow = painted(Box::kBlack, Matter::kRough, 0.5, 1);
    // No tree is quite round.
    const auto around = [&](double part, int dots) {
        Outline outline;
        for (int i = 0; i < dots; i++) {
            const double angle = 2 * kPi * i / dots, own = 0.3 * std::sin(angle * 3 + seed) + 0.2 * std::sin(angle * 5 + 2.0 * seed);
            outline.push_back({kX + std::cos(angle) * (10.8 + own) * part, line + std::sin(angle) * (10.4 + own) * part});
        }
        return outline;
    };
    const int dots = to.is_fine() ? 28 : 12;
    to.plate(around(0.8, dots), {kX, line}, 0, 6, 0.1, hollow);
    for (const double side : {-1.0, 1.0}) to.rod({{{kX + side * 7, line + 4.6, 7}, 3.2}, {{kX + side * 8.2, line + 5.8, 3.4}, 2.4}, {{kX + side * 9.2, line + 6.8, 0.9}, 1.7}}, root);
    to.rod({{{kX, line + 7, 7}, 3.8}, {{kX + 0.2, line + 8.8, 3.4}, 2.6}, {{kX + 0.6, line + 10, 0.9}, 1.8}}, root);
    // Its bark, a little narrower where the roots begin
    const int rows = to.is_fine() ? 3 : 1;
    to.surface(dots, rows, bark, [&](double across, double below) {
        const double angle = kPi * (1.1 - 1.2 * across), part = 0.98 - 0.1 * below * below;
        return Vector{kX + std::cos(angle) * 10.9 * part, line + std::sin(angle) * 10.5 * part, 11.4 - 7.4 * below};
    });
    to.plate(around(1, dots), {kX, line}, 10, kHigh, 1.2, top);
    add_rings(to, kHigh + 0.04, ring, 0.07, {0.84, 0.58, 0.33}, [&](double part) { return around(part, to.is_fine() ? 24 : 12); });
    if (!to.is_fine()) return;
    add_rings(to, kHigh + 0.04, ring, 0.025, {0.94, 0.70, 0.46, 0.17}, [&](double part) { return around(part, 24); });
    add_groove(to, {{kX + 3, line + 2.4}, {kX + 5.4, line + 5.2}, {kX + 8.4, line + 6.4}}, kHigh + 0.06, 0.8, dark, top);
    add_groove(to, {{kX - 4, line - 1.4}, {kX - 7, line - 2.2}}, kHigh + 0.06, 0.5, dark, top);
}
// A ham on its board, a knife, and a candle in a blue cup
void add_laid_trunk(Modeller& to, int seed) {
    add_trunk_table(to, seed);
    constexpr double kHigh = 13.2;
    const Paint fat = painted(Box::kCreamStone, Matter::kGlaze, 0.95), meat = painted(Box::kRed, Matter::kGlaze, 1.05), board = wood(Box::kUmber, 0.95), blue = painted(Box::kPaleGlass, Matter::kGlaze, 1.05);
    const double foot = drawn_line(16, kHigh);
    to.plate(rounded(2.8, foot - 9.4, 11, foot, 2), {6.9, foot - 4.7}, kHigh - 0.2, kHigh + 0.9, 0.4, board);
    to.ball({7, foot - 4.2, kHigh + 1.6}, {3.6, 3.4, 1.8}, fat);
    to.ball({7, foot - 5, kHigh + 2.4}, {3.1, 2.7, 1.9}, meat);
    if (to.is_fine()) {
        to.rod({{{4.2, foot - 1.4, kHigh + 1.4}, 0.5}, {{7, foot - 0.8, kHigh + 1.6}, 0.6}, {{9.6, foot - 1.6, kHigh + 1.4}, 0.5}}, painted(Box::kStraw, Matter::kGlaze));
        to.rod({{{9.4, foot + 2, kHigh + 0.4}, 0.6}, {{10.6, foot - 0.4, kHigh + 0.5}, 0.55}}, board);
        to.rod({{{10.7, foot - 0.6, kHigh + 0.5}, 0.4}, {{12.4, foot - 4.6, kHigh + 0.5}, 0.25}}, painted(Box::kPaleSteel, Matter::kSteel, 0.9));
    }
    // Its flame moves (fires.h).
    to.turned(17.2, 19, {{1.9, kHigh}, {2.6, kHigh + 0.6}, {2.8, kHigh + 2.6}, {2.5, kHigh + 2.8}, {2.2, kHigh + 2.2}, {0.01, kHigh + 2.1}}, blue, 0.88);
    to.turned(17.2, 19, {{1.4, kHigh + 1.6}, {1.3, 18.2}, {1, 18.7}, {0.01, 18.6}}, painted(Box::kLinen, Matter::kClay, 0.95), 0.88);
    to.rod({{{17.2, 19, 18.4}, 0.16}, {{17.3, 19, 19.6}, 0.12}}, painted(Box::kBlack, Matter::kRough));
}

// Two stools of staves: one with four corners and a pale rim, one that is round
constexpr double kStoolHigh = 8.3;
double stool_line(double row) { return (row - 2.74 + kStoolHigh * 0.559) / 0.829; }  // of a drawing with sixteen rows (drawn_line)
void add_staves(Modeller& to, double middle, double front, bool is_round) {
    const Paint light = upright(Box::kBrown, 0.95);
    if (!to.is_fine()) return;
    for (const double x : {-3.7, 0.0, 3.7}) to.block({middle + x - 0.7, front - (is_round ? x * x * 0.09 : 0) - 0.4, 0.3}, {middle + x + 0.7, front - (is_round ? x * x * 0.09 : 0) + 0.3, 5.6}, 0.25, light);
}
void add_square_stool(Modeller& to, int) {
    const Paint pale = wood(Box::kPine, 0.92), dark = wood(Box::kDark, 0.95), honey = wood(Box::kHoney, 0.88), brown = wood(Box::kBrown), stave = upright(Box::kDark, 0.85);
    const double back = stool_line(1), front = stool_line(11.2), middle = (back + front) / 2;
    const auto square = [&](double in, double round) { return rounded(1.9 + in, back + in, 14.1 - in, front - in, round); };
    to.block({2.8, back + 1.4, 0}, {13.2, front - 0.7, 6}, 1.2, stave);
    add_staves(to, 8, front - 0.7, false);
    to.plate(square(0, 2.6), {8, middle}, 5.4, kStoolHigh, 0.9, pale);
    to.plate(square(1.3, 1.8), {8, middle}, kStoolHigh - 0.3, kStoolHigh + 0.06, 0.05, dark);
    to.plate(square(2.3, 1.2), {8, middle}, kStoolHigh - 0.2, kStoolHigh + 0.12, 0.05, honey);
    if (!to.is_fine()) return;
    to.plate(square(3.3, 0.8), {8, middle}, kStoolHigh - 0.2, kStoolHigh + 0.16, 0.05, brown);
    to.plate(square(4, 0.6), {8, middle}, kStoolHigh - 0.2, kStoolHigh + 0.20, 0.05, honey);
    to.plate(oval({8, middle}, 0.8, 0.7, 8), {8, middle}, kStoolHigh, kStoolHigh + 0.24, 0.05, dark);
}
void add_round_stool(Modeller& to, int seed) {
    const Paint honey = wood(Box::kHoney, 0.92), dark = wood(Box::kDark, 0.95), brown = wood(Box::kBrown), stave = upright(Box::kDark, 0.85);
    const double line = stool_line(6);
    const auto around = [&](double part) { return oval({8, line}, 6.4 * part, 5.9 * part, to.is_fine() ? 20 : 10); };
    to.turned(8, line, {{5.8, 0}, {6.4, 2.6}, {6.2, 6}}, stave, 0.92);
    add_staves(to, 8, line + 5.7, true);
    to.plate(around(1), {8, line}, 5.4, kStoolHigh, 0.9, honey);
    add_rings(to, kStoolHigh + 0.04, dark, 0.13, {0.80}, around);
    add_rings(to, kStoolHigh + 0.04, brown, 0.10, {0.50}, around);
    if (!to.is_fine()) return;
    add_rings(to, kStoolHigh + 0.04, brown, 0.04, {0.94, 0.62, 0.30}, around);
    const double turn = 6 * chance(seed, 0, 199);
    add_groove(to, {{8 + std::cos(turn) * 1.2, line + std::sin(turn) * 1.1}, {8 + std::cos(turn + 0.2) * 3.6, line + std::sin(turn + 0.2) * 3.2}, {8 + std::cos(turn) * 5.4, line + std::sin(turn) * 5}}, kStoolHigh + 0.06, 0.4, dark, honey);
}

constexpr VillageBody kTables[] = {{50, 76, add_waved_table, 16, 19, 18, 14, false}, {54, 76, add_slab_table, 16, 18, 18, 15, true}, {58, 76, add_dark_table, 16, 18, 18, 15, true},
                                   {62, 76, add_pegged_table, 16, 19, 18, 14.4, false}, {66, 76, add_trunk_table, 11.6, 18.4, 13, 12, true}, {69, 76, add_laid_trunk, 11.6, 18.4, 13, 12, true},
                                   {50, 86, add_square_stool, 8, 10.4, 8.8, 7.6, false}, {50, 88, add_round_stool, 8, 10.6, 8.8, 7.4, true}};

}  // namespace

const VillageBody* find_table(int column, int row) {
    for (const VillageBody& table : kTables) {
        if (table.column == column && table.row == row) return &table;
    }
    return nullptr;
}

}  // namespace beyond
