// How far the floor of a room goes in every line of tiles. The ways through its doors are none of it: only they go on to the edge of the room.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <limits>
#include <vector>

namespace beyond {

class Walls;

struct FloorEdges {
    static constexpr int kNone = std::numeric_limits<int>::max();
    std::vector<int> north, south;  // tiles before the first floor in each column, from that edge of the model,
    std::vector<int> west, east;    // and in each row
    int last = -1, ends = -1;       // the last row of a floor: with the low wall in the south, and without it

    explicit FloorEdges(const Walls& walls);

private:
    static void close_doors(std::vector<int>& edge);
};

}  // namespace beyond
