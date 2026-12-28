#include "view/walls.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/wall_styles.h"

namespace beyond {

namespace {
constexpr int kTallDepth = 6;    // tiles in the picture of a wall in a room that has only the lower floor
// So many tiles a way east or west goes on past the room, as long as there is no other: as far as the game's picture shows, or as the model goes
constexpr int kMoreWay = 3, kFurtherWay = kRim;
constexpr uint8_t kFar = 9;      // tiles, for whatever is further away than counts

// Turns zeros among `far` into distances: the longer one of both ways to the nearest zero.
void spread(std::vector<uint8_t>& far, int columns, int rows) {
    const auto at = [&](int column, int row) -> uint8_t& { return far[static_cast<size_t>(row * columns + column)]; };
    // One sweep there and one back, each with the four of the eight neighbours that it has seen already.
    const auto closer = [&](int column, int row, int side, int down) {
        int least = at(column, row);
        const auto beside = [&](int x, int y) {
            if (x >= 0 && y >= 0 && x < columns && y < rows) least = std::min(least, at(x, y) + 1);
        };
        beside(column + side, row);
        for (int across = -1; across <= 1; across++) beside(column + across, row + down);
        at(column, row) = static_cast<uint8_t>(least);
    };
    for (int row = 0; row < rows; row++) {
        for (int column = 0; column < columns; column++) closer(column, row, -1, -1);
    }
    for (int row = rows - 1; row >= 0; row--) {
        for (int column = columns - 1; column >= 0; column--) closer(column, row, 1, 1);
    }
}
// South of the lower floor its own low wall takes the place of the upper one, unless that goes on over it.
bool is_behind_low(const Walls* below, int column, int row) {
    return below && row > 0 && below->kind(column, row - 1) == Walls::kLow && !below->goes_under(column, row - 1);
}

}  // namespace

const Walls::Tile Walls::kOutsideTile{};

Walls::Walls(const CellGrid& given, int depth, double lean)
    : width_(given.width), height_(given.height), x_(given.x), y_(given.y), lean_(lean), depth_(depth), tiles_(given.cells.size()),
      points_(static_cast<size_t>((given.width + 1) * (given.height + 1))) {
    for (size_t i = 0; i < tiles_.size(); i++) {
        tiles_[i].inner = (given.cells[i] & kCellInner) != 0;
        tiles_[i].ragged = (given.cells[i] & kCellRagged) != 0;
        tiles_[i].dusk = (given.cells[i] & kCellDusk) != 0;
        tiles_[i].kind = kOpen;
    }
}

Walls::Walls(const CellGrid& given, const CellGrid& closed, bool tall, bool solid, const Walls* below)
    : Walls(given, tall ? kTallDepth : kDeep, 1) {
    below_ = below;
    cliff_ = solid;
    if (around_ && !solid) lean_ = kUpright / kTile;
    base_ = tall ? static_cast<double>(kLowerFloor) : 0;
    high_ = kWallHeight - base_;
    band_ = kRim + 2 + depth_;
    mark_blocks(closed, kCellWall, kCellWall, [this](size_t tile) { tiles_[tile].firm = true; });
    find_low();
    find_empty(given, closed, solid);
    measure();
}

Walls::Walls(const CellGrid& given, const std::vector<Stairs>& stairs) : Walls(given, kDeep, kLean / kTile) {
    storey_ = true;
    base_ = kLowerFloor;
    high_ = -base_;
    band_ = kRim + 2 + kTallDepth;
    // Small pieces of the upper layers belong to doors and stairs.
    std::vector<uint8_t> large(tiles_.size());
    mark_blocks(given, kCellCover | kCellWall, kCellCover, [&](size_t tile) { large[tile] = 1; });
    mark_blocks(given, kCellWall, kCellWall, [this](size_t tile) { tiles_[tile].above = true; });
    for (const Stairs& one : stairs) {
        const int left = kRim + one.x / kTile, top = kRim + one.y / kTile;
        for (int i = 0; i < one.height / kTile * 4; i++) {
            if (left >= 0 && top >= 0 && left + 4 <= width_ && top + i / 4 < height_) tile_of(left + i % 4, top + i / 4).steps = true;
        }
    }
    CellGrid solid = given;
    for (size_t i = 0; i < tiles_.size(); i++) {
        Tile& tile = tiles_[i];
        // The rock around lava lies below this floor, and over both there is none.
        const bool deep = given.has_pit(static_cast<int>(i) % width_, static_cast<int>(i) / width_);
        const unsigned cell = deep ? given.cells[i] & ~unsigned{kCellBed | kCellUnder} : given.cells[i];
        const bool big = large[i] && !tile.steps;
        // The tiles in the opening of a door count as its wall's, but there is a way through.
        const bool way = (cell & (kCellWay | kCellWall | kCellCover)) == kCellWay;
        const bool full = !way && !tile.steps && (cell & (kCellWall | kCellCover | kCellUnder));
        tile.ledge = full && !tile.above && !big;
        tile.painted = (cell & kCellUnder) && !tile.above;
        tile.pit = !full && !tile.steps && !(cell & kCellBed);
        if (big && (cell & (kCellBed | kCellUnder)) == kCellBed) tile.beneath = kUnseen;
        solid.cells[i] = full ? kCellWall : static_cast<uint16_t>(cell & kCellWay);
    }
    open_shafts(solid);
    show_beneath(solid);
    CellGrid closed = solid;
    close_doors(closed, solid);
    for (size_t i = 0; i < tiles_.size(); i++) {
        if (closed.cells[i] & ~solid.cells[i] & kCellWall) tiles_[i].ledge = tiles_[i].painted = true;
    }
    mark_blocks(closed, kCellWall, kCellWall, [this](size_t tile) { tiles_[tile].firm = true; });
    find_low();
    find_empty(solid, closed, false);
    if (has_lumps(given.wall_kind) && !around_) slope_down();
    measure();
}

// --- What becomes of every tile --------------------------------------------------------------------------------------

// Only what is three tiles wide in both directions rises. Calls `mark` for all tiles of such blocks, for some more than once.
template <typename Mark>
void Walls::mark_blocks(const CellGrid& grid, uint16_t mask, uint16_t value, Mark&& mark) {
    // So many tiles like that lie in a line, up to this one.
    std::vector<uint8_t> across(static_cast<size_t>(grid.width)), down(static_cast<size_t>(grid.width));
    for (int row = 0; row < grid.height; row++) {
        for (int column = 0; column < grid.width; column++) {
            const size_t at = static_cast<size_t>(column);
            const bool fits = (grid.cell(column, row) & mask) == value;
            across[at] = fits ? static_cast<uint8_t>(column > 0 ? std::min(across[at - 1] + 1, 3) : 1) : 0;
            down[at] = across[at] == 3 ? static_cast<uint8_t>(std::min(down[at] + 1, 3)) : 0;
            if (down[at] < 3) continue;
            for (int i = 0; i < 9; i++) mark(grid.at(column - i % 3, row - i / 3));
        }
    }
}

template <typename Each>
void Walls::each_beside(size_t tile, Each&& each) const {
    const size_t line = static_cast<size_t>(width_), column = tile % line;
    if (column > 0) each(tile - 1);
    if (column + 1 < line) each(tile + 1);
    if (tile >= line) each(tile - line);
    if (tile + line < tiles_.size()) each(tile + line);
}

// The game paints the sides of a pit around it, like walls that lie flat. Upright they stand below the edge of the floor or the wall behind
// them, and all that they have covered is open.
void Walls::open_shafts(CellGrid& solid) {
    const auto is_wall = [&](size_t tile) { return (solid.cells[tile] & kCellWall) != 0; };
    std::vector<size_t> found;
    std::vector<uint8_t> seen(tiles_.size());
    for (size_t i = 0; i < tiles_.size(); i++) {
        if (seen[i] || is_wall(i) || !tiles_[i].pit) continue;
        found.assign(1, i);
        seen[i] = 1;
        bool only_pit = true;
        for (size_t at = 0; at < found.size(); at++) {
            only_pit = only_pit && tiles_[found[at]].pit;
            each_beside(found[at], [&](size_t tile) {
                if (seen[tile] || is_wall(tile)) return;
                seen[tile] = 1;
                found.push_back(tile);
            });
        }
        for (const size_t tile : found) tiles_[tile].shaft = only_pit;
    }
    found.clear();
    for (int row = 0; row < height_; row++) {
        for (int column = 0; column < width_; column++) {
            if (!tile(column, row).ledge) continue;
            bool shaft = false, floor = false;
            for (int y = std::max(row - kDeep, 0); y <= std::min(row + kDeep, height_ - 1); y++) {
                for (int x = std::max(column - kDeep, 0); x <= std::min(column + kDeep, width_ - 1); x++) {
                    if (!is_wall(index(x, y))) (tile(x, y).shaft ? shaft : floor) = true;
                }
            }
            if (shaft && !floor) found.push_back(index(column, row));
        }
    }
    for (const size_t i : found) {
        tiles_[i].ledge = tiles_[i].painted = false;
        tiles_[i].pit = tiles_[i].shaft = true;
        solid.cells[i] = 0;
    }
    // A floor has a ragged edge where it is broken.
    found.clear();
    for (size_t i = 0; i < tiles_.size(); i++) {
        if (tiles_[i].shaft && tiles_[i].ragged) tiles_[i].hole = true, found.push_back(i);
    }
    for (size_t at = 0; at < found.size(); at++) {
        each_beside(found[at], [&](size_t tile) {
            if (!tiles_[tile].shaft || tiles_[tile].hole) return;
            tiles_[tile].hole = true;
            found.push_back(tile);
        });
    }
}

bool Walls::goes_under(int column, int row) const {
    while (kind(column - 1, row) == kLow) column--;
    for (; kind(column, row) == kLow; column++) {
        int y = row;
        while (kind(column, y - 1) == kLow) y--;
        for (; kind(column, y) == kLow; y++) {
            if (tile(column, y).door) return false;
        }
        if (!tile(column, y).above) return false;
    }
    return true;
}

// Looks at every piece of wall from north to south.
void Walls::find_low() {
    const auto has_floor_aside = [&](int column, int row) {
        for (int x = std::max(column - kReach, 0); x <= std::min(column + kReach, width_ - 1); x++) {
            if (!tile(x, row).firm) return true;
        }
        return false;
    };
    for (int column = 0; column < width_; column++) {
        for (int row = 0; row < height_;) {
            if (!tile(column, row).firm) {
                row++;
                continue;
            }
            int end = row;
            while (end < height_ && tile(column, end).firm) end++;
            const int thick = end - row;
            // Where the next floor is near, its own wall needs the last rows.
            const int own = end == height_ ? 0 : thick < 2 * kDeep ? kDeep - 1 : kReach;
            int low = row == 0 || around_ ? 0 : std::min(thick - own, kLowRows);
            if (storey_ && row > 0 && !around_) {
                // The edge of the upper floor hides what is right behind it. There is room for that before it.
                int wall = 0;
                while (row + wall < end && tile(column, row + wall).ledge) wall++;
                if (row + wall < end && !tile(column, row + wall).above) low = std::max(wall - 1, 0);
            }
            // Nobody sees the side of a pit that looks to the north.
            if (row > 0 && tile(column, row - 1).shaft) low = 0;
            const bool taken = !around_ && is_behind_low(below_, column, row);
            int high = taken && thick < 2 * kDeep ? end : row + low;
            // A wall at the side of a floor begins right behind that low wall.
            while (taken && high > row && high < end && below_->kind(column, high - 1) != kLow && has_floor_aside(column, high - 1)) high--;
            for (int y = row; y < end; y++) {
                Tile& here = tile_of(column, y);
                here.kind = y >= high ? kHigh : taken ? kEmpty : kLow;
                here.depth = static_cast<uint8_t>(here.kind == kLow ? y - row + 1 : 0);
                here.height = static_cast<uint8_t>(row > 0 && thick < 2 * kDeep && !storey_ && !around_ ? kTile * low + 10 : static_cast<int>(high_));
            }
            row = end;
        }
    }
}

void Walls::find_empty(const CellGrid& given, const CellGrid& closed, bool solid) {
    if (!solid && !around_) empty_masses();
    open_ways(given, closed);
    close_gaps();
    if (!solid && !storey_) close_holes();
    if (wall_style(given.wall_kind, storey_ ? WallPart::kLower : WallPart::kUpper).count > 0) raise_masses();
    for (Tile& tile : tiles_) {
        if (tile.way == kWayEnds) tile.kind = kBeyond;
    }
}

// A wall and its top are kept around every floor. Behind them there is nothing.
void Walls::empty_masses() {
    std::vector<uint8_t> beside(tiles_.size());  // whether there is a floor that near in the same row
    for (int row = 0; row < height_; row++) {
        for (int column = 0; column < width_; column++) {
            if (tile(column, row).firm) continue;
            for (int x = std::max(column - kReach, 0); x <= std::min(column + kReach, width_ - 1); x++) beside[index(x, row)] = 1;
        }
    }
    for (int row = 0; row < height_; row++) {
        for (int column = 0; column < width_; column++) {
            if (tile(column, row).kind != kHigh) continue;
            bool kept = false;
            for (int y = std::max(row - kLowRows, 0); y <= std::min(row + kReach, height_ - 1) && !kept;
                 y++) kept = beside[index(column, y)] != 0;
            if (!kept) tile_of(column, row).kind = kEmpty;
        }
    }
}

// What stands between floors is as high from its northern edge on, where a low wall would show nothing but its level row. A wall that only
// turns there ends beside it and stays as it is.
void Walls::raise_masses() {
    const auto ends_beside = [&](int column, int row) { return kind(column, row) == kHigh && kind(column, row + 1) != kHigh; };
    // Such an edge goes on in what lies beside it. It would have a step in its middle if that row stayed low before the rest of the wall.
    const auto goes_on = [&](int column, int row) { return kind(column, row) == kHigh && kind(column, row + 1) == kHigh && kind(column, row - 1) == kLow; };
    for (int row = 0; row + 1 < height_; row++) {
        for (int column = 0; column < width_; column++) {
            int last = column;
            while (kind(last, row) == kLow && tile(last, row).depth == kLowRows) last++;
            bool stands = last > column && !ends_beside(column - 1, row) && !ends_beside(last, row);
            for (int x = column; x < last; x++) stands = stands && kind(x, row + 1) == kHigh;
            int from = stands ? last : column, to = last;  // between these two it stays low
            while (goes_on(column - 1, row) && from < last && kind(from, row + 1) == kHigh) from++;
            while (goes_on(last, row) && to > from && kind(to - 1, row + 1) == kHigh) to--;
            for (int x = column; x < last; x++) {
                if (x >= from && x < to) continue;
                Tile& here = tile_of(x, row);
                here.kind = kHigh;
                here.depth = 0;
            }
            // Beside the high part its outer side begins. The low one leaves room for that, or it would stick out in it.
            if (from > column && from < to) tile_of(from, row).kind = kEmpty;
            if (to < last && to > from) tile_of(to - 1, row).kind = kEmpty;
            column = std::max(column, last);
        }
    }
}

// The way out of a room leads through its wall to the next room.
void Walls::open_ways(const CellGrid& given, const CellGrid& closed) {
    for (int row = 0; row < height_; row++) {
        for (int column = 0; column < width_; column++) {
            if ((given.cell(column, row) & (kCellWall | kCellWay)) == kCellWall || !(closed.cell(column, row) & kCellWall)) continue;
            const bool sunk = below_ && (given.cell(column, row) & kCellWall);
            tile_of(column, row).door = true;
            tile_of(column, row).deep_door = sunk;
            const int across = column < band_ ? -1 : column >= width_ - band_ ? 1 : 0,
                down = row < band_ ? -1 : row >= height_ - band_ ? 1 : 0;
            if ((across != 0) == (down != 0)) continue;
            // The storey above covers the others.
            if (storey_ && down <= 0) continue;
            // Rooms touch, and the other half belongs to the other one.
            for (int x = column, y = row, more = !across ? 0 : given.is_seen_beside ? kFurtherWay : kMoreWay; more >= 0; x += across, y += down) {
                const bool inner = tile(x, y).inner, ends = !inner && more == 0;
                if (!inner) more--;
                for (int side = -1; side <= 1; side++) {
                    const int beside_x = x + (down ? side : 0), beside_y = y + (across ? side : 0);
                    if (!has(beside_x, beside_y) || kind(beside_x, beside_y) != kEmpty) continue;
                    Tile& over = tile_of(beside_x, beside_y);
                    over.way = ends ? kWayEnds : inner ? kInside : kOutside;
                    if (ends) continue;
                    // Seen from the south, a high one would hide the door at its other end.
                    over.kind = down ? kLow : kHigh;
                    over.depth = down ? kLowRows : 0;
                    over.sunk = sunk;
                }
            }
        }
    }
}

// Small gaps between two tops are closed.
void Walls::close_gaps() {
    for (const bool down : {false, true}) {
        const int lines = down ? width_ : height_, length = down ? height_ : width_;
        for (int line = 0; line < lines; line++) {
            const auto at = [&](int i) -> Tile& { return down ? tile_of(line, i) : tile_of(i, line); };
            int from = -1;
            for (int i = 0; i < length; i++) {
                if (at(i).kind == kEmpty) {
                    if (from < 0) from = i;
                    continue;
                }
                if (from > 0 && i - from <= kReach && !(down && is_behind_low(below_, line, from))) {
                    // Between two ways to the south there is no more than on them.
                    const Tile &before = at(from - 1), &after = at(i);
                    const bool low = after.way && after.kind == kLow && before.way && before.kind == kLow;
                    for (int gap = from; gap < i; gap++) {
                        at(gap).kind = low ? kLow : kHigh;
                        if (!low) continue;
                        at(gap).depth = kLowRows;
                        at(gap).way = after.way;
                    }
                }
                from = -1;
            }
        }
    }
}

// The dark begins outside of the room. What is empty in the middle of a wall that is thick all around it would be a pit in there, so it is
// closed. But where the lower floor or its walls are, the storey below has the place.
void Walls::close_holes() {
    std::vector<uint8_t> seen(tiles_.size());
    std::vector<size_t> hole;
    for (size_t i = 0; i < tiles_.size(); i++) {
        if (seen[i] || tiles_[i].kind != kEmpty) continue;
        hole.assign(1, i);
        seen[i] = 1;
        bool closed = true;
        for (size_t at = 0; at < hole.size(); at++) {
            const int column = static_cast<int>(hole[at]) % width_, row = static_cast<int>(hole[at]) / width_;
            closed = closed && column > 0 && row > 0 && column + 1 < width_ && row + 1 < height_ && !(below_ && below_->lies(column, row));
            each_beside(hole[at], [&](size_t tile) {
                if (seen[tile] || tiles_[tile].kind != kEmpty) return;
                seen[tile] = 1;
                hole.push_back(tile);
            });
        }
        for (const size_t tile : hole) {
            if (closed) tiles_[tile].kind = kHigh;
        }
    }
}

// Three tiles of the floor below the upper one may be seen, if they lead there from the open, but never south of it.
void Walls::show_beneath(CellGrid& solid) {
    std::vector<size_t> found;
    const size_t line = static_cast<size_t>(width_);
    for (int turn = 0; turn < kReach; turn++) {
        found.clear();
        for (size_t i = line + 1; i + line + 1 < tiles_.size(); i++) {
            if (tiles_[i].beneath != kUnseen) continue;
            for (const size_t beside : {i - 1, i + 1, i + line}) {
                const Tile& there = tiles_[beside];
                if (there.beneath != kSeen && ((solid.cells[beside] & kCellWall) || there.steps || there.pit)) continue;
                found.push_back(i);
                break;
            }
        }
        for (const size_t i : found) {
            tiles_[i].beneath = kSeen;
            solid.cells[i] = 0;
        }
    }
}

// The ways out through these walls are two tiles wide, and behind them is that of the upper floor.
void Walls::close_doors(CellGrid& closed, const CellGrid& solid) const {
    constexpr int kWide = 2;
    const auto is_wall = [&](int column, int row) { return (solid.cell(column, row) & kCellWall) != 0; };
    // How many tiles in a line are floor, from this one on.
    const auto run = [&](int column, int row, int across, int down) {
        int length = 0;
        while (length <= kWide && !is_wall(column + length * across, row + length * down)) length++;
        return length;
    };
    for (int row = kWide + 1; row < height_ - kWide - 1; row++) {
        for (int column = kWide + 1; column < width_ - kWide - 1; column++) {
            if (is_wall(column, row) || tile(column, row).steps) continue;
            for (const int down : {0, 1}) {
                const int across = 1 - down;
                if (run(column, row, across, down) + run(column, row, -across, -down) - 1 > kWide) continue;
                for (const int side : {-1, 1}) {
                    for (int far = 1; far <= kWide + 1; far++) {
                        const int x = column + side * far * down, y = row + side * far * across;
                        const Tile& there = tile(x, y);
                        if (!there.ledge && !there.above && is_wall(x, y)) break;
                        if (there.above) closed.cell(column, row) |= kCellWall;
                    }
                }
            }
        }
    }
}

// --- What the points between them know -------------------------------------------------------------------------------

void Walls::measure() {
    measure_far();
    measure_light();
}

void Walls::measure_far() {
    constexpr int kNearest = 5, kOutermost = 3;
    const int columns = width_ + 1, rows = height_ + 1;
    std::vector<uint8_t> near(points_.size(), kFar), out(points_.size(), kFar);
    const auto clear = [&](std::vector<uint8_t>& far, int column, int row) {
        for (int i = 0; i < 4; i++) far[static_cast<size_t>((row + i / 2) * columns + column + i % 2)] = 0;
    };
    for (int row = 0; row < height_; row++) {
        for (int column = 0; column < width_; column++) {
            if (!tile(column, row).firm) clear(near, column, row);
            // A dark room beside a cliff begins right where this one ends.
            const bool past = tile(column, row).dusk && !tile(column, row).inner;
            if (kind(column, row) == kEmpty || kind(column, row) == kBeyond || past) clear(out, column, row);
        }
    }
    for (int row = 0; row < rows; row++) {
        for (int column = 0; column < columns; column++) {
            if (row == 0 || column == 0 || row == height_ || column == width_) out[static_cast<size_t>(row * columns + column)] = 0;
        }
    }
    spread(near, columns, rows);
    spread(out, columns, rows);
    for (size_t i = 0; i < points_.size(); i++) {
        points_[i].near = near[i] < kNearest ? near[i] : kFar;
        points_[i].out = out[i] < kOutermost ? out[i] : kFar;
    }
    // Both halves of the way to another room are lit alike, up to where they meet.
    for (int row = 0; row < height_; row++) {
        for (int column = 0; column < width_; column++) {
            if (!tile(column, row).way) continue;
            for (int i = 0; i < 4; i++) points_[static_cast<size_t>((row + i / 2) * columns + column + i % 2)].out = 1;
        }
    }
}

// The floor gets less light the more walls stand around it, looking in eight directions.
void Walls::measure_light() {
    constexpr int kSteps = 5;
    constexpr int kAcross[] = {1, 1, 0, -1, -1, -1, 0, 1}, kDown[] = {0, 1, 1, 1, 0, -1, -1, -1};
    std::vector<double> closed(points_.size());
    std::vector<uint8_t> open(tiles_.size());  // so many tiles are open from this one on
    for (int way = 0; way < 8; way++) {
        const int across = kAcross[way], down = kDown[way];
        const bool back = down > 0 || (down == 0 && across > 0);
        for (size_t i = 0; i < tiles_.size(); i++) {
            const size_t at = back ? tiles_.size() - 1 - i : i;
            const int column = static_cast<int>(at) % width_ + across, row = static_cast<int>(at) / width_ + down;
            const int next = has(column, row) ? open[index(column, row)] : 0;
            open[at] = static_cast<uint8_t>(tiles_[at].kind == kOpen ? std::min(next + 1, kSteps) : 0);
        }
        // What a wall takes away, high or low, so many tiles from here.
        double takes[2][kSteps];
        for (int step = 0; step < kSteps; step++) {
            const double far = (step + 0.8) * kTile * (way & 1 ? 1.414 : 1);
            for (const bool low : {false, true}) {
                const double rise = (low ? kLowRise : storey_ ? high_ : static_cast<double>(kWallHeight)) / far;
                takes[low][step] = rise / std::sqrt(1 + rise * rise) / 8;
            }
        }
        for (int row = 0; row <= height_; row++) {
            for (int column = 0; column <= width_; column++) {
                const int x = column - (across < 0), y = row - (down < 0);
                const int step = has(x, y) ? open[index(x, y)] : 0;
                if (step < kSteps) closed[static_cast<size_t>(row * (width_ + 1) + column)] += takes[kind(x + across * step, y + down *
                                                                                                          step) == kLow][step];
            }
        }
    }
    for (int row = 0; row <= height_; row++) {
        for (int column = 0; column <= width_; column++) {
            const size_t at = static_cast<size_t>(row * (width_ + 1) + column);
            // Little light comes in below the upper floor.
            int hidden = 0;
            for (int i = 0; i < 4 && storey_; i++) hidden += tile(column - i % 2, row - i / 2).beneath != kNotBeneath;
            points_[at].open = static_cast<float>(std::clamp(1 - closed[at] * 0.95, 0.35, 1.0) * (1 - 0.19 * hidden));
        }
    }
}

// --- Questions -------------------------------------------------------------------------------------------------------

double Walls::part_of(double depth) const {
    // In a tall room the lower half has doors, which need their height.
    const double half = depth_ > kDeep ? kWallHeight / high_ : 1;
    return depth <= kDeep ? half * depth / kDeep : half + (1 - half) * (depth - kDeep) / (depth_ - kDeep);
}

bool Walls::find_floor(double x, double y, Offset& way) const {
    constexpr int kMost = 9;
    const double across = (x - x_) / kTile, down = (y - y_) / kTile;
    const int column = static_cast<int>(std::floor(across)), row = static_cast<int>(std::floor(down));
    const Tile& here = tile(column, row);
    if (!here.firm || here.door || here.beneath) return false;
    const auto beside = [](int tile, double at) { return tile > at ? tile - at : tile + 1 < at ? tile + 1 - at : 0; };
    // None is further away than the first one straight ahead or beside it, and most places are close to one. So hardly ever all of these are asked.
    const auto is_floor = [&](int a, int b) { return has(a, b) && !tile(a, b).firm; };
    int most = 1;
    while (most < kMost && !is_floor(column - most, row) && !is_floor(column + most, row) && !is_floor(column, row - most) && !is_floor(column, row + most)) most++;
    most = std::min(most + 1, kMost);
    double nearest = 99;
    for (int b = std::max(row - most, 0); b <= std::min(row + most, height_ - 1); b++) {
        for (int a = std::max(column - most, 0); a <= std::min(column + most, width_ - 1); a++) {
            if (tile(a, b).firm) continue;
            const double side = beside(a, across), ahead = beside(b, down);
            const double far = std::max(std::fabs(side), std::fabs(ahead)) + (std::fabs(side) + std::fabs(ahead)) * 0.001;
            if (far >= nearest) continue;
            nearest = far;
            way = {side, ahead};
        }
    }
    return nearest < 90;
}

bool Walls::find_place(double x, double y, Place& place) const {
    place = {x, y, base_};
    Offset way;
    if (!find_floor(x, y, way)) return false;
    const Tile& here = tile(static_cast<int>(std::floor((x - x_) / kTile)), static_cast<int>(std::floor((y - y_) / kTile)));
    const double far = std::max(std::fabs(way.across), std::fabs(way.down));
    if (!around_ && (here.kind == kLow || way.down < 0)) {
        place.z += kLowRise * std::min<double>(far, kDeep) / kDeep;
        return true;
    }
    const bool ahead = std::fabs(way.down) >= std::fabs(way.across);
    const double deep = std::min<double>(far, depth_), up = part_of(deep), moved = here.depth > 0 ? 0 : deep - up * (ahead ? lean_ : lean_aside());
    if (ahead) place.y += (way.down > 0 ? moved : -moved) * kTile;
    else place.x += (way.across > 0 ? moved : -moved) * kTile;
    place.z += (here.height > 0 ? here.height : high_) * up;
    return true;
}

Walls::Place Walls::on_wall(const Place& foot, double across, double down, int height) const {
    if (down > 0 && !around_) return {foot.x, foot.y + down * kTile, base_ + kLowRise * std::min<double>(down, kDeep) / kDeep};
    const double up = part_of(std::min<double>(std::max(std::fabs(across), std::fabs(down)), depth_)), aside = across < 0 ? -1 : across > 0 ? 1 : 0;
    const bool is_slope = slopes(static_cast<int>(std::floor((foot.x - x_) / kTile + aside / 2)), static_cast<int>(std::floor((foot.y - y_) / kTile - (down < 0 ? 0.5 : 0))));
    return {foot.x + up * aside * (is_slope ? kDeep : lean_aside()) * kTile, foot.y + (down < 0 ? -1 : down > 0 ? 1 : 0) * up * (is_slope ? kDeep : lean_) * kTile, base_ + (height > 0 ? height : high_) * up};
}

bool Walls::find_foot(double x, double y, Place& foot) const {
    foot = {x, y, base_};
    Offset way;
    if (!find_floor(x, y, way)) return false;
    foot.x += way.across * kTile;
    foot.y += way.down * kTile;
    return true;
}

bool Walls::find_room(double x, double y, double far, Place& place) const {
    constexpr int kTimes = 3;            // for a corner two, and one more between two walls
    constexpr double kBefore = 0.01;     // Right at the edge of a tile nobody knows on which side of it that is.
    if (find_foot(x, y, place)) {
        const double across = place.x - x, down = place.y - y, length = std::max(std::hypot(across, down), kBefore);
        place.x += across / length * kBefore;
        place.y += down / length * kBefore;
    }
    const int reach = static_cast<int>(std::ceil(far / kTile));
    for (int time = 0; time < kTimes; time++) {
        const int column = static_cast<int>(std::floor((place.x - x_) / kTile)), row = static_cast<int>(std::floor((place.y - y_) / kTile));
        double nearest = far, across = 0, down = 0;
        for (int b = row - reach; b <= row + reach; b++) {
            for (int a = column - reach; a <= column + reach; a++) {
                const Tile& here = tile(a, b);
                if (!here.firm || here.door || here.beneath) continue;
                const double left = x_ + a * kTile, top = y_ + b * kTile, aside = place.x - std::clamp(place.x, left, left + kTile), ahead = place.y - std::clamp(place.y, top, top + kTile);
                const double away = std::hypot(aside, ahead);
                if (away >= nearest || away <= 0) continue;
                nearest = away;
                across = aside / away;
                down = ahead / away;
            }
        }
        if (nearest >= far) break;
        place.x += across * (far - nearest);
        place.y += down * (far - nearest);
    }
    return std::hypot(place.x - x, place.y - y) > kBefore;
}

double Walls::height_at(double x, double y) const {
    const Tile& here = tile(static_cast<int>(std::floor((x - x_) / kTile)), static_cast<int>(std::floor((y - y_) / kTile)));
    return here.kind == kHigh ? here.depth > 0 ? here.height * (here.depth - 0.5) / kDeep : here.height : here.kind == kLow ? kLowRise : 0;
}

}  // namespace beyond
