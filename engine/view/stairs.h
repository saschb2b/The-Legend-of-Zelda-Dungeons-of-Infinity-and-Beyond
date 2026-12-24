// The steps between the two floors of a room as bodies: slabs of stone between two low walls that go down with them, or rough ones between
// boulders where the walls are of rock.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/modeller.h"

namespace beyond {

struct Flight {
    int kind = 0;         // of dungeon
    bool north = false;   // it rises to the north
    int seed = 0;         // tells its stones from those of others
};
// In the space of its drawing, which is four tiles wide and as deep. 0 is the height of the upper floor. All but what stands on that floor:
void build_flight(Modeller& to, const Flight& flight);
// and this, at both sides of the upper end.
void build_flight_ends(Modeller& to, const Flight& flight);

}  // namespace beyond
