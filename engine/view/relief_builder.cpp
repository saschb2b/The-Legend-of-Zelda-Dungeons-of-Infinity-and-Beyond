#include "view/relief_builder.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/slopes.h"
#include "view/wall_faces.h"

namespace beyond {

ReliefBuilder::ReliefBuilder(const CellGrid& given, std::vector<Stairs> stairs, bool meadow) : given_(given), closed_(given) {
    relief_.width = given.width;
    relief_.height = given.height;
    relief_.x = static_cast<float>(given.x);
    relief_.y = static_cast<float>(given.y);
    relief_.meadow = meadow;
    relief_.stairs = std::move(stairs);
}

bool ReliefBuilder::step() {
    constexpr Relief::Pass kPasses[] = {Relief::kUpperRim, Relief::kLower, Relief::kUpper, Relief::kBetween, Relief::kHigher, Relief::kRoof,
                                        Relief::kWays};
    constexpr int kFirst = 3, kLast = kFirst + static_cast<int>(std::size(kPasses));
    const int stage = stage_++;
    if (stage == 0) {
        look_around();
    } else if (stage == 1) {
        if (deep_ && relief_.indoors && !relief_.tall && !relief_.meadow) {
            relief_.below = std::make_unique<const Walls>(given_, relief_.stairs);
            open_ways();
        }
        if (!relief_.indoors) stage_ = kLast;
        add_slopes();
    } else if (stage == 2) {
        relief_.walls = std::make_unique<const Walls>(given_, closed_, relief_.tall, relief_.meadow, relief_.below.get());
    } else if (stage < kLast) {
        add_walls(kPasses[stage - kFirst]);
    }
    if (stage_ < kLast) return true;
    if (relief_.meadow) relief_.indoors = false;  // its walls are cliffs under the open sky
    return stage < kLast;
}

// --- What a room is --------------------------------------------------------------------------------------------------

// Whether no place on the upper floor is as large as a wall is thick. The frames of doors reach there too.
bool ReliefBuilder::is_only_lower() const {
    for (int row = 0; row + 3 <= given_.height; row++) {
        for (int column = 0; column + 3 <= given_.width; column++) {
            bool is_floor = true;
            for (int i = 0; i < 9 && is_floor; i++) {
                is_floor = (given_.cell(column + i % 3, row + i / 3) & (kCellCover | kCellWall | kCellInner)) == (kCellCover | kCellInner);
            }
            if (is_floor) return false;
        }
    }
    return true;
}

// Whether there are only walls around a tile.
bool ReliefBuilder::is_buried(int column, int row) const {
    for (int y = std::max(row - 2, 0); y <= std::min(row + 2, given_.height - 1); y++) {
        for (int x = std::max(column - 2, 0); x <= std::min(column + 2, given_.width - 1); x++) {
            if ((given_.cell(x, y) & (kCellWall | kCellInner)) == kCellInner) return false;
        }
    }
    return true;
}

// Whether a tile without a wall lies in a gap between walls that is no wider than a doorway.
bool ReliefBuilder::is_doorway(int column, int row, bool across) const {
    constexpr int kWidest = 6;
    // So many tiles are open from this one on, itself included. The last tile of the rim does not count.
    const auto count = [&](int way, int most) {
        int open = 0;
        while (open <= kWidest && open < most &&
               !(given_.cell(across ? column + way * open : column, across ? row : row + way * open) & kCellWall)) open++;
        return open;
    };
    const int at = across ? column : row, last = (across ? given_.width : given_.height) - 1;
    return count(-1, at) + count(1, last - at) - 1 <= kWidest;
}

// A doorway is painted on the wall around it, so it rises with that wall.
void ReliefBuilder::close_doorways() {
    for (int row = 0; row < given_.height; row++) {
        for (int column = 0; column < given_.width; column++) {
            if (given_.cell(column, row) & kCellWall) continue;
            const bool ends = row < band_ || row >= given_.height - band_, sides = column < band_ || column >= given_.width - band_;
            if ((ends && is_doorway(column, row, true)) ||
                (sides && is_doorway(column, row, false))) closed_.cell(column, row) |= kCellWall;
        }
    }
}

// A way out below the upper floor goes on under its wall. East and west there is a top over it outside as over the others. In the north
// it is hidden behind that wall, and south of the lower floor its own wall has it.
void ReliefBuilder::open_ways() {
    for (int row = 0; row < given_.height; row++) {
        for (int column = 0; column < given_.width; column++) {
            if ((given_.cell(column, row) & (kCellWay | kCellWall | kCellCover)) != kCellWay) continue;
            const int west = column, east = given_.width - 1 - column, side = std::min(west, east);
            if (std::min(row, given_.height - 1 - row) < side) continue;
            for (int far = 1; far <= std::min(5, side); far++) {
                uint16_t& cell = given_.cell(column + (west <= east ? -far : far), row);
                if (!(cell & kCellWall)) continue;
                cell |= kCellWay;
                break;
            }
        }
    }
}

void ReliefBuilder::look_around() {
    relief_.sky = true;
    for (int column = 0; column < given_.width; column++) {
        if (given_.height > kRim && (given_.cell(column, kRim) & kCellWall)) relief_.sky = false;
    }
    for (size_t i = 0; i < given_.cells.size(); i++) {
        deep_ = deep_ || !(given_.cells[i] & kCellCover);
        if (relief_.indoors || !(given_.cells[i] & kCellRoof)) continue;
        relief_.indoors = true;
        if (!given_.matters.empty()) roof_ = given_.matters[given_.cells.size() * CellGrid::kTops + i];
    }
    relief_.tall = deep_ && relief_.indoors && is_only_lower();
    band_ = kRim + (relief_.tall ? 8 : 5);
    for (size_t i = 0; i < given_.cells.size() && relief_.tall; i++) {
        if (given_.cells[i] & (kCellUnder | kCellCover)) given_.cells[i] |= kCellWall, closed_.cells[i] |= kCellWall;
    }
    if (relief_.indoors) close_doorways();
}

// --- Its faces -------------------------------------------------------------------------------------------------------

void ReliefBuilder::add_slopes() {
    Slopes slopes(relief_, closed_);
    if (deep_ && !relief_.tall && !relief_.below) {
        slopes.add_lower(mark([&](int column, int row) { return (closed_.cell(column, row) & kCellInner) &&
                                                        !(relief_.indoors && is_buried(column, row)); }));
    }
    if (!relief_.indoors) slopes.add_upper();
    const std::vector<Corner> plain = std::move(relief_.corners);
    relief_.corners = {};
    for (Relief::Part& part : relief_.parts) {
        const uint32_t from = part.first, first = static_cast<uint32_t>(relief_.corners.size() / 4);
        for (uint32_t quad = from; quad < from + part.count; quad++) add_quad(&plain[quad * 4], storey_of(part.pass));
        part.first = first;
        part.count = static_cast<uint32_t>(relief_.corners.size() / 4) - first;
    }
}

void ReliefBuilder::add_walls(Relief::Pass pass) {
    const Walls& walls = *relief_.walls;
    // Past the cliffs of a meadow another room begins.
    const auto is_past = [&](int column, int row) { return relief_.meadow &&
                                                   (given_.cell(column, row) & (kCellInner | kCellBed)) == kCellBed; };
    const auto is_way = [&](int column, int row) { return walls.tile(column, row).way == Walls::kOutside; };
    const auto is_inner = [&](int column, int row) { return (closed_.cell(column, row) & kCellInner) != 0; };
    const auto over = [&](uint16_t bit) { return mark([&](int column, int row) { return is_inner(column, row) &&
                                                                                (given_.cell(column, row) & bit); }); };
    switch (pass) {
        case Relief::kUpperRim:
            if (relief_.tall) break;
            add_pass(pass, mark([&](int column, int row) {
                return !is_inner(column, row) && !is_way(column, row) && (closed_.cell(column, row) & (kCellWall | kCellCover)) &&
                    !is_past(column, row);
            }), {});
            break;
        case Relief::kLower:
            if (relief_.tall || relief_.below) add_pass(pass, mark(is_inner), {});
            break;
        case Relief::kBetween:
            if (relief_.tall) add_pass(pass, mark(is_inner), {});
            break;
        case Relief::kRoof:
            add_pass(pass, mark([&](int column, int row) { return column >= kRim && column < given_.width - kRim && !is_past(column, row);
                                                          }), over(kCellAbove));
            break;
        case Relief::kWays: add_pass(pass, mark(is_way), {}); break;
        default: add_pass(pass, mark(is_inner), over(kCellHigher)); break;
    }
}

void ReliefBuilder::add_pass(Relief::Pass pass, const Tiles& only, const Tiles& over) {
    constexpr int kPartRows = 16;
    std::vector<Corner> under, level, steep;
    WallFaces own(*relief_.walls, under, level, steep);
    const auto add_below = [&](int row, WallFaces::Part part, std::vector<Corner>& to) {
        if (relief_.below) WallFaces(*relief_.below, to, level, to).add_row(row, part, only);
    };
    struct Rows { size_t under, level, steep; };
    std::vector<Rows> ends;
    for (int row = 0; row < given_.height; row++) {
        switch (pass) {
            case Relief::kLowerRim: break;
            case Relief::kLower:
                if (relief_.below) add_below(row, WallFaces::kLowerPart, steep);
                else own.add_row(row, WallFaces::kLowerPart, only);
                break;
            case Relief::kUpperRim: own.add_row(row, WallFaces::kPlain, only); break;
            case Relief::kUpper:
                // The frames of doors below come with the pictures of the upper floor.
                add_below(row, WallFaces::kBetween, under);
                own.add_row(row, WallFaces::kPlain, only);
                break;
            case Relief::kBetween: own.add_row(row, WallFaces::kBetween, only); break;
            case Relief::kHigher: own.add_row(row, WallFaces::kOver, over); break;
            case Relief::kRoof:
                own.add_row(row, WallFaces::kOver, over);
                add_below(row, WallFaces::kTops, steep);
                own.add_row(row, WallFaces::kTops, only);
                break;
            case Relief::kWays: own.add_row(row, WallFaces::kWays, only); break;
        }
        if ((row + 1) % kPartRows == 0 || row + 1 == given_.height) ends.push_back({under.size(), level.size(), steep.size()});
    }
    const auto add_layer = [&](Relief::Layer layer, const std::vector<Corner>& corners, size_t Rows::*end) {
        size_t corner = 0;
        for (size_t i = 0; i < ends.size(); i++) {
            const uint32_t first = static_cast<uint32_t>(relief_.corners.size() / 4);
            for (; corner < ends[i].*end; corner += 4) add_quad(&corners[corner], storey_of(pass));
            const uint32_t count = static_cast<uint32_t>(relief_.corners.size() / 4) - first;
            if (count == 0) continue;
            const float top = relief_.y + static_cast<float>(i) * kPartRows * kTile;
            const float bottom = std::min(top + kPartRows * kTile, relief_.y + static_cast<float>(given_.height * kTile));
            relief_.parts.push_back({pass, layer, first, count, top, bottom});
        }
    };
    add_layer(Relief::kUnder, under, &Rows::under);
    add_layer(Relief::kLevel, level, &Rows::level);
    add_layer(Relief::kSteep, steep, &Rows::steep);
}

// --- What they are made of -------------------------------------------------------------------------------------------

// Whose pictures a pass shows.
CellGrid::Storey ReliefBuilder::storey_of(Relief::Pass pass) {
    return pass <= Relief::kLower ? CellGrid::kLower : pass <= Relief::kBetween ? CellGrid::kUpper : CellGrid::kTops;
}

uint8_t ReliefBuilder::matter_at(CellGrid::Storey storey, double x, double y) const {
    const int column = std::clamp(static_cast<int>((x - given_.x) / kTile), 0, given_.width - 1);
    const int row = std::clamp(static_cast<int>((y - given_.y) / kTile), 0, given_.height - 1);
    return given_.matters[given_.cells.size() * storey + given_.at(column, row)];
}

// The picture of a face says what it is made of. Floors, which are as long as a row, are cut where that changes.
void ReliefBuilder::add_quad(const Corner* quad, CellGrid::Storey storey) {
    const auto add = [&](const Corner& corner, uint8_t matter) {
        relief_.corners.push_back(corner);
        relief_.corners.back().v += static_cast<float>(matter) * Relief::kMatter;
    };
    const auto [left, right] = std::minmax({quad[0].u, quad[1].u, quad[2].u, quad[3].u});
    const double middle = (quad[0].v + quad[1].v + quad[2].v + quad[3].v) / 4.0;
    if (given_.matters.empty() || left >= WallFaces::kRoof) {
        for (int i = 0; i < 4; i++) add(quad[i], roof_);
        return;
    }
    if (right - left <= kTile + 1) {
        const uint8_t matter = matter_at(storey, (left + right) / 2.0, middle);
        for (int i = 0; i < 4; i++) add(quad[i], matter);
        return;
    }
    // Its corners are the upper right one, the upper left, the lower left and the lower right.
    const auto between = [&](const Corner& from, const Corner& to, float u) {
        const float part = (u - from.u) / (to.u - from.u);
        Corner corner = part < 0.5f ? from : to;
        corner.x = from.x + (to.x - from.x) * part;
        corner.y = from.y + (to.y - from.y) * part;
        corner.z = from.z + (to.z - from.z) * part;
        corner.u = u;
        corner.v = from.v + (to.v - from.v) * part;
        return corner;
    };
    for (float from = left; from < right;) {
        const uint8_t matter = matter_at(storey, from + 0.5, middle);
        float to = from;
        while (to < right && matter_at(storey, to + 0.5, middle) == matter) to = std::min((std::floor(to / kTile) + 1) * kTile, right);
        add(between(quad[1], quad[0], to), matter);
        add(between(quad[1], quad[0], from), matter);
        add(between(quad[2], quad[3], from), matter);
        add(between(quad[2], quad[3], to), matter);
        from = to;
    }
}

}  // namespace beyond
