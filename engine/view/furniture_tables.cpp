#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/furniture.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

Paint wood(PaintBox::Colour colour, double light = 1, double foot = 0.75) { return painted(colour, Matter::kWood, light, foot); }
// Its grain runs from below to above.
Paint upright(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.7, kGrownUp); }
Paint cloth(PaintBox::Colour colour, double light = 1, double foot = 0.85) { return painted(colour, Matter::kCloth, light, foot); }

void add_legs(Modeller& to, double left, double back, double right, double front, double high, double thick, const Paint& paint) {
    for (const double y : {back, front - thick}) {
        for (const double x : {left, right - thick}) to.tapered({x + 0.3, y + 0.3, x + thick - 0.3, y + thick - 0.3, 0}, {x, y, x + thick, y + thick, high}, 0.5, paint);
    }
}

// The rings of a tree, as wide on every side as the tree has grown there. `around(part)` gives the outline of so much of it.
template <typename Around>
void add_rings(Modeller& to, double z, const Paint& paint, std::initializer_list<double> parts, Around&& around) {
    for (const double part : parts) {
        const Outline outer = around(part), inner = around(part - 0.035);
        to.surface(static_cast<int>(outer.size()), 1, paint, [&](double across, double below) {
            const size_t at = static_cast<size_t>(std::lround(across * static_cast<double>(outer.size()))) % outer.size();
            const Dot& dot = (below < 0.5 ? outer : inner)[at];
            return Vector{dot.x, dot.y, z};
        });
    }
}

// A woven cloth lies over it, with a pattern of diamonds and a hem that hangs in small folds.
void add_laid_table(Modeller& to, int seed) {
    constexpr double kBack = 7.4, kFront = 31.6, kHigh = 10.2, kHang = 6.2;
    const Paint weave = cloth(Box::kCopper, 0.86), dark = cloth(Box::kOchre, 1.05), leg = upright(Box::kDark);
    add_legs(to, 1.4, 9, 30.6, 31, 8, 3.2, leg);
    to.block({0.8, 8, 6}, {31.2, 31.2, 9.8}, 0.8, wood(Box::kDark));
    const double phase = 6 * chance(seed, 0, 194);
    const auto fold = [&](double x, double over) { return over * (0.55 * std::sin(x * 0.85 + phase) + 0.30 * std::sin(x * 1.9 + phase * 2)); };
    // From its back over the top and down before the front
    const auto lie = [&](double x, double along, double more) {
        const double deep = kFront - kBack, over = std::max(along - deep, 0.0);
        const double hang = kHang + 0.5 * std::sin(x * 0.4 + phase);
        if (along <= deep) return Vector{x, kBack + along, kHigh + more + 0.12 * std::sin(x * 0.5 + along * 0.7 + phase)};
        return Vector{x, kFront + 0.7 + more + fold(x, over / kHang), kHigh - 0.5 - over / kHang * hang};
    };
    const int columns = to.is_fine() ? 26 : 8;
    to.surface(columns, 8, weave, [&](double across, double below) {
        constexpr double kAlong[] = {0, 8, 16, 22, 24.2, 25.2, 27, 29, 30.4};
        return lie(-0.7 + 33.4 * across, kAlong[std::lround(below * 8)], 0);
    });
    if (!to.is_fine()) return;
    const auto stripe = [&](double along, double wide) {
        to.surface(columns, 1, dark, [&](double across, double below) { return lie(-0.7 + 33.4 * across, along + below * wide, 0.10); });
    };
    for (const double along : {1.4, 21.0}) stripe(along, 1.2);
    for (int i = 0; i < 3; i++) {
        const double x = 6 + i * 10, y = kBack + 12.2;
        to.plate({{x, y - 6.4}, {x + 4.6, y}, {x, y + 6.4}, {x - 4.6, y}}, {x, y}, kHigh, kHigh + 0.24, 0.05, dark);
        to.plate({{x, y - 3.6}, {x + 2.6, y}, {x, y + 3.6}, {x - 2.6, y}}, {x, y}, kHigh + 0.1, kHigh + 0.34, 0.05, weave);
        to.plate({{x, y - 1.6}, {x + 1.2, y}, {x, y + 1.6}, {x - 1.2, y}}, {x, y}, kHigh + 0.2, kHigh + 0.44, 0.05, dark);
    }
    for (int i = 0; i < 2; i++) {
        const double x = 11 + i * 10;
        for (const double y : {kBack + 6.2, kBack + 18.2}) to.plate({{x, y - 2.4}, {x + 1.8, y}, {x, y + 2.4}, {x - 1.8, y}}, {x, y}, kHigh + 0.1, kHigh + 0.26, 0.05, dark);
    }
    stripe(28.6, 1.1);
}

