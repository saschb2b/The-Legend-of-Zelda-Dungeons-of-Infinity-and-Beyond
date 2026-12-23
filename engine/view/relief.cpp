#include "view/relief.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace beyond {

namespace {

using Heights = std::vector<float>;

// What the light needs to know at a point.
struct Look {
    float x = 0, y = 0;                  // of the normal
    uint8_t shade = 255;                 // how bright its slope is without real light
    uint8_t open = 255;                  // how much of the sky it sees
    bool plain() const { return shade == 255 && open == 255 && x == 0 && y == 0; }
};
using Looks = std::vector<Look>;

// Builds one model. A cell is a place in the grid of tiles, a point one in the grid of their corners.
class Builder {
public:
    Builder(Relief& relief, const uint8_t* cells)
        : relief_(relief), width_(relief.width), height_(relief.height), stride_(static_cast<size_t>(relief.width) + 1),
          given_(cells, cells + cell(0, relief.height)), cells_(given_), shown_(given_.size()) {}

    void build();

private:
    size_t cell(int column, int row) const { return static_cast<size_t>(row) * static_cast<size_t>(width_) + static_cast<size_t>(column); }
    size_t point(int column, int row) const { return static_cast<size_t>(row) * stride_ + static_cast<size_t>(column); }
    size_t points() const { return point(0, height_ + 1); }
    // The least and the most at the four corners of a tile.
    std::pair<uint8_t, uint8_t> corners_of(const std::vector<uint8_t>& numbers, int column, int row) const {
        const uint8_t* const at = &numbers[point(column, row)];
        return std::minmax({at[0], at[1], at[stride_], at[stride_ + 1]});
    }

    int open_tiles(size_t tile, size_t step, int before, int after) const;
    void close_doorways();
    void set_corners(Heights& heights, int column, int row, float height) const;
    Heights raise(uint8_t solid) const;
    bool hides_something(int column, int row) const;
    void cut_away();
    Heights sink() const;

    uint8_t shade(const Heights& heights, int column, int row) const;
    float open_sky(const Heights& heights, int column, int row) const;
    Looks look(const Heights& heights) const;
    std::vector<uint8_t> reach() const;
    bool ends(int column, int row) const { return corners_of(reach_, column, row).first < 255; }
    bool has_ended(int column, int row) const { return corners_of(reach_, column, row).second == 0; }
    bool is_buried(int column, int row) const;
    bool is_rail(int column, int row) const;
    float light_on_side(const Heights& heights, int column, int row) const;
    bool is_plain(const Heights& heights, const Looks& looks, int column, int row) const;
    void add_quad(const Heights& heights, const Looks& looks, int left, int right, int row);
    void add_pass(Relief::Pass pass, const Heights& heights, const Looks& looks);
    template <typename Test>
    void show(Test&& test) {
        for (int row = 0; row < height_; row++) {
            for (int column = 0; column < width_; column++) shown_[cell(column, row)] = test(cells_[cell(column, row)], column, row);
        }
    }

