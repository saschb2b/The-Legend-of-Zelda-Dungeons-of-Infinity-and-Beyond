// What the game paints of grass and flowers on the floor, and the upper edges of cliffs. There the meadow grows (meadow.h).
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

class Walls;

// The upper edge of a wall, on which grass grows. One without a length is the middle of a tile, where some may grow.
struct GrassEdge {
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0, z = 0;
    double out = 0;      // 1 if the wall falls to the east, and -1 if to the west
    bool north = false;  // it falls to the north, where nobody sees its side
    bool rocky = false;  // boulders lie along it (crests.h)
};

// It leaves out where water runs over the edge.
std::vector<GrassEdge> find_grass(const Walls& walls, const std::vector<Rectangle>& falls);

// What a tile right on the floor shows of it: 0 for nothing. A stump with leaves or petals around it stays where a bush has been cut, and is
// told by its upper left tile. Stones lie on the paths of the village. From kGrowsEdge on it is one of the edges of a path through grass, and
// from kGrowsSoilEdge on one of those of a path through bare soil.
enum Growth : uint8_t {
    kGrowsNothing, kGrowsLeft, kGrowsRight, kGrowsFlower, kGrowsStump, kGrowsPetalStump, kGrowsPart, kGrowsStone, kGrowsPebble, kGrowsEdge, kGrowsSoilEdge = 64,
};
uint8_t growth_of(uint32_t tile);
// What is drawn on the floor for such a tile: nothing where all that it shows grows there, and the plain path below its stones.
uint32_t ground_below(uint32_t tile);

// The line along which grass meets a path in the picture of a tile, in half pixels from the tile's corner.
struct GrowthLine {
    struct Point {
        uint8_t x, y;
    };
    int count = 0;
    Point points[4] = {};
    int path_x = 0, path_y = 0;  // the way to the middle of the path
    // Whether grass is there. In pixels from the tile's corner, and `more` pixels further away from the path.
    bool has_grass(double x, double y, double more = 0) const;
};
const GrowthLine* line_of(uint8_t grows);  // or nullptr

}  // namespace beyond