// Cut from one thick board, with four round corners and a star of darker wood in its middle
void add_carved(Modeller& to, const Paint& top, const Paint& rim, const Paint& dark, const Paint* star, int seed) {
    constexpr double kY = 21.2, kHigh = 13.2;
    const auto shape = [&](double less) {
        Outline outline;
        const int dots = to.is_fine() ? 32 : 16;
        for (int i = 0; i < dots; i++) {
            const double angle = 2 * kPi * i / dots, corner = std::pow(std::fabs(std::sin(2 * angle)), 1.5);
            outline.push_back({16 + std::cos(angle) * (13.6 + 3.8 * corner - less), kY + std::sin(angle) * (9.4 + 3.2 * corner - less)});
        }
        return outline;
    };
    for (const double x : {6.4, 25.6}) {
        for (const double y : {13.4, 29.0}) to.turned(x, y, {{3, 0}, {3.4, 1.8}, {2.4, 4}, {3.2, 7.6}, {3, 10.2}}, dark);
    }
    to.plate(shape(0.7), {16, kY}, 7.8, 10.8, 0.9, dark);
    to.plate(shape(0), {16, kY}, kHigh - 3, kHigh, 1.1, top);
    if (!to.is_fine()) return;
    to.cord(shape(2.3), kHigh - 0.1, 0.4, rim);
    if (!star) return;
    Outline rays;
    for (int i = 0; i < 16; i++) {
        const double angle = 2 * kPi * i / 16 + 0.05 * chance(seed, 0, 195), far = i % 2 ? 2.4 : i % 4 ? 5 : 7;
        rays.push_back({16 + std::cos(angle) * far * 1.2, kY + std::sin(angle) * far * 0.9});
    }
    to.plate(rays, {16, kY}, kHigh - 0.2, kHigh + 0.16, 0.1, *star);
}
void add_star_table(Modeller& to, int seed) {
    const Paint star = wood(Box::kUmber);
    add_carved(to, wood(Box::kBrown, 1.1), wood(Box::kHoney, 0.8), wood(Box::kDark), &star, seed);
}

// Somebody has not finished what is on the plate, and nobody else wants to.
void add_dark_table(Modeller& to, int seed) {
    add_carved(to, wood(Box::kBark), wood(Box::kOlive, 0.9), wood(Box::kUmber), nullptr, seed);
    to.turned(10.4, 18.6, {{4.4, 13}, {6.6, 14}, {6.2, 14.4}, {4.8, 13.7}, {0.01, 13.6}}, painted(Box::kBlack, Matter::kGlaze, 1.5), 0.9);
    to.turned(10.4, 18.6, {{4, 13.6}, {3, 14.6}, {0.01, 15}}, painted(Box::kForest, Matter::kGlaze, 0.95), 0.9);
    add_bottle(to, {23.4, 22.4, 13.2}, 9.4, Box::kSpice);
}

// Planks on two trestles, held together by a batten at each end
void add_plank_table(Modeller& to, int seed) {
    const Paint dark = wood(Box::kDark), leg = upright(Box::kDark, 1.1);
    constexpr double kHigh = 14.8, kBack = 12.4, kPlank = 5;
    add_legs(to, 2.4, 14, 29.6, 31.4, kHigh - 2.6, 3.4, leg);
    to.block({3.4, 28.6, 3.4}, {28.6, 30.4, 5.6}, 0.5, dark);
    for (const double x : {2.2, 26.6}) to.block({x, kBack + 0.6, kHigh - 4}, {x + 3.2, kBack + 4 * kPlank - 0.4, kHigh - 2}, 0.5, dark);
    for (int i = 0; i < 4; i++) {
        const double own = chance(seed, i, 196), y = kBack + i * kPlank;
        const Paint plank = own < 0.3 ? wood(Box::kPine, 0.66) : wood(Box::kHoney, 0.66 + 0.16 * own);
        to.block({-0.4 + 0.9 * chance(seed, i, 197), y, kHigh - 2.4}, {32.4 - 0.9 * chance(seed, i, 198), y + kPlank - 0.2, kHigh + 0.25 * own - 0.2}, 0.55, plank);
    }
    if (!to.is_fine()) return;
    for (const double x : {3.8, 28.2}) {
        for (int i = 0; i < 4; i++) to.ball({x, kBack + (i + 0.5) * kPlank, kHigh}, {0.55, 0.5, 0.35}, dark);
    }
}

