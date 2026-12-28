// What closes the doors of a dungeon as bodies: an iron shutter with a face on it, and the two halves of a locked door with the lock before
// them. They stand in the opening of its frame (door_frames.h), a little back from the wall.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/modeller.h"
#include "view/wall_frame.h"

namespace beyond {

struct DoorLeaf {
    enum Part : uint8_t { kShutter, kLocked, kLeftHalf, kRightHalf, kLock, kParts };  // a locked door as a whole, and its halves and its lock alone
    static constexpr double kHigh = 23, kHinge = 6.6;                // the axis of a half is so far from the door's side
    static constexpr double kCornerX = 13.8, kCornerY = 9.4;         // the shoulder by which an open lock still hangs

    int kind = 0;  // of dungeon
    Part part = kShutter;
    WallFrame::Side side = WallFrame::kNorth;
};

// The space of a leaf as seen from the front: x along the wall, 32 for the whole door, y down from its top, and z out of it. In a wall at the
// side it leans towards the room, because one looks along it there, and in a low one it lies slanting in the way.
ModelSpace leaf_space(const WallFrame& frame);
void build_door_leaf(Modeller& to, const DoorLeaf& leaf);
// Takes away what is over a line of it. A shutter that goes up would come out over its lintel.
void cut_leaf(std::vector<Corner>& corners, const ModelSpace& space, double line);

}  // namespace beyond
