#include "view/growth.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "draw/tiles.h"
#include "view/cells.h"
#include "view/sheet.h"
#include "view/walls.h"

namespace beyond {

namespace {

// Tufts, flowers, stumps, and stones on a path
struct Growing {
    uint8_t column, row, grows;
};
constexpr Growing kGrowing[] = {
    {112, 2, kGrowsLeft}, {113, 2, kGrowsRight}, {114, 2, kGrowsRight}, {115, 2, kGrowsFlower}, {115, 3, kGrowsLeft},
    {116, 2, kGrowsLeft}, {117, 2, kGrowsRight}, {118, 3, kGrowsLeft},  {119, 3, kGrowsRight},
    {7, 0, kGrowsStump}, {8, 0, kGrowsPart}, {7, 1, kGrowsPart}, {8, 1, kGrowsPart},
    {7, 2, kGrowsPetalStump}, {8, 2, kGrowsPart}, {7, 3, kGrowsPart}, {8, 3, kGrowsPart},
    {35, 76, kGrowsStone}, {39, 76, kGrowsStone}, {35, 77, kGrowsPebble}, {39, 77, kGrowsPebble},
};
// Tufts and flowers are two by two tiles each. Those without a picture say nothing about the ground.
constexpr uint32_t kTuftsLeft = 112, kTuftsRight = 120, kTuftsTop = 2, kTuftsBottom = 4;
// The edges of a path. Its middle is the tile at 90, 78, below the uppermost one. The path of the village lies in the same way around 37, 78.
constexpr int kPathColumn = 37, kPathRow = 78, kToVillage = 90 - kPathColumn;
struct Edge {
    uint8_t column, row;
    GrowthLine line;
};
constexpr Edge kEdges[] = {
    {89, 76, {2, {{10, 16}, {16, 12}}, 1, 2}},
    {90, 76, {4, {{0, 12}, {5, 8}, {11, 8}, {16, 12}}, 0, 2}},
    {91, 76, {2, {{0, 12}, {6, 16}}, -1, 2}},
    {89, 77, {3, {{2, 16}, {3, 3}, {16, 1}}, 1, 1}},
    {91, 77, {3, {{0, 1}, {13, 3}, {14, 16}}, -1, 1}},
    {88, 78, {3, {{13, 0}, {8, 7}, {12, 16}}, 2, 0}},
    {92, 78, {3, {{3, 0}, {8, 7}, {4, 16}}, -2, 0}},
    {89, 79, {3, {{2, 0}, {4, 13}, {16, 14}}, 1, -1}},
    {91, 79, {3, {{0, 14}, {12, 13}, {14, 0}}, -1, -1}},
    {89, 80, {2, {{10, 0}, {16, 4}}, 1, -2}},
    {90, 80, {4, {{0, 4}, {5, 8}, {11, 8}, {16, 4}}, 0, -2}},
    {91, 80, {2, {{0, 4}, {6, 0}}, -1, -2}},
};

}  // namespace

std::vector<GrassEdge> find_grass(const Walls& walls, const std::vector<Rectangle>& falls) {
    constexpr double kStream = 120, kFace = 90;  // north and south of the corner of a fall
    std::vector<GrassEdge> edges;
    for (int row = 0; row < walls.height(); row++) {
        for (int column = 0; column < walls.width(); column++) {
            const Walls::Tile& tile = walls.tile(column, row);
            if (tile.kind != Walls::kHigh || !tile.inner) continue;
            if (tile.dusk && std::min(walls.point(column, row).out, walls.point(column + 1, row + 1).out) < 2) continue;  // it is too dark there
            const bool south = walls.lies(column, row + 1), east = walls.lies(column + 1, row), west = walls.lies(column - 1, row);
            const bool face = south || east || west || walls.lies(column + 1, row + 1) || walls.lies(column - 1, row + 1);
            const bool north = !face && walls.kind(column, row - 1) == Walls::kLow;
            const double left = walls.x() + column * kTile, right = left + kTile, top = walls.y() + row * kTile, bottom = top + kTile;
            const double middle_x = (left + right) / 2, middle_y = (top + bottom) / 2, z = walls.base() + tile.height;
            const bool wet = std::any_of(falls.begin(), falls.end(), [&](const Rectangle& fall) {
                return middle_x > fall.left && middle_x < fall.right && middle_y > fall.top - kStream && middle_y < fall.top + kFace;
            });
            if (wet) continue;
            if (south || north) edges.push_back({left, top, right, top, z, 0, north});
            // A wall that looks aside leans back further than a tile, so its edge is above the next one.
            const double over = south ? 0 : std::max(walls.lean_aside() - 1, 0.0) * kTile;
            if (east) edges.push_back({left - over, top, left - over, bottom, z, 1});
            if (west) edges.push_back({right + over, top, right + over, bottom, z, -1});
            if (!face) edges.push_back({middle_x, middle_y, middle_x, middle_y, z});
        }
    }
    return edges;
}

uint8_t growth_of(uint32_t tile) {
    const uint32_t number = tile & kTileNumber, column = number % Sheet::kColumns, row = number / Sheet::kColumns;
    for (const Growing& growing : kGrowing) {
        if (growing.column != column || growing.row != row) continue;
        return (tile & kTileMirrored) && growing.grows < kGrowsFlower ? static_cast<uint8_t>(kGrowsLeft + kGrowsRight - growing.grows) : growing.grows;
    }
    for (size_t i = 0; i < std::size(kEdges); i++) {
        if (kEdges[i].row != row) continue;
        if (kEdges[i].column == column) return static_cast<uint8_t>(kGrowsEdge + i);
        if (kEdges[i].column == column + kToVillage) return static_cast<uint8_t>(kGrowsSoilEdge + i);
    }
    return kGrowsNothing;
}

uint32_t ground_below(uint32_t tile) {
    const uint8_t grows = growth_of(tile);
    if (grows == kGrowsStone || grows == kGrowsPebble) return kPathRow * Sheet::kColumns + kPathColumn;
    const uint32_t number = tile & kTileNumber, column = number % Sheet::kColumns, row = number / Sheet::kColumns;
    const bool is_tuft = column >= kTuftsLeft && column < kTuftsRight && row >= kTuftsTop && row < kTuftsBottom;
    return is_tuft || (grows != kGrowsNothing && grows < kGrowsEdge) ? 0 : tile;
}

const GrowthLine* line_of(uint8_t grows) {
    const size_t edge = grows < kGrowsSoilEdge ? static_cast<size_t>(grows - kGrowsEdge) : static_cast<size_t>(grows - kGrowsSoilEdge);
    return grows >= kGrowsEdge && edge < std::size(kEdges) ? &kEdges[edge].line : nullptr;
}

// On the other side of the nearest piece of the line than the path's middle.
bool GrowthLine::has_grass(double x, double y, double more) const {
    double nearest = 1e9, side = 0;
    for (int i = 0; i + 1 < count; i++) {
        const double from_x = points[i].x / 2.0, from_y = points[i].y / 2.0, way_x = points[i + 1].x / 2.0 - from_x, way_y = points[i + 1].y / 2.0 - from_y;
        const double part = std::clamp(((x - from_x) * way_x + (y - from_y) * way_y) / (way_x * way_x + way_y * way_y), 0.0, 1.0);
        const double far = std::hypot(from_x + way_x * part - x, from_y + way_y * part - y);
        if (far >= nearest) continue;
        nearest = far;
        const auto cross = [&](double at_x, double at_y) { return way_x * (at_y - from_y) - way_y * (at_x - from_x); };
        side = (cross(x, y) > 0) == (cross(4 + path_x * 8, 4 + path_y * 8) > 0) ? -far : far;
    }
    return side > more;
}

}  // namespace beyond