// A slice of a thick trunk
void add_trunk_table(Modeller& to, int seed) {
    constexpr double kY = 21.4;
    const Paint bark = upright(Box::kDark), top = wood(Box::kHoney, 0.84), ring = wood(Box::kBrown, 0.98);
    // No tree is quite round.
    const auto around = [&](double part, int dots) {
        Outline outline;
        for (int i = 0; i < dots; i++) {
            const double angle = 2 * kPi * i / dots, own = 0.5 * std::sin(angle * 3 + seed) + 0.35 * std::sin(angle * 5 + 2.0 * seed) + 1.3 * std::fabs(std::sin(2 * angle));
            outline.push_back({12 + std::cos(angle) * (10.9 + own) * part, kY + std::sin(angle) * (9.2 + own * 0.8) * part});
        }
        return outline;
    };
    const int dots = to.is_fine() ? 26 : 12;
    to.plate(around(0.91, dots), {12, kY}, 0, 10, 0.1, bark);
    to.plate(around(1, dots), {12, kY}, 8, 12.8, 1, bark);
    to.plate(around(0.93, dots), {12, kY}, 12, 13.2, 0.4, top);
    if (!to.is_fine()) return;
    add_rings(to, 13.24, ring, {0.80, 0.63, 0.49, 0.33, 0.20}, [&](double part) { return around(part, 20); });
    to.rod({{{12.6, 21.6, 13.2}, 0.14}, {{17, 24.4, 13.2}, 0.24}, {{20.4, 26.2, 13.2}, 0.1}}, wood(Box::kDark));
}
// Lunch: a loaf, cheese, a mug and a plate
void add_laid_trunk(Modeller& to, int seed) {
    add_trunk_table(to, seed);
    const Paint crust = painted(Box::kSpice, Matter::kClay, 1.05), cut = painted(Box::kCreamStone, Matter::kClay, 0.9);
    to.turned(7.6, 18, {{2.6, 13.2}, {4, 13.8}, {3.8, 14.1}, {0.01, 13.7}}, painted(Box::kRose, Matter::kGlaze), 0.85);
    to.ball({7.6, 17.8, 14.8}, {2.2, 1.5, 1.2}, painted(Box::kMeat, Matter::kClay, 1.1));
    to.block({5.4, 23, 13.1}, {12.4, 26.8, 15.8}, 1.4, crust, 0.9);
    to.block({12.2, 23.4, 13.1}, {12.9, 26.4, 15.6}, 0.3, cut);
    // A candle in a blue bowl. Its flame moves (fires.h).
    to.turned(17.2, 19, {{1.9, 13.2}, {2.9, 14}, {3.2, 15.6}, {2.8, 15.7}, {2.4, 15}, {0.01, 14.9}}, painted(Box::kSky, Matter::kGlaze), 0.85);
    to.turned(17.2, 19, {{1.5, 14.8}, {1.4, 18.2}, {1.1, 18.7}, {0.01, 18.6}}, painted(Box::kLinen, Matter::kClay, 0.95), 0.85);
    to.rod({{{17.2, 19, 18.4}, 0.16}, {{17.3, 19, 19.6}, 0.12}}, painted(Box::kBlack, Matter::kRough));
}

// A stool: a shorter slice, on which many have sat
void add_stool(Modeller& to, int seed) {
    const Paint bark = upright(Box::kUmber, 1.15), top = wood(Box::kHoney, 0.8), ring = wood(Box::kBrown, 0.95);
    constexpr double kY = 10.8;
    to.turned(8, kY, {{6.4, 0}, {6, 1.8}, {6.1, 4.4}, {7, 5.8}, {7, 7.2}, {6.4, 7.9}, {0.01, 8}}, bark, 0.84);
    to.plate(oval({8, kY}, 6.3, 5.3, to.is_fine() ? 18 : 10), {8, kY}, 7.2, 8.3, 0.5, top);
    if (!to.is_fine()) return;
    add_rings(to, 8.34, ring, {0.80, 0.57, 0.31}, [&](double part) { return oval({8 + 0.4 * chance(seed, 0, 199), kY}, 6.3 * part, 5.3 * part, 16); });
}

constexpr VillageBody kTables[] = {{50, 76, add_laid_table, 16, 20.4, 18.4, 13.4, false}, {54, 76, add_star_table, 16, 21.4, 18, 13, true}, {58, 76, add_dark_table, 16, 21.4, 18, 13, true},
                                   {62, 76, add_plank_table, 16, 22.6, 18.4, 11.6, false}, {66, 76, add_trunk_table, 12, 21.6, 13, 11, true}, {69, 76, add_laid_trunk, 12, 21.6, 13, 11, true},
                                   {50, 86, add_stool, 8, 11.2, 8.8, 7.2, true}, {50, 88, add_stool, 8, 11.2, 8.8, 7.2, true}};

}  // namespace

const VillageBody* find_table(int column, int row) {
    for (const VillageBody& table : kTables) {
        if (table.column == column && table.row == row) return &table;
    }
    return nullptr;
}

}  // namespace beyond