    Relief& relief_;
    const int width_, height_;           // tiles
    const size_t stride_;                // points in a row
    const std::vector<uint8_t> given_;
    std::vector<uint8_t> cells_;         // with the doorways closed
    std::vector<uint8_t> shown_;         // which tiles belong to the present pass
    std::vector<uint8_t> reach_;         // of the light into the walls, at every point
};

void Builder::build() {
    const auto any = [](uint8_t kind) { return [kind](uint8_t tile) { return (tile & kind) != 0; }; };
    const auto inner = [](uint8_t tile, int, int) { return (tile & kCellInner) != 0; };
    const auto top = given_.begin() + static_cast<ptrdiff_t>(cell(0, kRim));
    relief_.sky = std::none_of(top, top + width_, any(kCellWall));
    relief_.indoors = std::any_of(given_.begin(), given_.end(), any(kCellRoof));
    if (relief_.indoors) close_doorways();
    reach_ = reach();

    relief_.heights = raise(kCellWall);
    for (float& height : relief_.heights) height *= kWallHeight;
    cut_away();
    if (!std::all_of(given_.begin(), given_.end(), any(kCellCover))) {
        relief_.depths = sink();
        const Looks looks = look(relief_.depths);
        show([](uint8_t tile, int, int) { return !(tile & (kCellInner | kCellWall | kCellCover)); });
        add_pass(Relief::kLowerRim, relief_.depths, looks);
        show(inner);
        add_pass(Relief::kLower, relief_.depths, looks);
        show([this](uint8_t, int column, int row) { return is_rail(column, row); });
        add_pass(Relief::kUpper, relief_.depths, looks);
    }
    const Looks looks = look(relief_.heights);
    // Beyond a roof under the open sky there is nothing to show.
    show([](uint8_t tile, int, int) { return !(tile & kCellInner) && (tile & (kCellWall | kCellCover)); });
    add_pass(Relief::kUpperRim, relief_.heights, looks);
    show([this](uint8_t tile, int column, int row) { return (tile & kCellInner) && !is_buried(column, row) && !is_rail(column, row); });
    add_pass(Relief::kUpper, relief_.heights, looks);

    show([](uint8_t tile, int, int) { return (tile & kCellInner) && (tile & kCellHigher); });
    add_pass(Relief::kHigher, relief_.heights, looks);
    // In the far corners of the picture the ceiling goes on a little past both sides of the room.
    show([this](uint8_t tile, int column, int row) {
        const bool beside = column >= kRim - 2 && column < width_ - kRim + 2 && row >= kRim && row < height_ - kRim;
        return tile & kCellInner ? (tile & kCellAbove) != 0 : beside && (tile & kCellRoof);
    });
    add_pass(Relief::kRoof, relief_.heights, looks);
    show([this](uint8_t tile, int column, int row) { return (tile & kCellInner) && ends(column, row); });
    add_pass(Relief::kBeyond, relief_.heights, looks);
}

// --- Heights ---------------------------------------------------------------------------------------------------------

// How many tiles without a wall lie in a line through this one, at most seven to each side. The tile itself counts twice.
int Builder::open_tiles(size_t tile, size_t step, int before, int after) const {
    int found = 0;
    size_t at = tile;
    for (int i = 0; i < std::min(before, 7) && !(given_[at] & kCellWall); i++, at -= step) found++;
    at = tile;
    for (int i = 0; i < std::min(after, 7) && !(given_[at] & kCellWall); i++, at += step) found++;
    return found;
}

// A doorway is painted on the wall around it, so it rises with that wall.
void Builder::close_doorways() {
    constexpr int kBand = kRim + 5;
    for (int row = 0; row < height_; row++) {
        for (int column = 0; column < width_; column++) {
            const size_t tile = cell(column, row);
            if (given_[tile] & kCellWall) continue;
            const bool ends = row < kBand || row >= height_ - kBand, sides = column < kBand || column >= width_ - kBand;
            if ((ends && open_tiles(tile, 1, column, width_ - 1 - column) <= 7) ||
                (sides && open_tiles(tile, static_cast<size_t>(width_), row, height_ - 1 - row) <= 7)) {
                cells_[tile] |= kCellWall;
            }
        }
    }
}

void Builder::set_corners(Heights& heights, int column, int row, float height) const {
    const size_t at = point(column, row);
    heights[at] = heights[at + 1] = heights[at + stride_] = heights[at + stride_ + 1] = height;
}

// The distance to the nearest open floor becomes height, from 0 to 1 in three steps: walls lean out from the floor to the ceiling.
Heights Builder::raise(uint8_t solid) const {
    constexpr float kFar = 3;
    Heights heights(points(), kFar);
    for (int row = 0; row < height_; row++) {
        for (int column = 0; column < width_; column++) {
            if (!(cells_[cell(column, row)] & solid)) set_corners(heights, column, row, 0);
        }
    }
    // Calls `visit` with a point and each of the eight around it.
    const auto around = [&](int column, int row, auto&& visit) {
        for (int y = std::max(row - 1, 0); y <= std::min(row + 1, height_); y++) {
            for (int x = std::max(column - 1, 0); x <= std::min(column + 1, width_); x++) visit(heights[point(x, y)]);
        }
    };
    for (const float step : {0.0f, 1.0f}) {
        for (int row = 0; row <= height_; row++) {
            for (int column = 0; column <= width_; column++) {
                float& height = heights[point(column, row)];
                if (height != kFar) continue;
                bool beside = false;
                around(column, row, [&](float other) { beside = beside || other == step; });
                if (beside) height = step + 1;
            }
        }
    }
    // Narrow pieces would only grow a small bump.
    for (int row = 0; row <= height_; row++) {
        for (int column = 0; column <= width_; column++) {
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
bool Builder::hides_something(int column, int row) const {
    for (int y = row; y < std::min(row + 4, height_) && (cells_[cell(column, y)] & kCellWall); y++) {
        const float* at = &relief_.heights[point(column, y + 1)];
        if (std::max(at[0], at[1]) > kWallHeight / 2) return true;
    }
    return false;
}

// The camera looks over the walls south of a floor from behind. They stay low so that their doors, cracks and lights remain
// visible, and the walls beside them slope down to meet them.
void Builder::cut_away() {
    constexpr float kLow = 0.35f, kSlope = 0.13f;
    Heights part(points(), 1);
    for (int column = 0; column < width_; column++) {
        int behind = 0;
        for (int row = 1; row < height_; row++) {
            if (!(cells_[cell(column, row)] & kCellWall)) {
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
    for (int row = 0; row <= height_; row++) {
        for (int column = 0; column <= width_; column++) {
            float* at = &part[point(column, row)];
            if (column > 0) *at = std::min(*at, at[-1] + kSlope);
            if (row > 0) *at = std::min(*at, *(at - stride_) + kSlope);
        }
    }
    for (int row = height_; row >= 0; row--) {
        for (int column = width_; column >= 0; column--) {
            float* at = &part[point(column, row)];
            if (column < width_) *at = std::min(*at, at[1] + kSlope);
            if (row < height_) *at = std::min(*at, at[stride_] + kSlope);
            relief_.heights[point(column, row)] *= *at;
        }
    }
}

// The lower floor rises to the upper one below every edge and along the stairs, so no gap opens between them.
Heights Builder::sink() const {
    Heights heights = raise(kCellUnder);
    for (int row = 0; row < height_; row++) {
        for (int column = 0; column < width_; column++) {
            if (cells_[cell(column, row)] & kCellCover) set_corners(heights, column, row, 1);
        }
    }
    for (const Stairs& stairs : relief_.stairs) {
        const int left = kRim + stairs.x / kTile, top = kRim + stairs.y / kTile, steps = stairs.height / kTile;
        if (steps < 1 || left < 0 || top < 0 || left + 4 > width_ || top + steps > height_) continue;
        for (int step = 0; step <= steps; step++) {
            const float part = static_cast<float>(step) / static_cast<float>(steps);
            for (int column = 0; column <= 4; column++) heights[point(left + column, top + step)] = stairs.north ? 1 - part : part;
        }
    }
    for (float& height : heights) height = kLowerFloor * (1 - height);
    return heights;
}

// --- Faces -----------------------------------------------------------------------------------------------------------

// Soft shade from the slope: faces turned to the camera are lit, those turned away are dark.
uint8_t Builder::shade(const Heights& heights, int column, int row) const {
    const float* at = &heights[point(column, row)];
    const float up = row > 0 ? *(at - stride_) : *at, down = row < height_ ? at[stride_] : *at;
    const float left = column > 0 ? at[-1] : *at, right = column < width_ ? at[1] : *at;
    const float lowest = std::min({up, down, left, right}), highest = std::max({up, down, left, right});
    const float away = std::clamp((down - up) / kWallHeight, 0.0f, 1.0f);
    const float side = std::min(std::fabs(right - left) / kWallHeight, 1.0f);
    float dark = away * 0.42f + side * 0.16f;
    if (*at <= lowest && highest > *at + 4) dark += 0.16f;
    return static_cast<uint8_t>(std::lrint(255 * std::clamp(1 - dark, 0.35f, 1.0f)));
}

// How much of the sky is left between the walls, looking in eight directions.
float Builder::open_sky(const Heights& heights, int column, int row) const {
    constexpr int kFar = 4;
    constexpr int kAcross[] = {1, 1, 0, -1, -1, -1, 0, 1}, kDown[] = {0, 1, 1, 1, 0, -1, -1, -1};
    const float here = heights[point(column, row)];
    float closed = 0;
    for (int way = 0; way < 8; way++) {
        const float length = way % 2 ? kTile * 1.414f : kTile;
        float steepest = 0;
        for (int step = 1; step <= kFar; step++) {
            const int x = column + kAcross[way] * step, y = row + kDown[way] * step;
            if (x < 0 || y < 0 || x > width_ || y > height_) break;
            steepest = std::max(steepest, (heights[point(x, y)] - here) / (static_cast<float>(step) * length));
        }
        if (steepest > 0) closed += steepest / std::sqrt(1 + steepest * steepest) / 8;
    }
    return std::clamp(1 - closed * 1.5f, 0.25f, 1.0f);
}

Looks Builder::look(const Heights& heights) const {
    // Most of a room is flat, and there the sky is open.
    constexpr int kFar = 4;
    std::vector<uint8_t> level(heights.size());  // so many points to the left of this one are as high as it is
    for (int row = 0; row <= height_; row++) {
        for (int column = 1; column <= width_; column++) {
            const size_t at = point(column, row);
            if (heights[at] == heights[at - 1]) level[at] = static_cast<uint8_t>(std::min(level[at - 1] + 1, 2 * kFar));
        }
    }
    const auto is_flat = [&](int column, int row) {
        if (column < kFar || column + kFar > width_ || row < kFar || row + kFar > height_) return false;
        const float here = heights[point(column, row)];
        for (int y = row - kFar; y <= row + kFar; y++) {
            const size_t at = point(column + kFar, y);
            if (level[at] < 2 * kFar || heights[at] != here) return false;
        }
        return true;
    };
    Looks looks(points());
    for (int row = 0; row <= height_; row++) {
        for (int column = 0; column <= width_; column++) {
            if (is_flat(column, row)) continue;
            const float* at = &heights[point(column, row)];
            const float across = ((column > 0 ? at[-1] : *at) - (column < width_ ? at[1] : *at)) / (2 * kTile);
            const float down = ((row > 0 ? *(at - stride_) : *at) - (row < height_ ? at[stride_] : *at)) / (2 * kTile);
            const float length = std::sqrt(across * across + down * down + 1);
            looks[point(column, row)] = {across / length, down / length, shade(heights, column, row),
                                         static_cast<uint8_t>(std::lrint(255 * open_sky(heights, column, row)))};
        }
    }
    return looks;
}

// Indoors a room looks as if it were cut open: behind its walls the ceiling ends after one tile.
std::vector<uint8_t> Builder::reach() const {
    constexpr uint8_t kReach[] = {255, 255, 255, 255, 215, 0};
    constexpr uint8_t kFar = std::size(kReach) - 1;
    std::vector<uint8_t> away(points(), relief_.indoors ? kFar : 0);  // in tiles
    for (int row = 0; row < height_; row++) {
        for (int column = 0; column < width_; column++) {
            if ((cells_[cell(column, row)] & (kCellWall | kCellInner)) != kCellInner) continue;
            const size_t at = point(column, row);
            away[at] = away[at + 1] = away[at + stride_] = away[at + stride_ + 1] = 0;
        }
    }
    // One sweep there and one back, each with the four of the eight neighbours that it has seen already.
    const auto closer = [&](int column, int row, int side, int down) {
        uint8_t& here = away[point(column, row)];
        const auto beside = [&](int x, int y) {
            if (x >= 0 && y >= 0 && x <= width_ && y <= height_) here = std::min<uint8_t>(here, static_cast<uint8_t>(away[point(x, y)] + 1));
        };
        beside(column + side, row);
        for (int across = -1; across <= 1; across++) beside(column + across, row + down);
    };
    for (int row = 0; row <= height_; row++) {
        for (int column = 0; column <= width_; column++) closer(column, row, -1, -1);
    }
    for (int row = height_; row >= 0; row--) {
        for (int column = width_; column >= 0; column--) closer(column, row, 1, 1);
    }
    for (uint8_t& tiles : away) tiles = kReach[tiles];
    return away;
}

// Whether a tile lies under the middle of a ceiling where that ends. Nothing there may shine through as it fades. The edge of a
// ceiling is different: past it the wall below is to be seen.
bool Builder::is_buried(int column, int row) const {
    if (!ends(column, row)) return false;
    for (int y = std::max(row - 1, 0); y < std::min(row + 2, height_); y++) {
        for (int x = std::max(column - 1, 0); x < std::min(column + 2, width_); x++) {
            if (!(cells_[cell(x, y)] & kCellRoof)) return false;
        }
    }
    return true;
}

// Whether a tile has the end of the rail beside a stair, which is drawn with the upper floor. It goes down with the stair, or the
// lower floor would show between it and the rest of the rail.
bool Builder::is_rail(int column, int row) const {
    if (relief_.depths.empty() || !(cells_[cell(column, row)] & kCellCover)) return false;
    const float x = static_cast<float>((column - kRim) * kTile), y = static_cast<float>((row - kRim) * kTile);
    return std::any_of(relief_.stairs.begin(), relief_.stairs.end(), [&](const Stairs& stairs) { return stairs.has(x, y); });
}

// A platform has no picture of its sides. They stretch the floor beside it, and read as walls once they are dark.
float Builder::light_on_side(const Heights& heights, int column, int row) const {
    if (cells_[cell(column, row)] & (kCellWall | kCellUnder)) return 1;
    const float *top = &heights[point(column, row)], *bottom = top + stride_;
    const float highest = std::max({top[0], top[1], bottom[0], bottom[1]}), lowest = std::min({top[0], top[1], bottom[0], bottom[1]});
    return highest - lowest > -kLowerFloor * 0.9f ? 0.6f : 1;
}

bool Builder::is_plain(const Heights& heights, const Looks& looks, int column, int row) const {
    const size_t at = point(column, row);
    const auto same = [&](size_t other) { return heights[other] == heights[at] && reach_[other] == reach_[at] && looks[other].plain(); };
    return same(at) && same(at + 1) && same(at + stride_) && same(at + stride_ + 1);
}

void Builder::add_quad(const Heights& heights, const Looks& looks, int left, int right, int row) {
    const float light = light_on_side(heights, left, row);
    // From the upper right corner around it: the two triangles meet between that and the lower left one. Where a quad is folded so
    // that both can be seen, the lower one lies in front.
    const int columns[] = {right, left, left, right}, rows[] = {row, row, row + 1, row + 1};
    for (int i = 0; i < 4; i++) {
        const size_t at = point(columns[i], rows[i]);
        const Look& look = looks[at];
        const uint32_t shade = static_cast<uint32_t>(std::lrint(look.shade * light)), side = static_cast<uint32_t>(std::lrint(255 * light));
        relief_.corners.push_back({relief_.x + static_cast<float>(columns[i] * kTile), relief_.y + static_cast<float>(rows[i] * kTile), heights[at],
                                   shade | static_cast<uint32_t>(reach_[at]) << 8 | side << 16 | static_cast<uint32_t>(look.open) << 24, look.x, look.y});
    }
}

void Builder::add_pass(Relief::Pass pass, const Heights& heights, const Looks& looks) {
    constexpr int kPartRows = 16;
    for (int from = 0; from < height_; from += kPartRows) {
        const int to = std::min(from + kPartRows, height_);
        const uint32_t first = static_cast<uint32_t>(relief_.corners.size() / 4);
        for (int row = from; row < to; row++) {
            for (int column = 0; column < width_; column++) {
                if (!shown_[cell(column, row)] || (pass != Relief::kBeyond && has_ended(column, row))) continue;
                int stop = column + 1;
                // Plain floor is joined into long strips.
                if (is_plain(heights, looks, column, row)) {
                    const uint8_t reached = reach_[point(column, row)];
                    while (stop < width_ && shown_[cell(stop, row)] && is_plain(heights, looks, stop, row) && reach_[point(stop, row)] == reached) stop++;
                }
                add_quad(heights, looks, column, stop, row);
                column = stop - 1;
            }
        }
        const uint32_t count = static_cast<uint32_t>(relief_.corners.size() / 4) - first;
        if (count == 0) continue;
        relief_.parts.push_back({pass, first, count, relief_.y + static_cast<float>(from * kTile), relief_.y + static_cast<float>(to * kTile)});
    }
}

}  // namespace

Relief build_relief(const uint8_t* cells, int width, int height, float x, float y, std::vector<Stairs> stairs) {
    Relief relief;
    relief.width = width;
    relief.height = height;
    relief.x = x;
    relief.y = y;
    relief.stairs = std::move(stairs);
    Builder(relief, cells).build();
    return relief;
}

float Relief::height_at(float at_x, float at_y, bool deep) const {
    const float left = x + kRim * kTile, top = y + kRim * kTile;
    for (const Stairs& one : stairs) deep = deep || one.has(at_x - left, at_y - top);
    if (deep && depths.empty()) return kLowerFloor;
    const float across = (at_x - x) / kTile, down = (at_y - y) / kTile;
    if (!(across >= 0 && down >= 0 && across < static_cast<float>(width) && down < static_cast<float>(height))) return deep ? kLowerFloor : 0;
    const float column = std::floor(across), row = std::floor(down);
    const float* above = (deep ? depths : heights).data() + static_cast<size_t>(row) * static_cast<size_t>(width + 1) + static_cast<size_t>(column);
    const float* below = above + width + 1;
    const float part = across - column;
    const float upper = above[0] + (above[1] - above[0]) * part, lower = below[0] + (below[1] - below[0]) * part;
    return upper + (lower - upper) * (down - row);
}

}  // namespace beyond
