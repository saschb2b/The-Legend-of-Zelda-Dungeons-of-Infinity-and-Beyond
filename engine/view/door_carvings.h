// The doors of a dungeon as carvings (carvings.h). A door is drawn as large as four by three tiles: the upper one has the beam, and below it
// are two posts with the opening between them, or with what closes that.
//
// Plain data, so it can be tested by itself.
#pragma once

#include "view/carvings.h"

namespace beyond {

enum class DoorLook : uint8_t {
    kFramed,
    kExit,   // with a sign over the stairs down
    kBlown,   // a hole in the wall
    kBreach,  // the one through which the castle is entered
};
constexpr int kBeamRows = 4, kPostRows = 8;  // cells

const Carving& door_beam(int kind, DoorLook look);
const Carving& door_posts(int kind, DoorLook look);
const Carving& door_shutter(int kind, bool aside);  // that of a wall at a side has no gaps
const Carving& door_lock(int kind, bool north);     // both halves of a locked door. In caves the northern one is crossed out with beams
const Carving& door_planks(int kind, bool north);   // the same without the lock
// What stands beside the door to a boss, the two of them beside each other: a pillar with an eye, or half of a head whose mouth is the door.
// It is one tile deeper than the wall.
const Carving& gate_guard(bool is_head);

}  // namespace beyond
