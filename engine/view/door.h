// A door between two rooms of the game: a frame that is four tiles wide and three deep, with an opening of two tiles in its middle.
#pragma once

#include <algorithm>
#include <cstdint>

namespace beyond {

struct Door {
    static constexpr int kDeep = 24, kWide = 32;  // pixels of the frame. Behind it the way goes on to the next room
    // As the game counts them. The half ones are on the way from one to another.
    enum Status : uint8_t {
        kOpen, kClosed, kLocked, kEntrance, kExit, kMainEntrance, kHalfClosed, kHalfLocked, kSecret, kFound, kCurtain, kUnused
    };

    double x = 0, y = 0;       // the upper left corner of the frame
    int across = 0, down = 0;  // the way it leads out: one of them is -1 or 1, the other 0
    bool lower = false;        // it is on the lower floor
    bool secret = false;       // it looks like the wall around it: nobody has found it yet, or that wall is only an illusion
    // These change without the walls:
    Status status = kOpen;
    bool lit = false;          // there is light in the next room
    int id = -1;               // the game's own number for it
    bool hole = false;         // blown into the castle's wall: it has no frame, and its picture shows all of it

    // A place as one sees it who stands in the room and looks at the door: how far from the left end of its frame, and how deep in the wall
    double aside_of(double at_x, double at_y) const { return across ? at_y - y : at_x - x; }
    double deep_of(double at_x, double at_y) const { return across > 0 ? at_x - x : across < 0 ? x + kDeep - at_x : down > 0 ? at_y - y : y + kDeep - at_y; }
    // How deep in the way through the wall a place is. 0 if it is not in there.
    double inside(double at_x, double at_y) const {
        const double aside = aside_of(at_x, at_y), deep = deep_of(at_x, at_y);
        // The next room begins 104 pixels further, or 152 where walls are six tiles deep.
        const double end = lower ? 88 : 64;
        return aside > 2 && aside < (across ? 32 : 30) && deep > 0 && deep < end ? deep : 0;
    }
    // Behind a hole nothing is to be seen but the dark. How much of the light is gone for somebody so deep in there, from 0 to 1. All of it is before the
    // wall over the hole hides more of him than his cap, so he is gone as a whole.
    static double dark_in_hole(double inside) { return std::clamp(inside / 11, 0.0, 1.0); }
    // Whether nothing can grow at a place: a post of its frame stands there, which reaches out of the wall, or its leaf comes down and everybody treads
    // there who goes through it.
    bool is_bare(double at_x, double at_y) const {
        constexpr double kBeside = 3, kBefore = 10;
        const double aside = aside_of(at_x, at_y), deep = deep_of(at_x, at_y);
        return aside > -kBeside && aside < kWide + kBeside && deep > -kBefore && deep < 2 * kDeep;
    }

    // Whether they are the same way through the same wall.
    bool operator==(const Door& other) const {
        return x == other.x && y == other.y && across == other.across && down == other.down && lower == other.lower &&
            secret == other.secret;
    }
};

}  // namespace beyond
