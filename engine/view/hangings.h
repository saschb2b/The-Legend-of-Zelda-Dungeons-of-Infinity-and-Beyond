// What hangs on the walls of a dungeon (carvings.h): where the game's tiles have it, and its faces in the room.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/carvings.h"
#include "view/models.h"
#include "view/wall_frame.h"

namespace beyond {

class PropBuilder;
struct Relief;
struct RoomTiles;

struct Hanging {
    const Carving* carving = nullptr;
    WallFrame::Side side = WallFrame::kNorth;
    bool lower = false;       // on a wall around the lower floor
    uint8_t map = 0;          // RoomTiles::Map, that has its tiles
    int column = 0, row = 0;  // the upper left one, from the room's corner
    int wide = 0, tall = 0;   // pixels, as seen from the front
    Model model = nullptr;    // that takes its place where nothing hides a part of the wall
    uint8_t window = 0;       // RoomWindow::Style. It is no body but an opening, and windows.h has it
    uint8_t swings = 0;       // Swing::Kind, if something goes by (hung_things.h)

    bool is_turned() const { return side == WallFrame::kWest || side == WallFrame::kEast; }
    int columns() const { return (is_turned() ? tall : wide) / kTile; }  // tiles in the flat picture
    int rows() const { return (is_turned() ? wide : tall) / kTile; }
};

// Only those that are whole.
std::vector<Hanging> find_hangings(const RoomTiles& tiles);

// The group of a room's scenery that what hangs there belongs to. On a low wall it is nearer to the viewer than everybody before that wall.
int group_on_wall(const WallFrame& frame, const Relief& relief, bool lower);
// Adds faces on a wall to the scenery of a room. On one at the side those further south come later, unless they are to stay in their order. Those can have a
// `number` that says where they are then (Props::hung).
void add_to_wall(PropBuilder& to, int group, const WallFrame& frame, const std::vector<Corner>& corners, bool in_order = false, int number = -1);
// `x` and `y` are the room's corner. False if there is no wall.
bool frame_of(const Hanging& hanging, const Relief& relief, double x, double y, WallFrame& frame);
void add_hanging(PropBuilder& to, const Hanging& hanging, const Relief& relief, double x, double y, int number = -1);

}  // namespace beyond
