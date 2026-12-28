// A hall of every kind of dungeon as tiles, for the tests of its walls and of what is on them (view_stones.cpp, view_feet.cpp, view_ridges.cpp).
#pragma once

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "draw/tiles.h"
#include "view/relief_builder.h"
#include "view/wall_styles.h"
#include "view_test_room.h"

namespace beyond {

constexpr int kHallSize = 32, kHallRoof = 2, kHallWall = 3;  // tiles: all of it, the ceiling at its edge, and a wall within that

inline uint32_t sheet_tile(int column, int row, uint32_t turned = 0) { return static_cast<uint32_t>(row * Sheet::kColumns + column) | turned; }
// Where the sheet has the walls of a kind. Those of the last floor lie apart from the others, and so do those of houses, which have three more.
inline int top_of(int kind) { return kind >= kWallKinds ? 76 + 6 * (kind - kWallKinds) : kind == kLastWalls ? 88 : 4 + 6 * kind; }
inline int left_of(int kind) { return kind >= kWallKinds ? 101 : kind == kLastWalls ? 118 : 0; }

// The straight pieces of the walls of a kind, as the sheet has them, `deep` tiles from their outer edge
inline uint32_t wall_tile(int kind, bool lower, int column, int row, int deep) {
    const int top = top_of(kind), left = left_of(kind) + (lower ? 17 : 0), last = kHallSize - 1;
    const int beside = std::min(column, last - column), above = std::min(row, last - row);
    if (above <= beside && row < kHallSize / 2) return sheet_tile(6 + left + column % 2, top + deep);
    if (above <= beside) return sheet_tile(9 + left + column % 2, top + 4 - deep);
    if (column < kHallSize / 2) return sheet_tile(6 + left + deep, top + 3 + row % 2);
    return sheet_tile(10 + left - deep, top + row % 2);
}

// Four walls around a floor, or around two of which the lower one is smaller
inline Room make_hall(int kind, bool two) {
    Room room;
    room.begin(kHallSize, kHallSize);
    for (int row = 0; row < kHallSize; row++) {
        for (int column = 0; column < kHallSize; column++) {
            const int deep = std::min({column, row, kHallSize - 1 - column, kHallSize - 1 - row}) - kHallRoof;
            if (deep < 0) room.at(Map::kCeiling, column, row) = sheet_tile(left_of(kind) + 8, top_of(kind) + 2);
            else if (deep < kHallWall) room.at(Map::kWalls, column, row) = wall_tile(kind, false, column, row, deep);
            else if (two && deep < 2 * kHallWall) room.at(Map::kWallsLower, column, row) = wall_tile(kind, true, column, row, deep - kHallWall);
            room.at(two ? Map::kFloorLower : Map::kFloor, column, row) = sheet_tile(44, top_of(std::min(kind, kFloorKinds - 1)));
        }
    }
    return room;
}

// Another wall in the hall, so many tiles wide and long: from the northern or the western one on, or alone.
struct InnerWall {
    enum From : uint8_t { kNorth, kWest, kNowhere };
    int wide, tall;
    From from;
    static constexpr int kInside = 11;  // so far from the edge of the hall it begins
    int left() const { return from == kWest ? kHallRoof + kHallWall : kInside; }
    int top() const { return from == kNorth ? kHallRoof + kHallWall : kInside; }
};

// The game draws a ceiling on it where it is thick.
inline void add_wall(Room& room, int kind, const InnerWall& wall) {
    const int first = left_of(kind), line = top_of(kind), left = wall.left(), top = wall.top();
    for (int row = top; row < top + wall.tall; row++) {
        for (int column = left; column < left + wall.wide; column++) {
            const int west = wall.from == InnerWall::kWest ? kHallSize : column - left, east = left + wall.wide - 1 - column;
            const int north = wall.from == InnerWall::kNorth ? kHallSize : row - top, south = top + wall.tall - 1 - row;
            const int near = std::min({west, east, south, north}), deep = kHallWall - 1 - near;
            uint32_t& tile = room.at(near < kHallWall ? Map::kWalls : Map::kCeiling, column, row);
            if (near >= kHallWall) tile = sheet_tile(first + 8, line + 2);
            else if (near == south) tile = sheet_tile(6 + first + column % 2, line + deep);
            else if (near == north) tile = sheet_tile(9 + first + column % 2, line + 4 - deep);
            else if (near == west) tile = sheet_tile(10 + first - deep, line + row % 2);
            else tile = sheet_tile(6 + first + deep, line + 3 + row % 2);
        }
    }
}

// As a room of the game is built: its walls know of the doors that one sees, and of these.
struct BuiltHall {
    RoomCells cells;
    Relief relief;
    // `is_wide`: in a window that shows more beside the room than the game's picture does
    explicit BuiltHall(const Room& room, std::vector<Door> doors = {}, CellGrid::Over over = CellGrid::kDark, bool is_wide = false)
        : cells(read(room, is_wide)), relief(built(cells, std::move(doors), over)) {}

private:
    static RoomCells read(const Room& room, bool is_wide) {
        RoomCells cells = read_cells(Sheet(), room.tiles());
        cells.grid.is_seen_beside = is_wide;
        return cells;
    }

    static Relief built(const RoomCells& cells, std::vector<Door> doors, CellGrid::Over over) {
        CellGrid grid = cells.grid;
        grid.over = over;
        ReliefBuilder builder(grid, {}, false);
        for (const Doorway& doorway : cells.doorways) doors.push_back(doorway.door);
        builder.set_doors(std::move(doors));
        while (builder.step()) {}
        return builder.take();
    }
};

}  // namespace beyond
