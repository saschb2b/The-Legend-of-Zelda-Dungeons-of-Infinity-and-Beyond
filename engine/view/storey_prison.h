// The upper storey of the prison (floor 3): somebody makes his rounds above the player. On the ledge the same grey stone goes on with a passage behind it that goes all
// around the room. One sees into it through low openings with bars, one in every bay between flat piers, and over them lies a second ledge. Through one opening in
// the west, two in a long room, comes the first grey light of the day. And now and then a lantern goes by behind the northern wall. Nobody sees who carries it, only
// how the stone behind the bars gets light, one opening after the other.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/lamps.h"
#include "view/upper_storey.h"

namespace beyond {

struct Hall;
const Hall& hall_of_the_prison();

struct PrisonBay : UpperStorey::Bay {
    double half = 0;   // as wide is its opening,
    bool day = false;  // and there one sees the sky, and not that passage
};
std::vector<PrisonBay> lay_prison_bays(const StoreySite& site, const UpperStorey::Run& run);

// The lantern on its round (StoreyMoment::Habit::goes)
bool make_a_round(const UpperStorey& storey, int times, int age, Lamp& lamp);

}  // namespace beyond
