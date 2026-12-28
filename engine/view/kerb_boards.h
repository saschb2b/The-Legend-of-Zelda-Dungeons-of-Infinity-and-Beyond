// The boards of wood along the foot of the walls around the village, which the game draws as a dark kerb on the ground. From above they are part of the floor's picture
// (BorderBoards in ground_boards.h). An eye behind the player sees them from the side and from close by, so there each is a timber that lies on its picture. In winter they are
// below the snow (snow_cover.h), and none is made.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"

namespace beyond {

class PropBuilder;
struct Props;
struct RoomTiles;

struct KerbBoard {
    static constexpr float kHigh = 1.5f;  // over the ground: so high one stands on it
    static constexpr double kHalf = 3.72;  // as wide
    double from = 0, until = 0;           // along the wall, in pixels of the room,
    double beside = 0;                    // and its middle across that
    bool down = false;                    // It runs from the north to the south.
    bool lower = false;                   // on that floor
    bool is_first = false, is_last = false;  // No other one goes on there.
    Rectangle place(double x, double y) const;  // of a room that begins there
};
// They end where the painted ones do.
std::vector<KerbBoard> find_kerb_boards(const RoomTiles& tiles);

// Builds a few of those that `props` has. False if none was left
bool build_kerb_boards(PropBuilder& builder, Props& props, int part, bool fine);

}  // namespace beyond
