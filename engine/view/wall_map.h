// How far every place on the floors of a room is from the next wall, as a small picture for the shaders of light (lamp_shade.h, thrown_light.h).
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "core/png.h"
#include "view/relief.h"

namespace beyond {

struct WallMap {
    static constexpr int kCell = 4;     // pixels of the room for one of the picture
    static constexpr float kFar = 32;   // pixels. Nothing is counted that is further away

    // Red: from the walls around the upper floor, or of a tall room from all that it has. Green: from what stands beside the lower floor, up to the
    // height of the upper one. Half of the way from 0 to 1 is the foot of a wall, 1 is kFar before it, and 0 as far within.
    Pixels picture;
    float x = 0, y = 0;                 // the place in the room where it begins
    bool empty = true;                  // there are no walls

    float width() const { return static_cast<float>(picture.width * kCell); }
    float height() const { return static_cast<float>(picture.height * kCell); }
    // The same in pixels, below 0 within a wall. `lower`: for the lower floor.
    float free(float at_x, float at_y, bool lower) const;
};

WallMap map_walls(const Relief& relief);

// How far each of some cells is from the next one that is marked, in cells from middle to middle.
std::vector<float> distances(const std::vector<uint8_t>& marked, int width, int height);

}  // namespace beyond
