#include "view/pieces.h"

#include "view/cells.h"
#include "view/sheet.h"

namespace beyond {

namespace {

// One of the two pillars of a kind of dungeon. Its upper rows lie over the player and the others in place of the floor.
constexpr Piece pillar(int kind, int left, int below) {
    constexpr int kFirst = 8, kRows = 6;
    return {static_cast<uint8_t>(left), static_cast<uint8_t>(kFirst + kind * kRows), 2, 4, {{Solid::kBox, Matter::kStone, 0, 16, 0, 0, 12, 32, 0, 25}}, static_cast<uint8_t>(below)};
}

}  // namespace

const Piece kPieceTable[kPieceCount] = {
    // A block. Those that can be pushed are things (forms.cpp), and nobody shall see which they are
    {1, 0, 2, 2, {{Solid::kBox, Matter::kClay, 1, 15, 3, 3, 13, 16, 0, 9}}, 0, false, ThingShape::kBlock},
    // The plate under a pot
    {1, 2, 2, 2, {{Solid::kBox, Matter::kStone, 1, 15, 1, 1, 14, 15, 0}}, 0, true, ThingShape::kPlate},
    // And the stand under a globe with snow
    {9, 2, 2, 2, {{Solid::kBox, Matter::kVarnish, 1, 15, 1, 1, 14, 15, 0, 2}}, 0, true, ThingShape::kGlobeStand},
    // Tables, ovens and stoves
    {50, 76, 4, 4, {{Solid::kBox, Matter::kVarnish, 0, 32, 1, 1, 26, 32, 0}}},
    {54, 76, 4, 4, {{Solid::kBox, Matter::kVarnish, 0, 32, 0, 0, 24, 32, 0}}},
    {58, 76, 4, 4, {{Solid::kBox, Matter::kVarnish, 0, 32, 0, 0, 24, 32, 0}}},
    {62, 76, 4, 4, {{Solid::kBox, Matter::kVarnish, 0, 32, 3, 3, 23, 32, 0, 11}}},
    {66, 76, 3, 4, {{Solid::kRound, Matter::kVarnish, 1, 23, 4, 4, 22, 30, 0}}},
    {69, 76, 3, 4, {{Solid::kRound, Matter::kVarnish, 1, 23, 4, 4, 22, 30, 0}}},
    {72, 76, 4, 4, {{Solid::kBox, Matter::kStone, 0, 32, 0, 0, 5, 30, 0}}},
    {76, 76, 4, 4, {{Solid::kBox, Matter::kStone, 0, 32, 4, 4, 22, 30, 0}}},
    {80, 76, 6, 3, {{Solid::kBox, Matter::kSteel, 0, 48, 0, 0, 15, 24, 0}}},
    // Beds, shelves and cupboards
    {50, 80, 4, 6, {{Solid::kBox, Matter::kCloth, 0, 32, 0, 8, 40, 48, 0}}},
    {54, 80, 4, 6, {{Solid::kBox, Matter::kCloth, 0, 32, 0, 8, 40, 48, 0}}},
    {58, 80, 4, 5, {{Solid::kBox, Matter::kCloth, 0, 32, 0, 0, 37, 40, 0}}},
    {62, 80, 6, 5, {{Solid::kBox, Matter::kVarnish, 0, 48, 0, 0, 12, 40, 0}}},
    {68, 81, 6, 4, {{Solid::kBox, Matter::kVarnish, 0, 48, 10, 10, 18, 32, 0}, {Solid::kCard, Matter::kClay, 0, 48, 0, 0, 0, 16, 1}}},
    {74, 81, 6, 4, {{Solid::kBox, Matter::kVarnish, 0, 48, 0, 0, 9, 31, 0}}},
    {58, 85, 4, 5, {{Solid::kBox, Matter::kVarnish, 0, 32, 0, 0, 13, 39, 0}}},
    {62, 85, 4, 5, {{Solid::kBox, Matter::kVarnish, 0, 32, 0, 0, 14, 39, 0}}},
    {66, 85, 3, 5, {{Solid::kBox, Matter::kVarnish, 0, 24, 0, 0, 13, 39, 0}}},
    {69, 85, 3, 5, {{Solid::kBox, Matter::kVarnish, 0, 24, 0, 0, 12, 39, 0}}},
    {72, 85, 3, 5, {{Solid::kBox, Matter::kVarnish, 0, 24, 0, 0, 13, 39, 0}}},
    {75, 85, 3, 5, {{Solid::kBox, Matter::kVarnish, 0, 24, 0, 0, 13, 39, 0}}},
    {78, 85, 3, 5, {{Solid::kBox, Matter::kVarnish, 0, 24, 4, 4, 14, 39, 0}}},
    {81, 88, 4, 2, {{Solid::kBox, Matter::kIron, 0, 32, 0, 0, 11, 16, 0}}},
    // Dressers, barrels, a counter with tools and stools
    {58, 90, 4, 3, {{Solid::kBox, Matter::kVarnish, 0, 32, 0, 0, 6, 24, 0}}},
    {62, 90, 4, 3, {{Solid::kBox, Matter::kVarnish, 0, 32, 0, 0, 6, 24, 0}}},
    {66, 90, 2, 3, {{Solid::kBox, Matter::kVarnish, 0, 16, 0, 0, 6, 24, 0}}},
    {68, 90, 2, 3, {{Solid::kBox, Matter::kVarnish, 0, 16, 0, 0, 6, 24, 0}}},
    {70, 90, 2, 3, {{Solid::kBox, Matter::kVarnish, 0, 16, 0, 0, 6, 24, 0}}},
    {72, 90, 2, 3, {{Solid::kBox, Matter::kVarnish, 0, 16, 3, 3, 9, 24, 0}}},
    {74, 90, 2, 3, {{Solid::kRound, Matter::kWood, 0, 16, 1, 1, 11, 23, 0}}},
    {76, 90, 2, 3, {{Solid::kRound, Matter::kWood, 0, 16, 1, 1, 11, 23, 0}}},
    {78, 90, 2, 3, {{Solid::kRound, Matter::kWood, 0, 16, 1, 1, 11, 23, 0}}},
    {80, 90, 6, 3, {{Solid::kBox, Matter::kWood, 0, 48, 8, 8, 11, 24, 0}, {Solid::kCard, Matter::kWood, 0, 48, 3, 3, 0, 10, 1}}},
    {50, 86, 2, 2, {{Solid::kRound, Matter::kVarnish, 0, 16, 0, 0, 11, 16, 0}}},
    {134, 84, 4, 4, {{Solid::kBox, Matter::kStone, 0, 32, 0, 0, 27, 32, 0, 11}}},
    {50, 88, 2, 2, {{Solid::kRound, Matter::kVarnish, 0, 16, 1, 1, 11, 15, 0}}},
    // Trees, plants and gravestones of the village and the forest
    {34, 82, 4, 4, {{Solid::kCard, Matter::kWood, 0, 32, 20, 20, 0, 32, 0}, {Solid::kBall, Matter::kLeaves, 2, 30, 0, 0, 9, 24, 0}}},
    {38, 82, 4, 4, {{Solid::kCard, Matter::kWood, 0, 32, 20, 20, 0, 32, 0}, {Solid::kBall, Matter::kLeaves, 2, 30, 0, 0, 9, 24, 0}}},
    {93, 76, 8, 10, {{Solid::kBall, Matter::kWood, 0, 64, 40, 40, 5, 80, 0}, {Solid::kBall, Matter::kLeaves, 0, 64, 0, 0, 16, 63, 0}}},
    {47, 76, 3, 4, {{Solid::kBall, Matter::kLeaves, 0, 24, 0, 0, 5, 32, 0}}},
    {45, 76, 2, 3, {{Solid::kBall, Matter::kLeaves, 0, 16, 0, 0, 4, 24, 0}}},
    {45, 79, 2, 3, {{Solid::kRound, Matter::kFigure, 0, 16, 0, 0, 9, 24, 0}}},  // a cactus
    {42, 82, 4, 4, {{Solid::kBall, Matter::kBone, 2, 30, 0, 0, 5, 32, 0}}},  // what is left of a bull
    {46, 85, 4, 4, {{Solid::kBall, Matter::kStone, 0, 32, 0, 0, 5, 32, 0}}},
    {36, 87, 4, 6, {{Solid::kBall, Matter::kStone, 0, 32, 0, 0, 7, 48, 0}}},
    {40, 86, 4, 7, {{Solid::kBall, Matter::kStone, 0, 32, 0, 0, 7, 56, 0}}},
    // Four to a floor's own tiles. The castle: a throne, a table and a basin
    {116, 4, 4, 4, {{Solid::kBox, Matter::kGold, 0, 32, 0, 15, 26, 32, 0, 11}}},
    {120, 4, 4, 4, {{Solid::kBox, Matter::kGold, 0, 32, 0, 15, 26, 32, 0, 11}}},
    {124, 4, 4, 4, {{Solid::kBox, Matter::kVarnish, 0, 32, 0, 0, 26, 32, 0}}},
    {128, 4, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kRound, Matter::kMarble, 4, 28, 1, 1, 20, 29, 1, 5}}},
    // The basement: tables, barrels and a pedestal
    {116, 10, 4, 4, {{Solid::kBox, Matter::kVarnish, 0, 20, 0, 0, 26, 32, 0, 11}, {Solid::kBox, Matter::kVarnish, 20, 32, 8, 8, 22, 26, 0}}},
    {120, 10, 4, 4, {{Solid::kBox, Matter::kWood, 0, 32, 0, 0, 27, 32, 0, 11}}},
    {124, 10, 4, 4, {{Solid::kRound, Matter::kWood, 0, 16, 0, 0, 11, 19, 0, 12}, {Solid::kRound, Matter::kWood, 16, 32, 0, 0, 11, 19, 0, 12},
                     {Solid::kRound, Matter::kWood, 0, 16, 13, 13, 24, 32, 0, 12}, {Solid::kRound, Matter::kWood, 16, 32, 13, 13, 24, 32, 0, 12}}},
    {128, 10, 4, 4, {{Solid::kBox, Matter::kMarble, 0, 32, 0, 0, 24, 32, 0, 11}}},
    // The prison
    {116, 16, 4, 4, {{Solid::kBox, Matter::kWood, 0, 32, 3, 3, 22, 32, 0, 11}}},
    {120, 16, 4, 4, {{Solid::kBox, Matter::kWood, 0, 32, 0, 0, 27, 32, 0, 11}}},
    {124, 16, 4, 4, {{Solid::kBox, Matter::kIron, 0, 32, 0, 0, 27, 32, 0, 10}}},
    {128, 16, 4, 4, {{Solid::kBox, Matter::kMarble, 0, 32, 0, 0, 24, 32, 0, 11}}},
    // The catacombs
    {116, 22, 4, 4, {{Solid::kBall, Matter::kBone, 0, 32, 0, 0, 7, 32, 0}}},
    {120, 22, 4, 4, {{Solid::kBox, Matter::kStone, 0, 32, 0, 0, 22, 32, 0, 21}, {Solid::kBox, Matter::kStone, 7, 25, 11, 11, 26, 27, 0, 5}}},
    {124, 22, 4, 4, {{Solid::kBox, Matter::kStone, 0, 32, 0, 0, 28, 32, 0, 11}}},
    {128, 22, 4, 4, {{Solid::kBox, Matter::kMarble, 0, 32, 0, 0, 24, 32, 0, 11}}},
    // The sewers. The third of them is a hole
    {116, 28, 4, 4, {{Solid::kCard, Matter::kIron, 0, 32, 0, 0, 0, 32, 0}}},
    {120, 28, 4, 4, {{Solid::kCard, Matter::kIron, 0, 32, 0, 0, 0, 32, 0}}},
    {128, 28, 4, 4, {{Solid::kBox, Matter::kMarble, 0, 32, 0, 0, 24, 32, 0, 11}}},
    // The village
    {116, 34, 4, 4, {{Solid::kCard, Matter::kWood, 0, 32, 20, 20, 0, 32, 0}, {Solid::kBall, Matter::kLeaves, 2, 30, 0, 0, 9, 24, 0}}},
    {120, 34, 4, 4, {{Solid::kBall, Matter::kRough, 0, 32, 0, 0, 10, 32, 0}}},
    {124, 34, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kRound, Matter::kGold, 4, 28, 1, 1, 19, 29, 1}}},
    {128, 34, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kRound, Matter::kSteel, 4, 28, 1, 1, 19, 29, 1}}},
    // Lanmola
    {116, 40, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kBall, Matter::kGlaze, 3, 29, 0, 0, 9, 30, 1}}},
    {120, 40, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kBall, Matter::kGold, 3, 29, 0, 0, 9, 30, 1}}},
    {124, 40, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kRound, Matter::kIron, 4, 28, 1, 1, 19, 29, 1, 5}}},
    {128, 40, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kRound, Matter::kSteel, 4, 28, 1, 1, 19, 29, 1, 5}}},
    // The ruins
    {116, 46, 4, 4, {{Solid::kBox, Matter::kMarble, 0, 32, 0, 15, 26, 32, 0, 11}}},
    {120, 46, 4, 4, {{Solid::kBall, Matter::kMarble, 0, 32, 0, 0, 8, 32, 0}}},
    {124, 46, 4, 4, {{Solid::kBall, Matter::kMarble, 0, 32, 0, 0, 8, 32, 0}}},
    {128, 46, 4, 4, {{Solid::kBox, Matter::kMarble, 0, 32, 0, 0, 24, 32, 0, 11}}},
    // The temple under water
    {116, 52, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kBall, Matter::kGlaze, 1, 31, 0, 0, 9, 29, 1}}},
    {120, 52, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kBall, Matter::kGlaze, 0, 32, 0, 0, 9, 29, 1}}},
    {124, 52, 4, 4, {{Solid::kBox, Matter::kGlaze, 0, 32, 0, 16, 25, 32, 0, 11}}},
    {128, 52, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kRound, Matter::kSteel, 4, 28, 1, 1, 19, 29, 1, 5}}},
    // The mining town
    {116, 58, 4, 4, {{Solid::kBox, Matter::kIron, 0, 32, 14, 14, 27, 32, 0}, {Solid::kCard, Matter::kSteel, 0, 32, 0, 0, 0, 14, 1}}},
    {120, 58, 4, 4, {{Solid::kBox, Matter::kIron, 0, 32, 0, 0, 27, 32, 0}}},
    {124, 58, 4, 4, {{Solid::kBall, Matter::kRough, 0, 32, 0, 0, 10, 32, 0}}},
    {128, 58, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kRound, Matter::kCrystal, 4, 28, 1, 1, 19, 29, 1}}},
    // Moldorm
    {116, 64, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kBall, Matter::kStone, 3, 29, 0, 0, 9, 30, 1}}},
    {120, 64, 4, 4, {{Solid::kBall, Matter::kBone, 0, 32, 0, 0, 7, 32, 0}}},
    {124, 64, 4, 4, {{Solid::kBall, Matter::kRough, 0, 32, 0, 0, 10, 32, 0}}},
    {128, 64, 4, 4, {{Solid::kBox, Matter::kMarble, 0, 32, 0, 0, 24, 32, 0, 11}}},
    // The fortress
    {116, 70, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kBall, Matter::kGlaze, 0, 32, 0, 0, 5, 30, 1}}},
    {120, 70, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kBall, Matter::kIron, 0, 32, 0, 0, 5, 30, 1}}},
    {124, 70, 4, 4, {{Solid::kBox, Matter::kStone, 1, 31, 0, 0, 30, 32, 0}, {Solid::kBall, Matter::kIron, 0, 32, 0, 0, 5, 30, 1}}},
    {128, 70, 4, 4, {{Solid::kBox, Matter::kStone, 0, 32, 24, 24, 27, 32, 0}, {Solid::kBall, Matter::kGlass, 0, 32, 0, 0, 4, 25, 1}}},
    // Square pillars, and what stands in their place: stone knights, a pearl on its foot, a pointed crystal
    pillar(0, 136, 138), pillar(1, 136, 138), pillar(2, 136, 138), pillar(3, 136, 138), pillar(4, 136, 138), pillar(5, 136, 138),
    pillar(6, 136, 138), pillar(7, 136, 138), pillar(8, 136, 138), pillar(9, 136, 138), pillar(10, 136, 138), pillar(11, 136, 138),
    pillar(0, 140, 146), pillar(1, 140, 146), pillar(2, 140, 146), pillar(3, 140, 146), pillar(4, 140, 146), pillar(5, 140, 146),
    pillar(6, 140, 146), pillar(7, 140, 146), pillar(8, 140, 146), pillar(9, 140, 146), pillar(10, 140, 146), pillar(11, 140, 146),
    // The basin of the fairies with its figure, and the pedestals of a Kinstone and of the machine that charges rods, with steps at their back
    {28, 0, 4, 4, {{Solid::kBox, Matter::kClay, 0, 32, 9, 9, 26, 32, 0}, {Solid::kBall, Matter::kClay, 0, 32, 0, 0, 7, 19, 1}}},
    {32, 0, 4, 4, {{Solid::kBox, Matter::kStone, 0, 32, 0, 0, 24, 32, 0}}, 0, true},
    {36, 0, 4, 4, {{Solid::kBox, Matter::kStone, 0, 32, 0, 0, 24, 32, 0}}, 0, true},
    // The village under the open sky, which has bodies of its own (village_models.h): a bench, a fence, a trough, a tub, the gate of stone,
    // posts, a kerb, and the board over the gate of a palisade
    {26, 82, 4, 2, {{Solid::kBox, Matter::kWood, 0, 32, 4, 4, 11, 16, 0}}},
    {26, 84, 1, 2, {{Solid::kBall, Matter::kWood, 0, 8, 0, 0, 5, 16, 0}}},
    {29, 84, 1, 2, {{Solid::kBall, Matter::kWood, 0, 8, 0, 0, 5, 16, 0}}},
    {27, 84, 1, 1, {{Solid::kBall, Matter::kWood, 0, 8, 0, 0, 3, 8, 0}}, 0, false, ThingShape::kNone, 1},
    {28, 84, 1, 1, {{Solid::kBall, Matter::kWood, 0, 8, 0, 0, 3, 8, 0}}, 0, false, ThingShape::kNone, 1},
    {26, 86, 4, 3, {{Solid::kBox, Matter::kWood, 0, 32, 3, 3, 15, 22, 0}}},
    {27, 89, 3, 3, {{Solid::kBox, Matter::kWood, 0, 24, 2, 2, 17, 24, 0}}},
    {30, 86, 6, 3, {{Solid::kBox, Matter::kStone, 0, 48, 0, 0, 12, 24, 0}}, 0, false, ThingShape::kNone, 4, true},
    {30, 89, 4, 4, {{Solid::kBall, Matter::kStone, 0, 32, 0, 0, 8, 32, 0}}},
    {34, 89, 2, 4, {{Solid::kBall, Matter::kStone, 0, 16, 0, 0, 5, 32, 0}}},
    {48, 89, 2, 2, {{Solid::kBall, Matter::kStone, 0, 16, 0, 0, 4, 16, 0}}},
    {19, 76, 6, 3, {{Solid::kCard, Matter::kWood, 0, 48, 0, 0, 0, 24, 0}}, 0, false, ThingShape::kNone, 2},
    // A smith's anvil, and an open crate
    {81, 86, 4, 2, {{Solid::kBox, Matter::kSteel, 2, 31, 0, 0, 9, 14, 0}}},
    {48, 91, 2, 2, {{Solid::kBox, Matter::kWood, 0, 16, 1, 1, 8, 16, 0}}},
};

