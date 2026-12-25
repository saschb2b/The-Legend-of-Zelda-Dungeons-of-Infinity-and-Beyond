// The signs on the roofs of the shops, carved and painted, and the leaves of the doors of houses: things of the game (forms.h) with bodies in the
// colours of the paint box.
#pragma once

#include "view/modeller.h"
#include "view/thing_shapes.h"

namespace beyond {

constexpr int kStoreSigns = 10, kHouseDoors = 3;  // the frames of the game's pictures

// All of them as they lie before the viewer: x and y are pixels of the picture, and z comes out of the board.
void add_store_sign(Modeller& to, int frame);
// The same on the slope of a roof, with its lower left corner at 0. Its upper edge stands a little away from the tiles.
void add_store_sign_on(const Modeller& roof, int frame);
// Its foot is at 0, and x begins at its left end. It stands in the opening of the wall (house_fronts.cpp), a little behind the line of y = 0.
// If a lamp is lit behind it, one sees that through the heart.
void add_house_door(Modeller& to, int frame, bool lit = false);

// The body of a thing of one of these two shapes.
void add_village_thing(ThingShape shape, int frame, bool fine, ShapeFaces& to, bool lit = false);

}  // namespace beyond
