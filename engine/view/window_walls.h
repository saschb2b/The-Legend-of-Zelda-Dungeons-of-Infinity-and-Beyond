// What is solid between a window and a place on which its light would lie: the corner of a wall, a parapet, the upper floor where it ends over the lower one. The pattern
// of a window stops there. Behind it is only the soft light that the room has anyway.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

namespace beyond {

struct Relief;
struct RoomWindows;

// For the light it stands upright. Walls lean back from their foot only because the camera shall see their faces, and nobody believes a light that comes round a corner
// over such a slope.
struct LightWall {
    float left = 0, right = 0, top = 0, bottom = 0;  // as seen from above
    float high = 0;                                  // It is solid from there down.
    // How much of a light gets past it to a place, from 0 to 1, that goes so far to the right and down for every pixel that it falls. This is past_walls of window_shaders.h.
    // What is a part of it keeps all: its faces turn away from the light by themselves.
    float past(float x, float y, float z, float across, float down) const;
};

// Those of a room that keep the light of its windows from something. The one that keeps most of it is the first.
std::vector<LightWall> find_light_walls(const RoomWindows& windows, const Relief& relief);

}  // namespace beyond
