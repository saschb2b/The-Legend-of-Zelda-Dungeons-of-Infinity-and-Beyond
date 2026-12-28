// What hangs on the walls of houses because somebody is fond of it: a shawl, needlework that is not finished, long scarves for the desert. The tools of their work are
// in house_trades.h.
#pragma once

#include "view/hand_made.h"

namespace beyond {

void add_scarves(const HandMade& by);     // over a pole
void add_staff(const HandMade& by);       // it leans at the wall, with a gourd for water
void add_shawl(const HandMade& by);       // folded once, with fringes
void add_hoop(const HandMade& by);        // with a flower that is not finished

}  // namespace beyond