const Upon kUponTable[kUpons] = {
    // A potion, a goblet, bottles and a plate
    {125, 8, 1, 2, {Solid::kBall, Matter::kGlass, 1, 8, 1, 1, 3, 16, 0}},
    {126, 8, 1, 2, {Solid::kBall, Matter::kSteel, 1, 6, 2, 2, 2, 11, 0}},
    {117, 14, 1, 2, {Solid::kBall, Matter::kGlass, 2, 8, 0, 0, 3, 12, 0}},
    {120, 14, 3, 2, {Solid::kFlat, Matter::kVarnish, 3, 19, 1, 1, 16, 16, 0}},
    {122, 14, 2, 2, {Solid::kBall, Matter::kGlass, 5, 11, 0, 0, 3, 12, 0}},
    // Tools, two who are hurt, a sword with blood on it
    {116, 20, 4, 2, {Solid::kFlat, Matter::kIron, 5, 28, 0, 0, 14, 14, 0}},
    {120, 20, 4, 2, {Solid::kFlat, Matter::kCloth, 1, 31, 0, 0, 15, 15, 0}},
    {124, 20, 4, 2, {Solid::kFlat, Matter::kCloth, 1, 31, 0, 0, 16, 16, 0}},
    {128, 20, 4, 2, {Solid::kFlat, Matter::kSteel, 5, 26, 0, 0, 14, 14, 0}},
    // What lies in graves and on them: a skull, a sign, a shroud, and skulls upon bones
    {118, 26, 2, 2, {Solid::kFlat, Matter::kBone, 0, 16, 5, 5, 16, 16, 0}},
    {124, 26, 2, 2, {Solid::kFlat, Matter::kStone, 0, 16, 5, 5, 16, 16, 0}},
    {126, 26, 2, 2, {Solid::kFlat, Matter::kCloth, 2, 14, 5, 5, 15, 15, 0}},
    {128, 26, 2, 2, {Solid::kFlat, Matter::kBone, 0, 16, 3, 3, 16, 16, 0}},
    {130, 26, 2, 2, {Solid::kFlat, Matter::kBone, 0, 16, 3, 3, 16, 16, 0}},
    // Baskets with gems, and gems beside them
    {120, 62, 3, 2, {Solid::kBall, Matter::kCrystal, 3, 17, 0, 0, 5, 13, 0}},
    {122, 62, 2, 2, {Solid::kFlat, Matter::kCrystal, 3, 14, 0, 0, 14, 14, 0}},
    {124, 62, 3, 2, {Solid::kBall, Matter::kRough, 4, 18, 1, 1, 5, 15, 0}},
    {126, 62, 2, 2, {Solid::kFlat, Matter::kRough, 4, 13, 2, 2, 14, 14, 0}},
    {128, 62, 2, 2, {Solid::kFlat, Matter::kCrystal, 2, 11, 0, 0, 12, 12, 0}},
    {129, 62, 3, 2, {Solid::kBall, Matter::kCrystal, 3, 20, 2, 2, 5, 15, 0}},
    // A till, bottles, a plate, a cup and what guests leave behind
    {52, 86, 2, 2, {Solid::kBox, Matter::kSteel, 2, 14, 1, 1, 11, 16, 0}},
    {52, 88, 1, 2, {Solid::kBall, Matter::kGlass, 1, 7, 2, 2, 3, 14, 0}},
    {53, 88, 1, 2, {Solid::kBall, Matter::kGlaze, 2, 7, 3, 3, 3, 14, 0}},
    {50, 90, 2, 2, {Solid::kFlat, Matter::kVarnish, 0, 16, 1, 1, 16, 16, 0}},
    {52, 90, 2, 2, {Solid::kBall, Matter::kSteel, 1, 14, 1, 1, 3, 13, 0}},
    {51, 92, 1, 1, {Solid::kFlat, Matter::kGlaze, 1, 8, 1, 1, 7, 7, 0}},
    {52, 92, 2, 2, {Solid::kBall, Matter::kGlaze, 1, 14, 1, 1, 3, 12, 0}},
    // A knife that somebody has forgotten, and iron that is still hot
    {9, 93, 4, 1, {Solid::kFlat, Matter::kSteel, 3, 29, 2, 2, 8, 8, 0}},
    {116, 62, 4, 2, {Solid::kFlat, Matter::kIron, 4, 28, 10, 10, 15, 15, 0}},
};

