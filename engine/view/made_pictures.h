// Pictures that this program paints by itself, for the shaders of the view: noise, the fine structures of stone and wood, grass and
// leaves. All of them are 256 pixels high and go on at the other side of every edge.
#pragma once

#include "core/png.h"

namespace beyond {

constexpr int kPatternSide = 256;

// Red and green change softly from place to place, blue is a net between cells, and alpha is another number for every pixel.
Pixels make_noise();

// Four pictures side by side. In the first one every channel is the light on a structure of its own: stone, wood, earth and cloth, 4 pixels
// for each one of the game. In the others things lie over each other: blades of grass, pebbles, and what falls from trees. There red and
// green are the way in which one leans, blue how much light reaches it, and alpha is the same for all of it.
Pixels make_grain();

// Leaves that hang over each other in 16 rows of 16: across a leaf, along it, how much light reaches it, and one number for each.
Pixels make_leaves();

}  // namespace beyond
