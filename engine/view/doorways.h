// The doors of a room as bodies in its walls: which of them the game's tiles show there, and their frames, which stand out. What one sees
// through them and what closes them changes while one looks at it, and is drawn by door_drawing.h.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/door.h"
#include "view/wall_frame.h"

namespace beyond {

class PropBuilder;
struct Relief;
struct RoomTiles;

enum class DoorLook : uint8_t {
    kFramed,
    kExit,    // with a sign over the stairs down
    kBlown,   // a hole in the wall
    kBreach,  // the one through which the castle is entered
};

struct Doorway {
    static constexpr int kColumns = Door::kWide / kTile, kRows = Door::kDeep / kTile;  // tiles of its frame, as seen from the front

    Door door;
    int kind = 0;               // of the floor whose tiles it has
    DoorLook look = DoorLook::kFramed;
    WallFrame frame;            // where it is on its wall
    int column = 0, row = 0;    // its upper left tile, from the room's corner,
    uint8_t beam = 0, map = 0;  // and the maps with the tiles of its beam and with the others (RoomTiles::Map)
    bool on_wall = false;       // its wall is there
    // The edge of its lintel at which the view into the way ends: so far along the way out, and so high. One sees the floor of the way up to there.
    struct Edge { double out = 0, up = 0; };
    Edge lintel = {};

    bool is_turned() const { return door.across != 0; }  // in a wall at a side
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
// Finds out where its wall is, and adds its frame to the scenery of its room, which the game may keep dark.
void add_doorway(PropBuilder& to, Doorway& doorway, const Relief& relief, bool is_dark = false);

}  // namespace beyond
