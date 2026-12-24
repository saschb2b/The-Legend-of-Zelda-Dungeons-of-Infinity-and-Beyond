// The doors of a room as bodies in its walls: which of them the game's tiles show there, and their frames, which stand out. What one sees
// through them and what closes them changes while one looks at it, and is drawn by door_drawing.h.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/door.h"
#include "view/door_carvings.h"
#include "view/wall_frame.h"

namespace beyond {

class PropBuilder;
struct Relief;
struct RoomTiles;

struct Doorway {
    static constexpr int kColumns = Door::kWide / kTile, kRows = Door::kDeep / kTile;  // tiles of its frame, as seen from the front

    Door door;
    int kind = 0;               // of the floor whose tiles it has
    DoorLook look = DoorLook::kFramed;
    WallFrame frame;            // where it is on its wall
    int column = 0, row = 0;    // its upper left tile, from the room's corner,
    uint8_t beam = 0, map = 0;  // and the maps with the tiles of its beam and with the others (RoomTiles::Map)
    bool on_wall = false;       // its wall is there

    bool is_turned() const { return door.across != 0; }  // in a wall at a side
    // Where its parts are. One looks along a wall at a side, so that a beam which stands out would hide half of what is below it: there it
    // is higher and flatter, and what closes the opening leans towards the room.
    enum Part : uint8_t { kBeam, kPosts, kLeaf };
    WallFrame frame_of(Part part) const;
    int columns() const { return is_turned() ? kRows : kColumns; }  // tiles in the flat picture
    int rows() const { return is_turned() ? kColumns : kRows; }
    bool is_beam(int across, int down) const;  // one of them, counted from the first
    // Whether the tiles show the same.
    bool is_like(const Doorway& other) const { return door == other.door && kind == other.kind && look == other.look && beam == other.beam; }
};

// Those of the room that can be seen: not the hidden ones, and not those where the wall is only an illusion.
std::vector<Doorway> find_doorways(const RoomTiles& tiles);
// The piece of a wall that a door takes. False if there is no wall.
bool find_frame(const Door& door, const Relief& relief, WallFrame& frame);
// Finds out where their walls are, and adds their frames to the room's scenery.
void add_doorways(PropBuilder& to, std::vector<Doorway>& doorways, const Relief& relief);

}  // namespace beyond
