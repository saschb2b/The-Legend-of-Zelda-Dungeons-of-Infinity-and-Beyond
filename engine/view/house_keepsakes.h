// What hangs on the walls of houses because somebody is fond of it: a fern from a walk, a shawl, a garden hat, a wreath, long scarves for the desert. The tools of their
// work are in house_trades.h.
#pragma once

#include "view/hand_made.h"

namespace beyond {

void add_fern(const HandMade& by);        // pressed, in a frame
void add_scarves(const HandMade& by);     // over a pole
void add_staff(const HandMade& by);       // it leans at the wall, with a gourd for water
void add_shawl(const HandMade& by);       // folded once, with fringes
void add_hoop(const HandMade& by);        // with a flower that is not finished
void add_garden_hat(const HandMade& by);  // and a basket for what she cuts
void add_wreath(const HandMade& by);      // of leaves and dried roses
void add_towel(const HandMade& by);       // on a rail

}  // namespace beyond
