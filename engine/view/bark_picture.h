// The bark of every root, trunk and post (wood.h), painted by this program at the start like the pictures of made_pictures.h.
//
// It shows a piece of old bark as large as it is: long plates that stand up, and between them deep furrows that split and join again. Whoever lays it on
// wood does so by real lengths, so a plate is as large on a thick root as on a thin one. It goes on at the other side of every edge.
//
// Red and green say how it falls to the next column, which lies around the wood, and to the next row, which lies along it. Blue is how high it
// stands, from the ground of a furrow to the top of a plate, and alpha how light it is.
#pragma once

#include "core/png.h"

namespace beyond {

constexpr int kBarkAround = 32, kBarkAlong = 64;  // of the piece, in pixels of the game
constexpr int kBarkFine = 8;                      // and so many of its own for each of these
constexpr double kBarkSteep = 2.4;                // the slope of 1 or 0 in red and green

constexpr int kBarkParts = 17;  // each as long as one of made_pictures.h
void make_bark(Pixels& picture, int part);
// Half as fine and as large as half a square pattern of made_pictures.h, for bodies that still have their bark on (wood_grain.h)
Pixels make_small_bark(const Pixels& bark);

}  // namespace beyond
