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
    bool veiled = false;       // vines hang over it that nobody has cut. Only an eye that would go through it behind the player asks for that
    // These change without the walls:
    Status status = kOpen;
    bool lit = false;          // there is light in the next room
    int id = -1;               // the game's own number for it
    bool hole = false;         // blown into the castle's wall: it has no frame, and its picture shows all of it

    bool vaulted = false;  // the high passage between halls as seen from inside
    int beyond = -1;       // room at its other end, if known
    int gate = 0;          // width of its model in this room, chosen once with the furniture. Zero for the ordinary drawing
    double scale() const { return gate ? static_cast<double>(gate) / kWide : 1; }

    double length() const { return lower ? 128 : 80; }  // from this room to the next. Walls are eight tiles deep where the way is on the lower floor
    // Of the way between the two rooms. Both of their doors have the same.
    struct Middle {
        double x, y;
    };
    Middle middle() const {
        const double half = length() / 2;
        return {across ? x + (across > 0 ? half : kDeep - half) : x + kWide / 2, across ? y + kWide / 2 : y + (down > 0 ? half : kDeep - half)};
    }
    // A place as one sees it who stands in the room and looks at the door: how far from the left end of its frame, and how deep in the wall
    double aside_of(double at_x, double at_y) const { return across ? at_y - y : at_x - x; }
    double deep_of(double at_x, double at_y) const { return across > 0 ? at_x - x : across < 0 ? x + kDeep - at_x : down > 0 ? at_y - y : y + kDeep - at_y; }
    // How deep in the way through the wall a place is. 0 if it is not in there. Where nobody has found the way it is still a wall, and an arrow in it looks as
    // in any other.
    double inside(double at_x, double at_y) const {
        if (status == kSecret) return 0;
        const double aside = aside_of(at_x, at_y), deep = deep_of(at_x, at_y);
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

    // Whether somebody so deep in there stands before the wall that it looks like. Whoever is deeper goes through one that only seems to be there.
    bool is_wall_at(double deep) const { return secret && deep < 10; }

    // Whether they are the same way through the same wall.
    bool operator==(const Door& other) const {
        return x == other.x && y == other.y && across == other.across && down == other.down && lower == other.lower &&
            secret == other.secret && veiled == other.veiled && vaulted == other.vaulted;
    }
};

}  // namespace beyond
