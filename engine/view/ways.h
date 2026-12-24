// The ways from one room of a floor to another, and in which order the player can come to them.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

namespace beyond {

struct Way {
    int from = -1, to = -1;       // the game's numbers of both rooms
    double x = 0, y = 0;          // where it begins in the first one,
    double end_x = 0, end_y = 0;  // and where one comes out
    double detour = 0;            // pixels. What closes it counts like a way that is so much longer
};

// A room that he can come to, and how far he has to go to the door through which he does.
struct Reached {
    int room = -1, doors = 0;
    double far = 0;
};
// All that he can come to through no more than so many doors, the nearest first, if he stands at this place in the room `here`.
std::vector<Reached> rooms_by_way(const std::vector<Way>& ways, int here, double x, double y, int doors);

}  // namespace beyond
