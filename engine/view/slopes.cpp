#include "view/slopes.h"

#include <algorithm>
#include <cmath>

namespace beyond {

void Slopes::add_lower(const std::vector<uint8_t>& only) {
    relief_.depths = sink();
    const Looks looks = look(relief_.depths);
    if (!relief_.indoors) {
        // Behind the walls of a room there is nothing.
        show([](uint16_t cell, int, int) { return !(cell & (kCellInner | kCellWall | kCellCover)); });
        add_pass(Relief::kLowerRim, relief_.depths, looks);
    }
    shown_ = only;
    add_pass(Relief::kLower, relief_.depths, looks);
    if (relief_.indoors) return;
    show([this](uint16_t, int column, int row) { return is_rail(column, row); });
    add_pass(Relief::kUpper, relief_.depths, looks);
}

void Slopes::add_upper() {
    relief_.heights = raise(kCellWall);
    for (float& height : relief_.heights) height *= kWallHeight;
    cut_away();
    const Looks looks = look(relief_.heights);
    // Beyond a roof under the open sky there is nothing to show.
    show([](uint16_t cell, int, int) { return !(cell & kCellInner) && (cell & (kCellWall | kCellCover)); });
    add_pass(Relief::kUpperRim, relief_.heights, looks);
    show([this](uint16_t cell, int column, int row) { return (cell & kCellInner) && !is_rail(column, row); });
    add_pass(Relief::kUpper, relief_.heights, looks);
    show([](uint16_t cell, int, int) { return (cell & kCellInner) && (cell & kCellHigher); });
    add_pass(Relief::kHigher, relief_.heights, looks);
    show([](uint16_t cell, int, int) { return (cell & kCellInner) && (cell & kCellAbove); });
    add_pass(Relief::kRoof, relief_.heights, looks);
}

// --- Heights ---------------------------------------------------------------------------------------------------------

void Slopes::set_corners(Heights& heights, int column, int row, float height) const {
    const size_t at = point(column, row);
    heights[at] = heights[at + 1] = heights[at + stride_] = heights[at + stride_ + 1] = height;
}

// The distance to the nearest open floor becomes height, from 0 to 1 in three steps: walls lean out from the floor to the ceiling.
Slopes::Heights Slopes::raise(uint16_t solid) const {
    constexpr float kFar = 3;
    Heights heights(points(), kFar);
    for (int row = 0; row < grid_.height; row++) {
        for (int column = 0; column < grid_.width; column++) {
            if (!(grid_.cell(column, row) & solid)) set_corners(heights, column, row, 0);
        }
    }
    // Calls `visit` with a point and each of the eight around it.
    const auto around = [&](int column, int row, auto&& visit) {
        for (int y = std::max(row - 1, 0); y <= std::min(row + 1, grid_.height); y++) {
            for (int x = std::max(column - 1, 0); x <= std::min(column + 1, grid_.width); x++) visit(heights[point(x, y)]);
        }
    };
    for (const float step : {0.0f, 1.0f}) {
        for (int row = 0; row <= grid_.height; row++) {
            for (int column = 0; column <= grid_.width; column++) {
                float& height = heights[point(column, row)];
                if (height != kFar) continue;
                bool beside = false;
                around(column, row, [&](float other) { beside = beside || other == step; });
                if (beside) height = step + 1;
            }
        }
    }
    // Narrow pieces would only grow a small bump.
    for (int row = 0; row <= grid_.height; row++) {
        for (int column = 0; column <= grid_.width; column++) {
            float& height = heights[point(column, row)];
            if (height != 1) continue;
            float highest = 0;
            around(column, row, [&](float other) { highest = std::max(highest, other); });
            if (highest == 1) height = 0;
        }
    }
    for (float& height : heights) height /= kFar;
    return heights;
}

// A single step in the line of a wall hides nothing behind it.
bool Slopes::hides_something(int column, int row) const {
    for (int y = row; y < std::min(row + 4, grid_.height) && (grid_.cell(column, y) & kCellWall); y++) {
        const float* at = &relief_.heights[point(column, y + 1)];
        if (std::max(at[0], at[1]) > kWallHeight / 2) return true;
    }
    return false;
}

// The camera looks over the walls south of a floor from behind. They stay low so that their doors, cracks and lights remain
// visible, and the walls beside them slope down to meet them.
void Slopes::cut_away() {
    constexpr float kLow = 0.35f, kSlope = 0.13f;
    Heights part(points(), 1);
    for (int column = 0; column < grid_.width; column++) {
        int behind = 0;
        for (int row = 1; row < grid_.height; row++) {
            if (!(grid_.cell(column, row) & kCellWall)) {
                behind = 4;
            } else if (behind == 4 && !hides_something(column, row)) {
                behind = 0;
            } else if (behind > 0) {
                behind--;
                part[point(column, row)] = part[point(column + 1, row)] = kLow;
            }
        }
    }
    // Two sweeps spread a gentle slope away from the low walls.
    for (int row = 0; row <= grid_.height; row++) {
        for (int column = 0; column <= grid_.width; column++) {
            float* at = &part[point(column, row)];
            if (column > 0) *at = std::min(*at, at[-1] + kSlope);
            if (row > 0) *at = std::min(*at, *(at - stride_) + kSlope);
        }
    }
    for (int row = grid_.height; row >= 0; row--) {
        for (int column = grid_.width; column >= 0; column--) {
            float* at = &part[point(column, row)];
            if (column < grid_.width) *at = std::min(*at, at[1] + kSlope);
            if (row < grid_.height) *at = std::min(*at, at[stride_] + kSlope);
            relief_.heights[point(column, row)] *= *at;
        }
    }
}

// The lower floor rises to the upper one below every edge and along the stairs, so no gap opens between them.
Slopes::Heights Slopes::sink() const {
    Heights heights = raise(kCellUnder);
    for (int row = 0; row < grid_.height; row++) {
        for (int column = 0; column < grid_.width; column++) {
            if (grid_.cell(column, row) & kCellCover) set_corners(heights, column, row, 1);
        }
    }
    for (const Stairs& stairs : relief_.stairs) {
        const int left = kRim + stairs.x / kTile, top = kRim + stairs.y / kTile, steps = stairs.height / kTile;
        if (steps < 1 || left < 0 || top < 0 || left + 4 > grid_.width || top + steps > grid_.height) continue;
        for (int step = 0; step <= steps; step++) {
            const float part = static_cast<float>(step) / static_cast<float>(steps);
            for (int column = 0; column <= 4; column++) heights[point(left + column, top + step)] = stairs.north ? 1 - part : part;
        }
    }
    for (float& height : heights) height = kLowerFloor * (1 - height);
    return heights;
}

// --- Faces -----------------------------------------------------------------------------------------------------------

// How much of the sky is left between the walls, looking in eight directions.
float Slopes::open_sky(const Heights& heights, int column, int row) const {
    constexpr int kFar = 4;
    constexpr int kAcross[] = {1, 1, 0, -1, -1, -1, 0, 1}, kDown[] = {0, 1, 1, 1, 0, -1, -1, -1};
    const float here = heights[point(column, row)];
    float closed = 0;
    for (int way = 0; way < 8; way++) {
        const float length = way % 2 ? kTile * 1.414f : kTile;
        float steepest = 0;
        for (int step = 1; step <= kFar; step++) {
            const int x = column + kAcross[way] * step, y = row + kDown[way] * step;
            if (x < 0 || y < 0 || x > grid_.width || y > grid_.height) break;
            steepest = std::max(steepest, (heights[point(x, y)] - here) / (static_cast<float>(step) * length));
        }
        if (steepest > 0) closed += steepest / std::sqrt(1 + steepest * steepest) / 8;
    }
    return std::clamp(1 - closed * 1.5f, 0.25f, 1.0f);
}

Slopes::Looks Slopes::look(const Heights& heights) const {
    // Most of a room is flat, and there the sky is open.
    constexpr int kFar = 4;
    std::vector<uint8_t> level(heights.size());  // so many points to the left of this one are as high as it is
    for (int row = 0; row <= grid_.height; row++) {
        for (int column = 1; column <= grid_.width; column++) {
            const size_t at = point(column, row);
            if (heights[at] == heights[at - 1]) level[at] = static_cast<uint8_t>(std::min(level[at - 1] + 1, 2 * kFar));
        }
    }
    const auto is_flat = [&](int column, int row) {
        if (column < kFar || column + kFar > grid_.width || row < kFar || row + kFar > grid_.height) return false;
        const float here = heights[point(column, row)];
        for (int y = row - kFar; y <= row + kFar; y++) {
            const size_t at = point(column + kFar, y);
            if (level[at] < 2 * kFar || heights[at] != here) return false;
        }
        return true;
    };
    Looks looks(points());
    for (int row = 0; row <= grid_.height; row++) {
        for (int column = 0; column <= grid_.width; column++) {
            if (is_flat(column, row)) continue;
            const float* at = &heights[point(column, row)];
            const float across = ((column > 0 ? at[-1] : *at) - (column < grid_.width ? at[1] : *at)) / (2 * kTile);
            const float down = ((row > 0 ? *(at - stride_) : *at) - (row < grid_.height ? at[stride_] : *at)) / (2 * kTile);
            const float length = std::sqrt(across * across + down * down + 1);
            looks[point(column, row)] = {across / length, down / length,
                                         static_cast<uint8_t>(std::lrint(255 * open_sky(heights, column, row)))};
        }
    }
    return looks;
}

// Whether a tile has the end of the rail beside a stair, which is drawn with the upper floor. It goes down with the stair, or the
// lower floor would show between it and the rest of the rail.
bool Slopes::is_rail(int column, int row) const {
    if (relief_.depths.empty() || !(grid_.cell(column, row) & kCellCover)) return false;
    const auto is_on = [&](const Stairs& stairs) { return stairs.has((column - kRim) * kTile, (row - kRim) * kTile); };
    return std::any_of(relief_.stairs.begin(), relief_.stairs.end(), is_on);
}

// A platform has no picture of its sides. They stretch the floor beside it, and read as walls once they are dark.
float Slopes::light_on_side(const Heights& heights, int column, int row) const {
    if (grid_.cell(column, row) & (kCellWall | kCellUnder)) return 1;
    const float *top = &heights[point(column, row)], *bottom = top + stride_;
    const float highest = std::max({top[0], top[1], bottom[0], bottom[1]}), lowest = std::min({top[0], top[1], bottom[0], bottom[1]});
    return highest - lowest > -kLowerFloor * 0.9f ? 0.6f : 1;
}

bool Slopes::is_plain(const Heights& heights, const Looks& looks, int column, int row) const {
    const size_t at = point(column, row);
    const auto same = [&](size_t other) { return heights[other] == heights[at] && looks[other].plain(); };
    return same(at) && same(at + 1) && same(at + stride_) && same(at + stride_ + 1);
}

void Slopes::add_quad(const Heights& heights, const Looks& looks, int left, int right, int row) {
    const uint32_t light = static_cast<uint32_t>(std::lrint(255 * light_on_side(heights, left, row)));
    const auto byte = [](float part) { return static_cast<uint32_t>(std::lrint(128 + 127 * part)); };
    // From the upper right corner around it: the two triangles meet between that and the lower left one. Where a quad is folded so
    // that both can be seen, the lower one lies in front.
    const int columns[] = {right, left, left, right}, rows[] = {row, row, row + 1, row + 1};
    for (int i = 0; i < 4; i++) {
        const size_t at = point(columns[i], rows[i]);
        const Look& there = looks[at];
        const float x = relief_.x + static_cast<float>(columns[i] * kTile), y = relief_.y + static_cast<float>(rows[i] * kTile);
        relief_.corners.push_back({x, y, heights[at], byte(there.x) | byte(there.y) << 8 | static_cast<uint32_t>(there.open) << 16 | light << 24, x, y});
    }
}

void Slopes::add_pass(Relief::Pass pass, const Heights& heights, const Looks& looks) {
    constexpr int kPartRows = 16;
    for (int from = 0; from < grid_.height; from += kPartRows) {
        const int to = std::min(from + kPartRows, grid_.height);
        const uint32_t first = static_cast<uint32_t>(relief_.corners.size() / 4);
        for (int row = from; row < to; row++) {
            for (int column = 0; column < grid_.width; column++) {
                if (!shown_[grid_.at(column, row)]) continue;
                int stop = column + 1;
                // Plain floor is joined into long strips.
                if (is_plain(heights, looks, column, row)) {
                    while (stop < grid_.width && shown_[grid_.at(stop, row)] && is_plain(heights, looks, stop, row)) stop++;
                }
                add_quad(heights, looks, column, stop, row);
                column = stop - 1;
            }
        }
        const uint32_t count = static_cast<uint32_t>(relief_.corners.size() / 4) - first;
        if (count == 0) continue;
        relief_.parts.push_back({pass, Relief::kLevel, first, count, relief_.y + static_cast<float>(from * kTile),
                                 relief_.y + static_cast<float>(to * kTile)});
    }
}

}  // namespace beyond
