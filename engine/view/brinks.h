// The upper edge of a cliff, as it stands in the way of a low light. In the model that is as straight as a wall's, and boulders lie along it (crests.h). While
// the light is high nobody sees that, but the evening sun and the moon throw this edge far over sand and water, and there a straight line looks like the seam
// of two pictures. So the edge rises and falls in the heights that keep the light away (height_map.h), as boulders do, the more the lower the light is. It
// does so only where the light comes from behind it: whatever lies on the cliff keeps all of its own.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/height_map.h"
#include "view/room_shade.h"

namespace beyond {

class Brinks {
public:
    static constexpr float kMost = 6.5f;  // pixels over the edge

    // Finds everything that rises over its floor as `high` as a cliff and falls off behind that.
    void find(const HeightMap& heights, float high);
    // For light that falls so, and at noon like `noon`: then all edges are straight. The heights have to be those in which they were found.
    void raise(HeightMap& heights, const Slant& fall, const Slant& noon) const;
    void clear() { points_.clear(), found_ = false; }
    bool are_found() const { return found_; }

private:
    struct Point {
        uint32_t at;              // in the heights,
        int16_t rise;             // which are this there
        int8_t behind_x, behind_y;  // where it falls off
        uint8_t much;             // how far it goes up, of 255
    };
    std::vector<Point> points_;
    bool found_ = false;
};

}  // namespace beyond
