// Tile animation frames stay inside the tile set's range for every timestamp, and invalid frames never wrap into another tile.
#include "draw/tiles.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

#include "tests/system_checks.h"

using namespace beyond;

namespace {

TileSet make_set(std::vector<uint32_t>& order) {
    constexpr int kColumns = 125, kFrames = 8, kTiles = 500;
    order.resize(static_cast<size_t>(kTiles * kFrames));
    for (int tile = 0; tile < kTiles; tile++) {
        for (int frame = 0; frame < kFrames; frame++) {
            order[static_cast<size_t>(tile * kFrames + frame)] = static_cast<uint32_t>(tile);
        }
    }
    // Tile 427 animates across tiles 427, 432 and 433, while its neighbour 428 stays still.
    const uint32_t grass[kFrames] = {427, 432, 433, 432, 427, 432, 433, 432};
    for (int frame = 0; frame < kFrames; frame++) order[static_cast<size_t>(427 * kFrames + frame)] = grass[frame];

    TileSet set;
    set.columns = kColumns;
    set.frames = kFrames;
    set.frame_length = 125000;
    set.width = 1.0f / static_cast<float>(kColumns);
    set.height = 1.0f / static_cast<float>(kColumns);
    set.right_by = set.width;
    set.down_by = set.height;
    set.order = &order;
    return set;
}

bool same_uv(const float a[4], const float b[4]) {
    for (int i = 0; i < 4; i++) {
        if (std::fabs(a[i] - b[i]) > 1e-6f) return false;
    }
    return true;
}

void frames_are_in_range() {
    std::vector<uint32_t> order;
    const TileSet set = make_set(order);
    check_same(set.frame_at(0), 0, "frame at 0");
    check_same(set.frame_at(124999), 0, "frame just before step 1");
    check_same(set.frame_at(125000), 1, "frame at step 1");
    check_same(set.frame_at(875000), 7, "frame at step 7");
    check_same(set.frame_at(1000000), 0, "frame wraps at 8");

    check_same(set.frame_at(-1), 7, "frame just before 0 wraps to last frame");
    check_same(set.frame_at(-125000), 7, "frame at -1 step wraps to 7");
    check_same(set.frame_at(-125001), 6, "frame just past -1 step wraps to 6");
    check_same(set.frame_at(-875000), 1, "frame at -7 steps wraps to 1");
    check_same(set.frame_at(-55000000), 0, "frame at -55 seconds stays in range");
    check_same(set.frame_at(-55125000), 7, "frame at -55.125 seconds wraps to 7");
    const int min_frame = set.frame_at(std::numeric_limits<int64_t>::min());
    check(min_frame >= 0 && min_frame < set.frames, "INT64_MIN stays in range");

    TileSet still = set;
    still.frames = 1;
    check_same(still.frame_at(-55125000), 0, "single-frame set always picks frame 0");
}

void find_rejects_bad_frames() {
    std::vector<uint32_t> order;
    const TileSet set = make_set(order);
    float u[4] = {}, v[4] = {}, expected_u[4] = {}, expected_v[4] = {};

    check(!set.find(0, 0, u, v), "tile 0 is empty");
    check(!set.find(100, -1, u, v), "negative frame does not wrap into tile - 1");
    check(!set.find(428 | kTileMirrored, -7, u, v), "negative frame on mirrored tile does not wrap into neighbour animation");
    check(!set.find(100, set.frames, u, v), "frame past end does not spill into tile + 1");

    check(set.find(428 | kTileMirrored, 0, expected_u, expected_v), "frame 0 of tile 428 exists");
    check(set.find(428 | kTileMirrored, set.frame_at(-875000), u, v) && same_uv(u, expected_u) && same_uv(v, expected_v),
          "static tile keeps its own UVs for a negative timestamp");

    TileSet empty = set;
    empty.order = nullptr;
    check(!empty.find(100, 0, u, v), "missing order table returns false");
}

}  // namespace

int main() {
    frames_are_in_range();
    find_rejects_bad_frames();
    return result();
}
