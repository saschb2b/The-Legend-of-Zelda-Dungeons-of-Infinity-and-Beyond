#include "view/wall_map.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace beyond {

namespace {

constexpr int kNone = 1000;  // cells, further away than anything counts

struct Way {
    int across = kNone, down = kNone;
    int square() const { return across * across + down * down; }
};

}  // namespace

// Every cell asks its neighbours for the way to the marked one that is next to them: once from the first to the last, and once back.
std::vector<float> distances(const std::vector<uint8_t>& marked, int width, int height) {
    std::vector<Way> ways(marked.size());
    const auto at = [&](int column, int row) -> Way& { return ways[static_cast<size_t>(row * width + column)]; };
    for (size_t i = 0; i < marked.size(); i++) {
        if (marked[i]) ways[i] = {0, 0};
    }
    const auto ask = [&](Way& own, int column, int row, int across, int down) {
        if (column + across < 0 || row + down < 0 || column + across >= width || row + down >= height) return;
        const Way& other = at(column + across, row + down);
        if (other.across == kNone) return;
        const Way way{other.across + across, other.down + down};
        if (way.square() < own.square()) own = way;
    };
    for (const int turn : {1, -1}) {
        for (int i = 0; i < height; i++) {
            const int row = turn > 0 ? i : height - 1 - i;
            for (int j = 0; j < width; j++) {
                const int column = turn > 0 ? j : width - 1 - j;
                Way& own = at(column, row);
                ask(own, column, row, -turn, 0);
                for (int across = -1; across <= 1; across++) ask(own, column, row, across, -turn);
            }
            // What lies on the other side in the same row
            for (int j = 0; j < width; j++) {
                const int column = turn > 0 ? width - 1 - j : j;
                ask(at(column, row), column, row, turn, 0);
            }
        }
    }
    std::vector<float> far(marked.size());
    std::transform(ways.begin(), ways.end(), far.begin(), [](const Way& way) { return std::sqrt(static_cast<float>(way.square())); });
    return far;
}

WallMap map_walls(const Relief& relief) {
    WallMap map;
    map.x = relief.x;
    map.y = relief.y;
    if (!relief.walls) return map;
    map.empty = false;
    constexpr int kParts = kTile / WallMap::kCell;  // cells side by side in a tile
    const int width = relief.width * kParts, height = relief.height * kParts;
    map.picture.width = width;
    map.picture.height = height;
    map.picture.rgba.assign(static_cast<size_t>(width * height) * 4, 255);
    const auto measure = [&](const Walls& walls, size_t channel) {
        std::vector<uint8_t> firm(static_cast<size_t>(width * height)), free(firm.size());
        for (int row = 0; row < height; row++) {
            for (int column = 0; column < width; column++) {
                const bool is_open = walls.kind(column / kParts, row / kParts) == Walls::kOpen;
                (is_open ? free : firm)[static_cast<size_t>(row * width + column)] = 1;
            }
        }
        const std::vector<float> to_walls = distances(firm, width, height), to_floor = distances(free, width, height);
        for (size_t i = 0; i < firm.size(); i++) {
            // The foot of a wall lies between the middles of two cells.
            const float far = ((firm[i] ? -to_floor[i] : to_walls[i]) + (firm[i] ? 0.5f : -0.5f)) * WallMap::kCell;
            map.picture.rgba[i * 4 + channel] = static_cast<uint8_t>(std::lround(std::clamp(far / WallMap::kFar * 0.5f + 0.5f, 0.0f, 1.0f) * 255));
        }
    };
    measure(*relief.walls, 0);
    if (relief.below) {
        measure(*relief.below, 1);
    } else {
        for (size_t i = 0; i < map.picture.rgba.size(); i += 4) map.picture.rgba[i + 1] = map.picture.rgba[i];
    }
    return map;
}

float WallMap::free(float at_x, float at_y, bool lower) const {
    if (empty) return kFar;
    const int column = std::clamp(static_cast<int>((at_x - x) / kCell), 0, picture.width - 1);
    const int row = std::clamp(static_cast<int>((at_y - y) / kCell), 0, picture.height - 1);
    const size_t at = static_cast<size_t>(row * picture.width + column) * 4;
    const uint8_t least = lower ? std::min(picture.rgba[at], picture.rgba[at + 1]) : picture.rgba[at];
    return (static_cast<float>(least) / 255 - 0.5f) * 2 * kFar;
}

}  // namespace beyond
