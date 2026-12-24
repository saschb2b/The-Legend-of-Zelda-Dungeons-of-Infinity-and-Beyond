#include <algorithm>
#include <cmath>
#include <vector>

#include "view/chance.h"
#include "view/crystals.h"
#include "view/furniture.h"
#include "view/rocks.h"
#include "view/solids.h"

// What nobody moves any more: boulders, cauldrons on their plates of stone, and the iron tables of the mines.

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;

Paint iron(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kIron, light); }
Paint steel(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kSteel, light); }

// A large one, and those that have come off it
void add_boulder(Modeller& to, const Paint& paint, const Paint& dark, int seed) {
    add_rock(to, {8.6, 13, 0}, {8.2, 7, 14}, dark, seed + 3);
    add_rock(to, {24, 12.4, 0}, {7.8, 6.6, 12}, dark, seed + 5);
    add_rock(to, {16.4, 19.6, 0}, {15, 12.2, 22}, paint, seed);
    add_rock(to, {5.4, 25.6, 0}, {5.4, 4.8, 7}, paint, seed + 7);
    add_rock(to, {27.4, 26, 0}, {4.8, 4.4, 5.6}, dark, seed + 9);
    if (to.is_fine()) add_rock(to, {12, 30.4, 0}, {2.8, 2.2, 2.6}, dark, seed + 11);
}
void add_village_boulder(Modeller& to, int seed) { add_boulder(to, painted(Box::kGreyWood, Matter::kRough, 0.84, 0.5), painted(Box::kDarkGreyWood, Matter::kRough, 0.95, 0.5), seed); }
void add_mine_boulder(Modeller& to, int seed) { add_boulder(to, painted(Box::kDark, Matter::kRough, 0.86, 0.5), painted(Box::kUmber, Matter::kRough, 0.95, 0.5), seed); }

// A pot for a whole village, on a plate of stone, with three gems at its belly
void add_cauldron(Modeller& to, const Paint& metal, const Paint& edge, const Paint& stone, PaintBox::Colour gem, bool is_full, int seed) {
    constexpr double kX = 16, kY = 16.6, kFlat = 0.86;
    const Paint dark = painted(Box::kBlack, Matter::kRough, 0.3, 1);  // in its depth
    to.plate({{4, 2.4}, {28, 2.4}, {31, 6}, {31, 27.6}, {28, 31.2}, {4, 31.2}, {1, 27.6}, {1, 6}}, {16, 16.8}, 0, 2.6, 0.7, stone);
    // Its four ears, those behind first
    const auto ear = [&](double side, double down) {
        to.rod({{{kX + side * 11, kY + down * 6.4, 15}, 1.3}, {{kX + side * 14.4, kY + down * 7.4, 14.6}, 1.4}, {{kX + side * 14.8, kY + down * 7.6, 10}, 1.3}, {{kX + side * 12, kY + down * 6.4, 6.4}, 1.2}}, edge);
    };
    ear(-1, -1);
    ear(1, -1);
    to.turned(kX, kY, {{8, 2.4}, {10.4, 3.4}, {13, 7}, {13.4, 10.6}, {12, 14}, {11.8, 15.4}, {13, 16.4}, {12.8, 17.8}, {11.4, 18.2}, {10, 17}, {9.2, 13.4}, {0.01, 13}}, metal, kFlat);
    const auto ring = [&](double radius) { return oval({kX, kY}, radius, radius * kFlat, to.is_fine() ? 26 : 12); };
    to.cord(ring(12.4), 18, to.is_fine() ? 0.7 : 1, edge);
    to.plate(ring(9.6), {kX, kY}, 13, 13.6, 0.1, dark);
    if (is_full) {
        const Vector foot{kX, kY - 1, 13.6};
        for (int i = 0; i < (to.is_fine() ? 9 : 5); i++) {
            const double angle = i * 2.4 + 6 * chance(seed, 0, 243), far = i ? 6.4 : 0, own = chance(seed, i, 244), x = std::cos(angle) * far, y = std::sin(angle) * far * 0.8;
            add_crystal(to, {foot.x + x, foot.y + y, foot.z}, {1.7 + own, 5.4 + 3 * own, x * 0.4, y * 0.3, Box::kSapphire});
        }
    }
    ear(-1, 1);
    ear(1, 1);
    for (const double turn : {-0.75, 0.75, 0.0}) {
        const double x = kX + std::sin(turn) * 13.2, y = kY + std::cos(turn) * 13.2 * kFlat;
        to.ball({x, y, 9.6}, {2.4, 1.2, 2.2}, edge);
        to.ball({x, y + 0.7, 9.7}, {1.5, 1, 1.4}, painted(gem, Matter::kCrystal));
    }
}
// It is old bronze, brown and dull. Only its edges are worn bright.
void add_old_cauldron(Modeller& to, int seed) { add_cauldron(to, iron(Box::kDark, 0.95), iron(Box::kTan, 0.85), painted(Box::kDarkGreyWood, Matter::kStone, 1), Box::kOlive, false, seed); }
void add_steel_cauldron(Modeller& to, int seed) { add_cauldron(to, iron(Box::kDullSteel, 0.95), steel(Box::kSteel, 0.8), painted(Box::kGreyWood, Matter::kStone, 0.62), Box::kAmber, false, seed); }
void add_gem_cauldron(Modeller& to, int seed) { add_cauldron(to, iron(Box::kDark, 0.9), iron(Box::kTan, 0.8), painted(Box::kGreyWood, Matter::kStone, 0.62), Box::kEmerald, true, seed); }

