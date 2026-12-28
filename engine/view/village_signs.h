// The signs on the roofs of the shops, carved and painted, and the leaves of the doors of houses: things of the game (forms.h) with bodies in the
// colours of the paint box.
#pragma once

#include "view/modeller.h"
#include "view/thing_shapes.h"

namespace beyond {

constexpr int kStoreSigns = 10, kHouseDoors = 2;  // the frames of the game's pictures. An open door has a third one that is empty: one looks into the house there

// All of them as they lie before the viewer: x and y are pixels of the picture, and z comes out of the board.
void add_store_sign(Modeller& to, int frame);
// The same on the slope of a roof, with its lower left corner at 0. Its upper edge stands a little away from the tiles.
void add_store_sign_on(const Modeller& roof, int frame);
// Its foot is at 0, and x begins at its left end. It stands in the opening of the wall (house_fronts.cpp), a little behind the line of y = 0.
// If a lamp is lit behind it, one sees that through the heart (house_doors.cpp).
void add_house_door(Modeller& to, int frame, bool lit = false, double door_size = 1);

// The body at its natural size, or at the scale of the doorway in which the game places it.
void add_village_thing(ThingShape shape, int frame, bool fine, ShapeFaces& to, bool lit = false, double door_size = 1);

}  // namespace beyond
