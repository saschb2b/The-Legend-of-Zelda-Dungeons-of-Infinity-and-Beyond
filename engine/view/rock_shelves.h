// Exposed rock of the mountain. On wide slopes it steps down from the wall. Narrow gaps between high walls are closed at the crown instead.
#pragma once

#include "view/modeller.h"
#include "view/wall_fill.h"
#include "view/wall_mass.h"

namespace beyond {

constexpr int kMountainStone = 10;  // wall kind of floor 11

// Draws the broad shelves, leaving the small places for the broken ground. The two neighbouring bands share their edges with this one.
void lay_shelves(const StoreySite& site, std::vector<WallMass::Place>& here, std::vector<WallMass::Place>& beside, Modeller& model);
void close_rock_ridges(const StoreySite& site, Modeller& model);
void close_in_rock(const StoreySite& site, const WallFill::Place& place, Modeller& model);

}  // namespace beyond
