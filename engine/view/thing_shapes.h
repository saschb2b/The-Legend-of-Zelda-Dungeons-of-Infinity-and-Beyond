// Bodies for pots, blocks and the like, with rims, edges and curves that the boxes and balls of solids.h do not have. Their
// pictures lie on them so that from the camera each looks like the one that the game draws. The black line around that is left out.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/shape_maker.h"

namespace beyond {

enum class ThingShape : uint8_t { kNone, kPot, kSkull, kBlock, kPlate, kSpikes, kTorch, kSwitch, kOrb,
                                  kCartAlong, kCartAlongShaken, kCartAcross, kCartAcrossShaken, kTent, kFirewood, kCabinet,
                                  kPokerCabinet, kClawMachine, kPopMachine, kPoolTable, kRoller, kStoreSign, kHouseDoor };
constexpr int kThingShapes = 23;

// Into how many pieces a quarter of a circle is cut, in the full quality and in the lighter ones.
constexpr int kFineShapes = 6, kCoarseShapes = 2;

// Adds one whose picture stands at that place, in such a detail. A roller has its own function, and so do the signs and doors of the village
// (village_signs.h).
void add_shape(ThingShape shape, const SolidPlace& place, int detail, ShapeFaces& to);
// It has spikes and lies along the longer side of its picture. `turned` is from 0 to 1, for a quarter of a turn.
// Its picture has two frames.
void add_roller(double wide, double deep, double turned, int frame, const SolidPlace& place, int detail, ShapeFaces& to);

}  // namespace beyond
