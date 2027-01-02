// The frames of a dungeon's doors as bodies: a pier on each side and the lintel over them. Every kind of dungeon has its own for doors of both
// floors, and all have one for the stairs down and one for what is left where a bomb has opened a wall.
#pragma once

#include "view/doorways.h"
#include "view/modeller.h"

namespace beyond {

struct DoorFrame {
    int kind = 0;               // of dungeon
    DoorLook look = DoorLook::kFramed;
    bool lower = false;         // it leads through a wall around the lower floor
    WallFrame::Side side = WallFrame::kNorth;
    bool dark = false;          // the game keeps its room dark
};
// Whether it is darker than the wall around it. Every other one is paler, or as its wall is.
bool has_dark_frame(const DoorFrame& frame);
// Around a hole in brickwork there are only single bricks.
bool is_thin(const DoorFrame& frame);

// Both are in the space before the wall (pilasters.h), 32 wide. A wall south of a floor is low, and the frame lies on its steps, with the lintel
// on the rim. Their colours come from the drawing of the beam.
void build_door_piers(Modeller& to, const DoorFrame& frame);
void build_door_lintel(Modeller& to, const DoorFrame& frame);

}  // namespace beyond
