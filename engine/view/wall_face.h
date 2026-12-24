// Places on the floor of a room and on the faces of its walls, for what runs down them, grows at their feet or shines in them.
#pragma once

#include "view/particles.h"
#include "view/rooms.h"

namespace beyond {

// Finds out on which floor a place is. False if there is none, or if something solid is in the way.
bool stand_on(const RoomModels& rooms, Particle& place);

// All walls lean back, so their faces are seen from above, too.
struct WallFace {
    Particle foot;             // the last place of the floor before it
    int across = 0, down = 0;  // the way up from there,
    float deep = 0, high = 0;  // and how far that is

    // The next one in a direction, seen from a place inside of a room. False if there is none.
    static bool find(const RoomModels& rooms, const Particle& from, int across, int down, WallFace& face);
    // A place on it: 0 is its foot, 1 its upper edge.
    Particle at(float part) const;
};

}  // namespace beyond