const Small kSmallTable[kSmalls] = {
    {121, 80, 2, 1, 5, 5}, {125, 80, -2, 1, 2, 6}, {127, 80, 2, 4, 5, 8}, {133, 80, 1, 1, 6, 7}, {119, 81, 3, 0, 7, 6},
    {120, 81, 2, -6, 8, 1},
    {121, 81, -2, 3, 2, 8}, {122, 81, 3, -1, 9, 7}, {123, 81, 2, -6, 7, 1}, {124, 81, 4, 1, 9, 7}, {125, 81, 3, 0, 7, 6},
    {126, 81, 3, -7, 8, 2},
    {126, 81, 3, 4, 6, 8}, {127, 81, -1, 1, 2, 5}, {128, 81, 1, -1, 8, 7}, {129, 81, 0, -6, 7, 2}, {130, 81, 0, 0, 8, 8},
    {131, 81, -1, -7, 7, 1},
    {132, 81, 2, -5, 7, 1}, {133, 81, -2, 1, 3, 7}, {134, 81, 1, -5, 8, 3}, {135, 81, 0, -2, 7, 6}, {119, 82, 0, 1, 4, 6},
    {120, 82, 1, 6, 3, 8},
    {121, 82, -1, 1, 4, 6}, {125, 82, -1, 0, 4, 6}, {126, 82, 3, 3, 7, 8}, {127, 82, 0, 1, 5, 7}, {133, 82, 1, 1, 6, 7},
    {119, 83, 0, 2, 4, 8},
    {120, 83, 2, 1, 8, 6}, {121, 83, 4, 5, 7, 7}, {122, 83, 1, -5, 13, 8}, {124, 83, 2, -1, 7, 5}, {125, 83, 0, 1, 6, 8},
    {126, 83, 2, 1, 6, 7},
    {127, 83, -1, 3, 3, 8}, {128, 83, 1, -6, 8, 2}, {129, 83, 0, -1, 7, 7}, {130, 83, 0, 0, 8, 8}, {131, 83, -1, -7, 7, 1},
    {132, 83, 2, -5, 7, 1},
    {133, 83, -2, 1, 3, 7}, {134, 83, 1, -5, 8, 3}, {135, 83, 0, -2, 7, 6},
};

int Small::tile() const { return row * Sheet::kColumns + column; }
bool Small::is_crystal(uint32_t tile) {
    const int across = static_cast<int>(tile) % Sheet::kColumns, down = static_cast<int>(tile) / Sheet::kColumns;
    return across >= kLeft && across < kMushrooms && down >= kTop && down < kTop + kHeight;
}

int Piece::tile(int at) const {
    const int row = at / width, column = at % width;
    const bool is_below = below && row >= 2;
    return (top + (is_below ? row - 2 : row)) * Sheet::kColumns + (is_below ? below : left) + column;
}

}  // namespace beyond
