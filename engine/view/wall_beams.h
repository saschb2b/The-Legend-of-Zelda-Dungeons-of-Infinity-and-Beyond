// The timbers on those walls of a house that stand between two floors. The game draws one along the middle of such a wall: a pale ridge with the same
// carving on both sides, or in a house of stone a red bar between two dark gaps. It is as wide as the top of the wall, so it lies there as it is drawn.
// Around a free end it goes in a mitre, and where the wall meets another one, the pale edge of that goes on over it.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "core/png.h"
#include "view/tile_pictures.h"
#include "view/walls.h"

namespace beyond {

class WallBeams {
public:
    // A point on its tile, in pixels, how much higher than the wall it is, and where in the picture of a beam (paint_beam)
    struct Spot { double x = 0, y = 0, rise = 0, along = 0, row = 0; };
    struct Face {
        Spot at[4];                       // north west, north east, south west and south east
        double across = 0, down = 0;      // its normal
    };
    void find(const Walls& walls);
    bool covers(int column, int row) const;  // all of the top of a tile
    std::vector<Face> faces(int column, int row) const;

private:
    // From the end in the west to the one in the east, in pixels from the first column of the walls on
    struct Beam {
        struct End { double at = 0; bool is_free = false, meets = false; };
        int row = 0, rows = 0;            // of tiles
        End west, east;
    };
    static Beam::End find_end(const Walls& walls, int column, int row, int side);
    const Beam* beam_at(int column, int row) const;

    std::vector<Beam> beams_;
};

// Lays the picture of a beam where that of the stones has ledges (wall_stones.h), of which no house has any. `tile` is the first of its two.
void paint_beam(const TilePictures& pictures, uint32_t tile, Pixels& stones);

}  // namespace beyond
