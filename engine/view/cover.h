// What the flat picture shows at a place, and where that is in the room: what a drop of rain meets that falls there. Nothing in the flat
// picture hides anything else in it, and this view shows everything near the same place. So whoever chooses a place there can be sure
// that it is seen.
#pragma once

#include <cstdint>

#include "view/camera.h"
#include "view/props.h"

namespace beyond {

class RoomModels;

struct Cover {
    enum On : uint8_t { kNothing, kEarth, kStone, kWood, kGrass, kLeaves, kWater, kPuddle, kFigure };
    On on = kNothing;
    float x = 0, y = 0, z = 0;
    float space = 4.2f, sky = 0.5f;  // of water: how far a small ring can open, and how much of the sky is seen in it, from 0 to 1
    bool level = true;               // water stands on it. If not, it is upright or too small for that, and water runs down
    float foot = -100;               // as far as this
};
// kPuddle and kFigure are for others to find out. `eye` is where the camera is.
Cover cover_at(const RoomModels& rooms, double x, double y, const TiltedCamera::Way& eye);
// The castle's outer wall rises higher than in the flat picture. What a tower or a battlement hides there meets its side instead, or its
// top.
void meet(const Props::Raised& body, const TiltedCamera::Way& eye, Cover& cover);

}  // namespace beyond
