// What the flat picture shows at a place, and where that is in the room: what a drop of rain meets that falls there. Nothing in the flat
// picture hides anything else in it, and this view shows everything near the same place. So whoever chooses a place there can be sure
// that it is seen.
#pragma once

#include <cstdint>

namespace beyond {

class RoomModels;

struct Cover {
    enum On : uint8_t { kNothing, kEarth, kStone, kWood, kGrass, kLeaves, kWater, kPuddle, kFigure };
    On on = kNothing;
    float x = 0, y = 0, z = 0;
    float space = 4.2f, sky = 0.5f;  // of water: how far a small ring can open, and how much of the sky is seen in it, from 0 to 1
};
// kPuddle and kFigure are for others to find out.
Cover cover_at(const RoomModels& rooms, double x, double y);

}  // namespace beyond
