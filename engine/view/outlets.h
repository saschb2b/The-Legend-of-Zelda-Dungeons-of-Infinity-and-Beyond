// Where the liquid comes from that lies free on a floor (free_pools.h). If it begins along the raised edge of a basin (borders.h), that has a narrow notch there, between the two
// stones in the middle, and it runs out through that: a trail that begins at a whole, dry rim comes from nowhere. The game's tiles show none, and what they show of the liquid
// and of the edge stays where it is.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

namespace beyond {

struct PropCell;
struct RoomTiles;

// The middle of a notch, in tiles of the room, and to which side the liquid leaves the basin there: one of both is 0, and the other 1 to the east or to the south
struct Outlet {
    float column = 0, row = 0;
    int right = 0, down = 0;
    bool upper = false;  // floor
};

// `props` has the planes of a room one after another (RoomCells::props). Of the two tiles beside a notch it says on which side of them that is (Prop::at, BorderTile::Side).
std::vector<Outlet> open_outlets(const RoomTiles& tiles, std::vector<PropCell>& props);

}  // namespace beyond