// One plate of iron on two feet, with a rim that is worn bright
void add_iron_table(Modeller& to, double back, double front) {
    const Paint plate = iron(Box::kDullSteel, 0.86), rim = steel(Box::kSteel, 0.72), dark = iron(Box::kSoot, 1.1);
    for (const double x : {2.6, 21.4}) to.block({x, back + 2, 0}, {x + 8, front - 1.4, 5.8}, 0.6, dark);
    to.block({0.6, back, 5.2}, {31.4, front, 8.2}, 0.7, plate);
    for (const double y : {back + 0.2, front - 1.4}) to.block({0.8, y, 7.8}, {31.2, y + 1.2, 8.6}, 0.35, rim);
    for (const double x : {0.8, 30.0}) to.block({x, back + 0.4, 7.8}, {x + 1.2, front - 0.6, 8.6}, 0.35, rim);
    if (!to.is_fine()) return;
    for (const double x : {3.2, 28.8}) {
        for (const double y : {back + 2.8, front - 3}) to.ball({x, y, 8.2}, {0.8, 0.7, 0.4}, rim);
    }
}
void add_miners_table(Modeller& to, int) { add_iron_table(to, 6.4, 32); }
void add_table_and_anvil(Modeller& to, int seed) {
    add_anvil(to, {0, 0, 0}, seed);
    add_iron_table(to, 19.4, 32);
}

constexpr VillageBody kHeavy[] = {{120, 34, add_village_boulder, 16, 20, 17, 13, true}, {124, 58, add_mine_boulder, 16, 20, 17, 13, true}, {124, 34, add_old_cauldron, 16, 17, 17.6, 16, false},
                                  {128, 34, add_steel_cauldron, 16, 17, 17.6, 16, false}, {128, 58, add_gem_cauldron, 16, 17, 17.6, 16, false}, {120, 58, add_miners_table, 16, 19.6, 18, 14, false},
                                  {116, 58, add_table_and_anvil, 16, 22, 18, 11.4, false}};

}  // namespace

const VillageBody* find_heavy(int column, int row) {
    for (const VillageBody& one : kHeavy) {
        if (one.column == column && one.row == row) return &one;
    }
    return nullptr;
}

}  // namespace beyond
