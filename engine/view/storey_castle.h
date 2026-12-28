// The upper storey of the castle (floor 1): a hall. A column stands on every pilaster and more of them between those, niches with arches in the north, courses of long
// stones, banners, and over all of that a beam. The storm comes in through tall windows, and between two of these hangs one great cloth (hall_dressing.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/upper_storey.h"

namespace beyond {

struct Hall;
const Hall& hall_of_the_castle();

struct CastleBay : UpperStorey::Bay {
    bool cloth = false;  // a narrow one hangs there,
    bool great = false;  // or it is a wide one, with nothing but a great cloth
    double above_gate = 0;  // the lowest hem that clears the beam, measured from the ledge
    bool has_window() const { return over == UpperStorey::Mark::kWindow; }
};
std::vector<CastleBay> lay_castle_bays(const StoreySite& site, const UpperStorey::Run& run);

}  // namespace beyond
