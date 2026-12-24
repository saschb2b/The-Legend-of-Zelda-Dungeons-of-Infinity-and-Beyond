// Finds the ground of a room (ground.h) in its tiles. Tables say which tiles of the sheet show what one walks on.
#pragma once

#include <cstdint>

#include "view/ground.h"
#include "view/room_cells.h"
#include "view/sheet.h"
#include "view/tile_pictures.h"

namespace beyond {

// What a tile of the sheet is as ground.
struct GroundTile {
    uint8_t ground = GroundStyle::kNothing;
    bool has_stones = false;         // its pattern of 2 x 2 tiles shows some,
    uint8_t pattern = 0;             // and this is its place there: 1 for the right half, 2 for the lower one.
    bool is_alone = false;           // Or it is a whole pattern by itself, of dark stones with light joints
};
GroundTile ground_tile(uint32_t tile);

// Whether what it shows is ground, too, although the game has it among walls and decoration: a stone that lies alone on whatever is below, or the
// bones in the desert.
bool is_part_of_ground(uint32_t tile);

// That of the upper floor or of the lower one. Without any it is empty(). `number` tells rooms apart.
GroundPlan read_ground(const Sheet& sheet, const TilePictures& pictures, const RoomTiles& tiles, const RoomCells& cells, bool upper, int number);
// Another number for another ground on one of its floors. That is found out much sooner.
uint64_t mark_of_ground(const RoomTiles& tiles);

}  // namespace beyond
