// What rises over the walls of the temple (hall.h): it stands at the bottom of a lake. Over the wavy lip one tall arch follows the other, and behind their glass is
// the water. What hangs into them and what covers the wall over them are the waves of the wall below, cut by the same hand.
//
// The glass and the lake are not made of these faces. This only says where a pane is.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/upper_storey.h"

namespace beyond {

// Over the crown of the wall below: the sill, where an arch begins and how much it rises. Half as wide as a pier, and so far behind its face is the glass.
struct TempleArch {
    static constexpr double kSill = 3, kSprings = 52, kRise = 17, kPier = 4.5, kGlass = -6;
};
struct LakePane {
    UpperStorey::Run run;
    double from = 0, to = 0;  // columns of a wall in the north, and rows of one at a side
    double at = 0;            // its face, as a row or a column
};
std::vector<UpperStorey::Bay> lay_temple_bays(const StoreySite& site, const UpperStorey::Run& run);
std::vector<LakePane> find_lake_panes(const StoreySite& site);

// Only for the smallest quality, once the heights and the places on the canvases are known. Leaves out blank faces
// over the village roads and finds the bounds of the two floors for the temple light.
struct Relief;
struct RoomTiles;
void trim_floors(Relief& relief, const RoomTiles& tiles, Rectangle (&lit)[2]);

const Hall& hall_of_the_temple();

}  // namespace beyond
