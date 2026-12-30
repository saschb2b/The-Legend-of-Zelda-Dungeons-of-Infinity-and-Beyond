// What an open door tells of the room behind it: a little of the light there falls through it. It is warm where fires burn, pale where the sun or the moon comes in at a window,
// and has a breath of blue from water. As all light here it has an origin that one sees, which is the opening.
//
// It tells no more than somebody finds out who looks through there. The game itself draws in every door whether there is light behind it. So nothing comes from a dark room, through a
// door that is shut or that nobody has found, from a stair, and from the room of a boss, before which every door looks like that to any other room.
#pragma once

#include <vector>

#include "view/burning.h"
#include "view/lighting.h"
#include "view/rooms.h"

namespace beyond {

// Of the light in two rooms at both sides of a door, 1 at most, that which somebody in this one sees falling in: what both have needs no telling.
Colour falls_in(const Colour& behind, const Colour& here);
// Only for the floor at an open threshold. Even light common to both rooms can fall through it.
Colour threshold_light(const Colour& difference, const Colour& source, const Colour& ambient);
// The colour of such light as a tint for a grey lamp, which stays as bright. The less light, the less of its colour.
Colour tint_of(const Colour& light);

class BehindDoors {
public:
    BehindDoors(const RoomModels& rooms, const Lighting& lighting) : rooms_(rooms), lighting_(lighting) {}

    struct Light {
        Colour colour;              // 1 at most. Black if there is none, or as long as the workshop has not made that room
        float fires = 0;            // such a part of it comes from fires,
        int own = 0;                // and the strongest of them has this number (burning.h)
        bool into_dark = false;     // the room of the door is a dark one, so the game has two lamps at such a door
        bool is_known = false;
        Colour threshold = {};
        int here = -1, next = -1;  // the two ordinary rooms where this threshold was measured
        bool open_to(const Door& door) const;
        // So many times as strong it is while that one burns like this. Windows and water stand still, and what comes from all fires of a room is calmer than one of them.
        float breath(const Burning::Moment& fire) const { return 1 + 0.5f * fires * (fire.light - 1); }
    };

    void clear() { known_.clear(); }
    const Light& light(const Door& door);
    bool shows_threshold(const Door& door, const Light& light) const;
    float breath(const Light& light) const { return light.breath(lighting_.fire(Burning::kWallLamp, light.own)); }  // in this picture

private:
    struct Known {
        int door, floor;
        int asked;     // so often since it was found out
        Light light;
    };
    struct Shining {
        Colour colour;
        float fires = 0;
        int own = 0;
        Colour ambient = {};
    };
    Light look(const Door& door) const;
    Shining shines_in(const RoomModel& room, double x, double y) const;

    const RoomModels& rooms_;
    const Lighting& lighting_;
    std::vector<Known> known_;
};

}  // namespace beyond
