// What stands in a hall, never leaves its place and yet shoots: the stone face of Medusa, the cannon with a muzzle to each side, and the statue whose
// eye goes around its head. And the two posts of the last gate, between which its fire burns, and a rod in the ring that fills it.
//
// Each has the colours of its own picture, because they change: with the floor, while it flashes, and when something turns it to stone.
#pragma once

#include "view/shape_maker.h"
#include "view/thing_shapes.h"
#include "view/vector.h"

namespace beyond {

constexpr bool is_still_thing(ThingShape shape) { return (shape >= ThingShape::kMedusa && shape <= ThingShape::kRod) || shape == ThingShape::kSwitch; }
// `turned` is how many of its steps the eye has gone around the head, from the east over the north. For a rod it is which of the game's that is, and for the
// statue whether it warns.
constexpr int kWarns = 1;
void add_still_thing(ThingShape shape, const SolidPlace& place, int turned, bool fine, ShapeFaces& to);

// The game moves the eye by six degrees at a time, on a circle around a place above the statue's foot. It is drawn as wide and as deep as this.
constexpr int kEyeSteps = 60;
constexpr double kEyeHigh = 19, kEyeWide = 10, kEyeDeep = 5;
int eye_step(double right, double down);  // from the middle of that circle
// It flies that far around the egg. On the fallback statue it follows a slot closer to the centre. For an eye that goes around both (AllAround), this
// is where its corner is from the statue's: there its circle is level.
double eye_out();
Vector eye_corner(int step);

}  // namespace beyond
