// What a part of a room's flat pictures shows, worked out by the processor: its tiles over each other, the way the game lays them, but without
// the black lines of the drawings (outlines.h) and with a tone of its own for every stone and board (own_tones.h).
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/outlines.h"
#include "view/own_tones.h"
#include "view/rooms.h"
#include "view/thing_tiles.h"
#include "view/tile_pictures.h"

namespace beyond {

class RoomPicture {
public:
    // The pictures of the atlas, the stones on the tops of the room's walls, and those of the castle's outer wall.
    enum Part { kStones = Atlas::kPlaces, kRampart, kParts };
    struct Side {
        int columns = 0, rows = 0;  // of tiles
        int column = 0, row = 0;    // the first ones
    };
    static Side side_of(const RoomModel& room, int part);
    // Of that only what lies in this part of the engine's room, and a tile more on every side.
    static Side side_in(const RoomModel& room, int part, const Rectangle& seen);
    // A number for all that a part shows. The other parts may be what they were when some tiles change.
    static uint64_t sum_of(const RoomModels& rooms, const RoomModel& room, int part);

    // Reads the drawings of the tiles if that has not happened yet. False if it has.
    bool read_tiles(Graphics& graphics, const TileSet& set);
    // Makes one of them, one step after the other: lays its tiles, then takes the lines away and finds the tones.
    enum Step { kLay, kLookAt, kFindLines, kTakeLines, kFindSeams, kFindTones, kSteps };
    // The first one, for these tiles of a part. False if nothing is there, and nothing more is to be done.
    bool lay(const RoomModels& rooms, const RoomModel& room, int part, const Side& side);
    void go_on(int step);
    // The tiles that it has. Beside them nothing is there.
    const Side& side() const { return side_; }

    // Of every pixel, row by row, with a tile more on every side: its colour with red in the lowest byte, the hand of it (skin_hands.h), the map
    // that it comes from, how much darker it is in the middle of a line there, and how bright it is compared with the drawing.
    std::vector<uint32_t> colours;
    std::vector<uint8_t> hands, maps, lines, tones;
    size_t stride() const { return stride_; }
    // The first pixel of a tile of the room
    size_t corner(int column, int row) const { return static_cast<size_t>((row - side_.row + 1) * kTile) * stride_ + static_cast<size_t>((column - side_.column + 1) * kTile); }
    // Where it lies in the pattern of skins. That begins at the first tile of a thing, or else at the corner of the room.
    struct Place {
        int column = 0, row = 0;
    };
    Place place_of(int column, int row) const;
    // Whether it has several pictures
    bool moves(int column, int row) const { return moving_[static_cast<size_t>((row - side_.row) * side_.columns + column - side_.column)]; }

private:
    struct Tile {
        uint32_t tile;
        int map, column, row;
    };
    bool find_tiles(const RoomModels& rooms, const RoomModel& room);
    void begin();
    void copy(const Pixels& picture);
    void find_tones();
    bool has_things() const { return part_ == Atlas::kScenery || part_ == Atlas::kOverhead; }

    TilePictures pictures_;
    Outlines outlines_;
    OwnTones own_;
    std::vector<Tile> tiles_;
    ThingTiles things_;
    std::vector<uint8_t> seams_;
    std::vector<bool> moving_;
    Side side_;
    size_t stride_ = 0;
    int part_ = 0, room_ = 0;       // what it shows, and the number of its room
};

}  // namespace beyond
