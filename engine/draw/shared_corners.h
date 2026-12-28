// Which corners of a mesh are the same. Each of them goes to the graphics processor once and is worked out once there.
//
// The quads of a net have their knots in common, but every quad comes with four corners of its own. So a chip would work out most knots four times,
// and for the weakest ones the corners of a forest cost more than its pixels.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

struct SharedCorners {
    std::vector<Corner> corners;   // each of them once,
    std::vector<uint16_t> order;   // and which of them make the two triangles of every quad, counted from the first corner of its stretch
    std::vector<uint32_t> firsts;  // of every stretch
};

// `stretch`: so many quads are drawn at once, 16384 at most, as a number in `order` has 16 bits. Nothing if there is little that they share.
// `one_sided`: both triangles of a quad go around it the same way, for Graphics::kOneSided.
SharedCorners share_corners(const Corner* corners, size_t quads, size_t stretch, bool one_sided = false);
// Many chips work out all corners between the first and the last one that a drawing names, whether it needs them or not. So a part of a mesh must not name
// one from far away: what lies further back than this is sent once more.
constexpr size_t kFarthestShared = 1024;

}  // namespace beyond
