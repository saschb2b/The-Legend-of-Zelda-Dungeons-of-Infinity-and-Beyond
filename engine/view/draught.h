// Air that comes through a wall at one place of a room (game/scripts/NovaDraught.gml), and what gives way to it there: flames, and roots before an opening.
//
// Plain data, so it can be tested by itself.
#pragma once

#include "draw/matrix.h"

namespace beyond {

class WallFrame;

struct Draught {
    float x = 0, y = 0;  // of the opening, where it meets the floor
    float air = 0;       // from 1, when it draws all that is light towards it, to -1, when it comes out there. 0: there is none

    float lean_at(double at_x, double at_y) const;  // how far it bends a flame to the right, in parts of its height (Burning::lean)
    // Whether this drawing hangs before the opening, and how it stirs then: its lower end goes to and fro, and a little into the wall.
    bool is_behind(const WallFrame& hung) const;
    Matrix stir(const WallFrame& hung, float time) const;
};

}  // namespace beyond
