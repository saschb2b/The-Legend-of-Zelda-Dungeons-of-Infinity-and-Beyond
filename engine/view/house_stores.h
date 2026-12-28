// What hangs from the beams of a house: herbs, onions, garlic, and what the kitchen needs. Who has what is in house_rooms.cpp. All of it is out of reach, and nothing of it looks as if one
// could take it. In the ways of a Modeller whose z is up and whose y comes out of the wall.
#pragma once

#include "view/modeller.h"

namespace beyond {

struct HouseStores {
    enum Kind { kHerbs, kOnions, kFlowers, kGarlic, kLadles, kSieve, kLavender, kDesertHerbs, kHams, kMaize, kTongs, kFish, kKinds };
};
// From a peg at that place down. `dice` from 0 to 1: no two of a kind are alike.
void hang_stores(Modeller model, HouseStores::Kind kind, const Vector& peg, double dice, bool fine);

}  // namespace beyond
