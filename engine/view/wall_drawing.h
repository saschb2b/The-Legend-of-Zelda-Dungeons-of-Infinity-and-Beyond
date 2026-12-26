// The game's drawing of a house's walls. Those have no stones of ours (wall_courses.h): their model shows the drawing itself, and that tells which tile of it is
// which piece of a wall (WallMark).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/cells.h"

namespace beyond {

class WallDrawing {
public:
    explicit WallDrawing(const CellGrid& grid) : grid_(grid) {}

    struct Place {
        int column = 0, row = 0;
    };
    // The nearest tile that shows a straight piece of a wall on this side of a room, so many tiles from its foot, with nothing before it. `at` is where that piece
    // would be. The drawing repeats every two tiles, and so does what is found. A place where all of the wall is straight comes first: there a corner finds each
    // of its rows, and they go on from one to the next. False if there is none.
    bool find(WallMark::Side side, int deep, Place& at) const;
    // Whether such a piece is there, or nothing at all is expected so far from the foot.
    bool has(WallMark::Side side, int deep, const Place& at) const;
    // Whether a corner is drawn there. One that stands out is wider than that of the model, and its tiles go on with nothing but each other.
    bool is_corner(const Place& at) const;

private:
    static constexpr int kDeep = 3, kPeriod = 2;  // tiles of the drawing, across a wall and along it
    static int first_mark(int side, int deep) { return WallMark::kStraight + (side * kDeep + kDeep - 1 - deep) * kPeriod; }
    bool is_whole(WallMark::Side side, int deep, const Place& at) const;
    const CellGrid& grid_;
};

}  // namespace beyond
