// Free places at the feet of a room's walls, for what a floor of the game has there (Hall::at_feet): where a wall goes on straight, away from its doors, also from
// those that nobody has found yet, and from all that the level has on the floor before it.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/vector.h"
#include "view/wall_frame.h"

namespace beyond {

struct CellGrid;
struct Pilaster;
struct Props;
struct Relief;
struct RoomTiles;
struct Stairs;

struct WallFeet {
    struct Place {
        WallFrame::Side side = WallFrame::kNorth;
        Vector foot;           // on the floor, right before the wall
        Vector along, facing;  // the ways of one pixel along the wall, from the left to the right of whoever looks at it, and away from it
        bool lower = false;    // that floor is the lower one
    };
    const Relief& relief;
    const CellGrid& grid;
    const Props& props;
    std::vector<Rectangle> kept;  // Nothing stands there.
    bool is_dark = false;         // the room
    uint32_t dice = 0;            // always the same for it
    bool has_lamps = false;       // on its walls

    // Before doors, stairs, chests, lamps, curtains and pillars. Finds out about its lamps, too
    void keep_away(const RoomTiles& tiles, const std::vector<Stairs>& stairs, const std::vector<Pilaster>& pilasters);
    // One for every tile of a wall that is free so many pixels to both sides
    std::vector<Place> find_free(double beside) const;

private:
    void find_at(const Walls& walls, WallFrame::Side side, double beside, std::vector<Place>& found) const;
    bool is_free(const Walls& walls, WallFrame::Side side, int column, int row) const;
};

}  // namespace beyond
