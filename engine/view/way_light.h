// Between two rooms of a dungeon lies a passage, and each of them has the half on its side in its model, with its own light. Beside a dark room, or beside one whose light is
// coming on or going out, the lit half would end at a line in the middle. So the light of a room falls off along its half, down to that of the other one.
#pragma once

#include "view/door.h"
#include "view/level.h"

namespace beyond {

struct WayLight {
    int across = 0, down = 0;    // the way out of the room
    float border = 0;            // so far that way the other room begins
    float middle = 0, half = 0;  // where it lies beside that way, and half its width. 0: there is none
    float length = 1;            // from the outside of the door to that border
    float light = 1;             // what is left there of all light in the room

    // Behind a door of the room at this place. Two doors may lead to the same room: then it is as wide as both of them, and what lies between.
    void add(const Door& door, const Level::Room& place);
    // Some steps later. `own` and `other`: how much one sees in the two rooms
    void light_up(float own, float other, float passed);
    // How much of all light is left at a place. The shader of the relief works out the same (kReliefCorner).
    float at(double x, double y) const;

    // How much one sees of the stones in a room: `present` is RoomModel::present. In a dark one that is next to nothing.
    static float seen(float present, bool is_dark) { return present * (is_dark ? 0.08f : 1.0f); }
};

}  // namespace beyond
