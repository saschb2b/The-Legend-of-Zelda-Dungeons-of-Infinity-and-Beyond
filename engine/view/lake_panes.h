// The glass in the arches over the walls of the temple (storey_temple.h). Behind it is the lake (lake_shaders.h): every pixel works out for itself what it sees there.
//
// Its shapes are plain data, so they can be tested by themselves.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/upper_storey.h"

namespace beyond {

struct LakePanes {
    // Four corners for each quad, around it. Their colour says which way the glass faces, has a number for its arch, and the wall: WallFrame::Side
    static std::vector<UpperStorey::Opening> openings(const StoreySite& site);
    static void build(const StoreySite& site, std::vector<Corner>& to);
};

}  // namespace beyond
