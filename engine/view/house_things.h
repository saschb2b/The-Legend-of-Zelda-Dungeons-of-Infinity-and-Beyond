// What people have hung on the walls of their house: a cloak and a hat, socks that dry beside the hearth, something they have woven. All of it is flat enough that nobody
// would walk around it, and none of it looks as if one could take it.
#pragma once

#include "view/house_rooms.h"
#include "view/modeller.h"
#include "view/walls.h"

namespace beyond {

class PropBuilder;

// `left` and `top` are the upper left corner of the room.
void hang_things(PropBuilder& to, const Walls& walls, const HouseRoom& home, double left, double top);

// One by itself, for the tests: in pixels from the middle of the crown of its wall, to the right, down and out of it
void add_thing(Modeller& to, HouseRoom::Kind kind, bool fine);
double wide_of(HouseRoom::Kind kind);

}  // namespace beyond
