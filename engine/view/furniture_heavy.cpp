#include <algorithm>
#include <cmath>
#include <vector>

#include "view/chance.h"
#include "view/crystals.h"
#include "view/furniture.h"
#include "view/models_parts.h"
#include "view/rocks.h"
#include "view/solids.h"

// What nobody moves any more: boulders, cauldrons on their plates of stone, and the iron tables of the mines.

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;

Paint iron(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kIron, light); }
Paint steel(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kSteel, light); }

// They have the knotty faces of those in the dungeons (models_parts.h).
Paint rock(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kSand, light, 0.6); }
void add_village_boulder(Modeller& to, int) { add_boulder(to, {rock(Box::kCream), rock(Box::kOlive, 0.94), rock(Box::kBark, 0.96), rock(Box::kBark, 0.5)}); }
void add_mine_boulder(Modeller& to, int) { add_boulder(to, {rock(Box::kTan, 0.94), rock(Box::kDark, 0.94), rock(Box::kUmber, 0.96), rock(Box::kUmber, 0.5)}); }

// Cauldrons: the basins of the dungeons in bronze and steel
BasinTones cauldron(const Paint& bowl, const Paint& rim, const Paint& hollow, PaintBox::Colour gem, PaintBox::Colour gleam) {
    const auto plate = [](PaintBox::Colour colour, double light) { return painted(colour, Matter::kStone, light, 0.8); };
    return {plate(Box::kDullSteel, 0.7), plate(Box::kSteel, 0.85), plate(Box::kPaleSteel, 0.85), bowl, rim, hollow, painted(Box::kBlack, Matter::kRough, 0.5, 1), rim, painted(gem, Matter::kCrystal), painted(gleam, Matter::kCrystal)};
}
Paint bronze(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kGold, light, 0.8); }
void add_old_cauldron(Modeller& to, int) { add_basin(to, cauldron(bronze(Box::kBark), bronze(Box::kOlive, 1.05), bronze(Box::kBark, 0.8), Box::kOldStone, Box::kCream)); }
void add_steel_cauldron(Modeller& to, int) { add_basin(to, cauldron(steel(Box::kDullSteel, 1.1), steel(Box::kPaleSteel, 0.85), steel(Box::kDullSteel, 0.85), Box::kEmber, Box::kAmber)); }
// Full of ore, out of which three crystals have been washed
void add_gem_cauldron(Modeller& to, int seed) {
    // Its iron has the brown of the walls there.
    const auto brown = [](int tone, double light) { return painted(PaintBox::of_wall(9, tone), Matter::kIron, light, 0.8); };
    add_basin(to, cauldron(brown(2, 1), brown(3, 0.78), brown(2, 0.8), Box::kForest, Box::kEmerald));
    to.plate(oval({16, 16.8}, 7.9, 7.9, to.is_fine() ? 22 : 12), {16, 16.8}, 10, 13.6, 1.4, painted(Box::kOre, Matter::kRough), 0.8);
    const int lumps = to.is_fine() ? 9 : 4;
    for (int i = 0; i < lumps; i++) {
        const double angle = i * 2.4 + 6 * chance(seed, 0, 243), far = 5.6 * std::sqrt((i + 0.5) / lumps), own = chance(seed, i, 244);
        add_rock(to, {16 + std::cos(angle) * far, 16.8 + std::sin(angle) * far, 13.2}, {1.7 + own, 1.4 + own, 1.4 + 0.8 * own}, painted(i % 3 ? Box::kOre : Box::kRose, Matter::kRough, 1, 0.8), seed + 7 * i, true);
    }
    add_crystal(to, {12.4, 14.2, 13.6}, {2.6, 9.4, -2.4, -0.6, Box::kSapphire});
    add_crystal(to, {20.4, 15.8, 13.6}, {2.6, 8.6, 2.6, -0.4, Box::kSapphire});
    add_crystal(to, {15, 20.4, 13.6}, {1.6, 4.6, -0.6, 0.4, Box::kSapphire});
}

// One plate of iron on two feet. Its rim is worn bright, and its corners are the palest.
void add_iron_table(Modeller& to, double back, double front) {
    const Paint plate = iron(Box::kDullSteel), rim = steel(Box::kSteel, 0.85), corner = steel(Box::kPaleSteel, 0.85), dark = iron(Box::kSoot);
    for (const double x : {3.0, 23.4}) {
        to.block({x + 0.6, back + 2, 0}, {x + 5, front - 2, 5}, 0.4, dark);
        to.block({x, front - 3.6, 0}, {x + 5.6, front - 0.8, 1.8}, 0.4, rim);
    }
    to.block({0.8, back + 0.4, 4.4}, {31.2, front - 0.4, 6.8}, 0.5, dark);
    to.block({0.4, back, 5.8}, {31.6, front, 8.4}, 0.7, plate);
    to.cord(rounded(1.2, back + 0.8, 30.8, front - 0.8, 0.7), 8.3, 0.6, rim);
    for (const double x : {1.8, 30.2}) {
        for (const double y : {back + 1.4, front - 1.4}) to.block({x - 1.2, y - 1.2, 8}, {x + 1.2, y + 1.2, 9}, 0.4, corner);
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
