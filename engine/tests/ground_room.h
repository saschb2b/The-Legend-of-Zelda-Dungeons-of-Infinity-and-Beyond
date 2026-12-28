// A room as tiles and a sheet that is no picture of the game, for the tests of what one walks on (view_ground.cpp, view_floors.cpp).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>

#include "view/ground_painter.h"
#include "view/ground_reader.h"
#include "view/room_cells.h"

namespace beyond {

using Style = GroundStyle;
using Map = RoomTiles::Map;

constexpr int square_of(int side) { return side * side; }
constexpr int kPattern = 2 * kTile;  // so many pixels wide and tall is that of a floor
constexpr uint32_t tile(int column, int row) { return static_cast<uint32_t>(row * Sheet::kColumns + column); }

// Where the paving of the village begins in the sheet, four tiles wide and tall
constexpr int kMintLeft = 30, kMintTop = 80;

// And the floor of the sewers, which is one piece
constexpr int kClayLeft = 42, kClayTop = 28;

// A sheet as `colour_at` draws it: a colour for each place, as 0xRRGGBB
template <typename Draw>
TilePictures draw_sheet(const Draw& colour_at) {
    constexpr int kWidth = Sheet::kColumns * kTile, kHeight = Sheet::kRows * kTile;
    Pixels sheet{kWidth, kHeight, std::vector<uint8_t>(static_cast<size_t>(kWidth * kHeight * 4), 255)};
    for (int at = 0; at < kWidth * kHeight; at++) {
        const uint32_t colour = colour_at(at % kWidth, at / kWidth);
        for (int part = 0; part < 3; part++) sheet.rgba[static_cast<size_t>(at * 4 + part)] = static_cast<uint8_t>(colour >> (16 - 8 * part));
    }
    TilePictures read;
    read.read(sheet, Sheet::kColumns);
    return read;
}

// One on which every floor has brown stones of 16 x 16 pixels with a dark joint on two of their sides, but that of the village mint green ones, and
// that of the sewers no joint at all
inline const TilePictures& pictures() {
    static const TilePictures all = draw_sheet([](int x, int y) {
        const int column = x / kTile, row = y / kTile;
        const bool is_mint = column >= kMintLeft && column < kMintLeft + 4 && row >= kMintTop && row < kMintTop + 4;
        const bool is_clay = column >= kClayLeft && column < kClayLeft + 8 && row >= kClayTop && row < kClayTop + 2;
        return !is_clay && (x % kPattern == 0 || y % kPattern == 0) ? 0x1e1e1eu : is_mint ? 0x8ccc9cu : 0x785a3cu;
    });
    return all;
}

// A room with a wall of one tile all around, and a door in the west and in the east
struct Room {
    int columns, rows;
    std::vector<uint32_t> maps[RoomTiles::kMaps];
    RoomCells cells;

    Room(int wide, int tall) : columns(wide), rows(tall) {
        for (std::vector<uint32_t>& map : maps) map.assign(static_cast<size_t>(columns * rows), 0);
        cells.grid.width = columns + 2 * kRim;
        cells.grid.height = rows + 2 * kRim;
        cells.grid.cells.assign(static_cast<size_t>(cells.grid.width * cells.grid.height), kCellWall | kCellCover);
        for (int row = 1; row + 1 < rows; row++) {
            for (int column = 1; column + 1 < columns; column++) cells.grid.cell(column + kRim, row + kRim) = kCellCover | kCellInner;
        }
        for (const int column : {0, columns - 1}) {
            for (int i = 0; i < 4; i++) cells.grid.cell(column + kRim, rows / 2 - 2 + i + kRim) = kCellCover | kCellInner;
        }
    }
    uint32_t& at(Map map, int column, int row) { return maps[map][static_cast<size_t>(row * columns + column)]; }
    // Lays a pattern of the sheet all over a rectangle.
    void lay(Map map, int left, int top, int wide, int tall, int column, int row, int across = 2, int down = 2) {
        for (int i = 0; i < wide * tall; i++) at(map, left + i % wide, top + i / wide) = tile(column + (left + i % wide) % across, row + (top + i / wide) % down);
    }
    RoomTiles tiles(bool outdoors = false) const {
        RoomTiles tiles;
        for (int map = 0; map < RoomTiles::kMaps; map++) tiles.maps[map] = {maps[map].data(), columns, rows};
        tiles.columns = columns;
        tiles.rows = rows;
        tiles.is_outdoors = outdoors;
        return tiles;
    }
    GroundPlan read(bool outdoors = false, bool upper = true, const TilePictures& sheet = pictures()) const {
        return read_ground(Sheet(), sheet, tiles(outdoors), cells, upper, 7);
    }
};

struct Painted {
    GroundPlan plan;
    Pixels picture;
    GroundSkin skin;
};

inline Painted paint(const GroundPlan& plan, int fine = 3, bool is_lit = false) {
    static const Grit grit;
    GroundPainter painter(plan, grit, fine, is_lit);
    while (painter.step()) {}
    return {painter.ground(), painter.take_picture(), painter.take_skin()};
}

// How light places of a floor are that lie alike on all of its stones
struct Light {
    double sum = 0;
    int count = 0;
    void add(const Painted& floor, float x, float y) {
        const int fine = floor.skin.width / floor.plan.width(), column = static_cast<int>(x * static_cast<float>(fine)), row = static_cast<int>(y * static_cast<float>(fine));
        const uint8_t* const pixel = &floor.picture.rgba[static_cast<size_t>((row / fine * floor.picture.width + column / fine) * 4)];
        sum += (pixel[0] + pixel[1] + pixel[2]) * static_cast<double>(floor.skin.texel(column, row) >> 24);
        count++;
    }
    double mean() const { return sum / std::max(count, 1); }
};

// Whether all of a stone lies in a room that is so many tiles wide and tall, and not below its walls
inline bool lies_inside(const Slab& slab, int side) {
    const float last = static_cast<float>((side - 1) * kTile);
    return slab.left > kTile && slab.top > kTile && slab.right < last && slab.bottom < last;
}

}  // namespace beyond
