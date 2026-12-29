// Finds the ground of a room (ground.h) in its tiles. Tables say which tiles of the sheet show what one walks on.
#pragma once

#include <cstdint>
#include <memory>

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

// Whether what it shows is ground, too, although the game has it among walls and decoration: a stone that lies alone on whatever is below, the bones in
// the desert, or what stands there and is built by others.
bool is_part_of_ground(uint32_t tile);

// Only where the street runs out onto open earth. Both rooms at a border read the same end.
void fray_streets(const RoomTiles& tiles, GroundPlan& ground);

// Reads that of the upper floor or of the lower one in steps, for a large room takes more than a millisecond. `number` tells rooms apart. All the rest
// has to stay until the last step. Only the tiles belong to the game, so each step wants them as they are then.
class GroundReader {
public:
    GroundReader(const Sheet& sheet, const TilePictures& pictures, const RoomCells& cells, bool upper, int number);
    ~GroundReader();
    GroundReader(const GroundReader&) = delete;
    GroundReader& operator=(const GroundReader&) = delete;
    bool step(const RoomTiles& tiles);  // false if nothing was left to do
    GroundPlan take();                  // after the last step. Without any ground it is empty().

private:
    class Maps;
    enum Stage { kStart, kMaps, kBare, kStones, kAround, kDone, kNothing };
    void sort_stones();
    void find_around(const RoomTiles& tiles);

    const RoomCells& cells_;
    const bool upper_;
    int stage_ = kStart;
    GroundPlan ground_;
    std::unique_ptr<Maps> maps_;
};
// All of it at once
GroundPlan read_ground(const Sheet& sheet, const TilePictures& pictures, const RoomTiles& tiles, const RoomCells& cells, bool upper, int number);
// Another number for another ground on one of its floors. That is found out much sooner.
uint64_t mark_of_ground(const RoomTiles& tiles);

}  // namespace beyond
