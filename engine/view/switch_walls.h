// The low walls that a switch of crystal lowers into the floor and raises again: a frame of stone around a slot, and in that a block with a worn edge. They
// are as long as the game wants them, so one of them comes in several pieces, from its far end to its near one.
//
// All colours are those of its own picture, because each switch has other ones. Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/shape_maker.h"

namespace beyond {

struct SwitchWall {
    static constexpr int kSteps = 12;       // in which it rises, so that nobody sees one of them
    static constexpr double kHigh = 9;      // over the floor, when it is up
    static constexpr double kMargin = 3.3;  // from the edge of its picture to the block
    static constexpr int kFoot = 7, kJoint = 4;  // rows of the picture below the last piece, and by which each of them reaches into the one after it

    int wide = 16, rows = 16;               // of the picture of this piece
    bool first = true, last = true;         // whether it has the far end and the near one
    int raised = kSteps;

    // Both in one number, as a form keeps them (forms.h)
    static uint8_t ends(bool first, bool last) { return static_cast<uint8_t>((first ? 1 : 0) + (last ? 2 : 0)); }

    // The game has five pictures of it, from the one in the floor to the one that is up, and shows each for four steps. Between them it goes on without a
    // jump, and it is up or down in the same step as there.
    struct Rising {
        static constexpr double kUp = 4;
        double picture = 0, high = 0, until = 0;  // counted in pictures

        void begin(double now);  // one that has not been seen before
        void go_on(double now, int steps);
        int raised() const;
    };
};

void add_switch_wall(const SwitchWall& wall, const SolidPlace& place, bool fine, ShapeFaces& to);

}  // namespace beyond
