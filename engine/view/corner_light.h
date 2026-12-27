// The light in the corners of a mesh, as Modeller makes them: less of it where something stands before a wall, or where that goes into the dark.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

// 0 at 0 and 1 at 1, and level at both ends
inline double eased(double part) {
    part = std::clamp(part, 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

// `part(corner)` says how much of its light each one keeps, from this one on.
template <typename Part>
void darken(std::vector<Corner>& corners, size_t first, Part&& part) {
    constexpr uint32_t kLight = 16;  // where the light from above is in their colour
    for (size_t i = first; i < corners.size(); i++) {
        Corner& corner = corners[i];
        const double light = static_cast<double>(corner.colour >> kLight & 255) * std::clamp(static_cast<double>(part(corner)), 0.0, 1.0);
        corner.colour = (corner.colour & ~(255u << kLight)) | static_cast<uint32_t>(std::lround(light)) << kLight;
    }
}

}  // namespace beyond
