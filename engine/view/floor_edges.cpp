#include "view/floor_edges.h"

#include <algorithm>
#include <cstddef>

#include "view/cells.h"
#include "view/walls.h"

namespace beyond {

FloorEdges::FloorEdges(const Walls& walls) {
    const int width = walls.width(), height = walls.height();
    north.assign(static_cast<size_t>(width), kNone);
    south = north;
    west.assign(static_cast<size_t>(height), kNone);
    east = west;
    for (int row = 0; row < height; row++) {
        for (int column = 0; column < width; column++) {
            if (!walls.lies(column, row)) continue;
            if (walls.kind(column, row) == Walls::kOpen) ends = std::max(ends, row);
            const size_t x = static_cast<size_t>(column), y = static_cast<size_t>(row);
            north[x] = std::min(north[x], row), south[x] = std::min(south[x], height - 1 - row);
            west[y] = std::min(west[y], column), east[y] = std::min(east[y], width - 1 - column);
        }
    }
    for (std::vector<int>* const edge : {&north, &west, &east, &south}) close_doors(*edge);
    const int least = south.empty() ? kNone : *std::min_element(south.begin(), south.end());
    if (least != kNone) last = height - 1 - least;
    // Beyond the walls in the north and in the south there is only what belongs to a doorway.
    const int first = north.empty() ? 0 : *std::min_element(north.begin(), north.end());
    for (int row = 0; row < height; row++) {
        if (row < first || row > last) west[static_cast<size_t>(row)] = east[static_cast<size_t>(row)] = kNone;
    }
}

void FloorEdges::close_doors(std::vector<int>& edge) {
    for (size_t begin = 0, end = 0; begin < edge.size(); begin = end) {
        while (end < edge.size() && edge[end] == edge[begin]) end++;
        const int before = begin ? edge[begin - 1] : kNone, after = end < edge.size() ? edge[end] : kNone, beside = std::min(before, after);
        if (edge[begin] > kRim || beside == kNone || beside <= edge[begin]) continue;
        std::fill(edge.begin() + static_cast<std::ptrdiff_t>(begin), edge.begin() + static_cast<std::ptrdiff_t>(end), beside);
    }
}

}  // namespace beyond
