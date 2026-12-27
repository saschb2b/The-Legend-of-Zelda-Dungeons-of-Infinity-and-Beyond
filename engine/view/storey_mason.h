// What the upper storeys of all floors are put together with (upper_storey.h): stones in courses, mouldings that go around the corners of a room, the foot of a wall
// where there is none below it, and light that gets less towards the top. Each floor has its own sizes for them.
//
// Along a wall everything has the ways of its Modeller: x to the right as one sees that wall from the room, y out of it, and z up from the crown of the wall
// below. `from` and `to` are places in the room instead: columns of a wall in the north, and rows of one at a side.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/upper_storey.h"

namespace beyond {

class StoreyMason {
public:
    using Paint = Modeller::Paint;
    // So much less light there is for every pixel further up and for every pixel into a niche, and so much is left of it anywhere.
    struct Dusk {
        double up = 0.0058, in = 0.035, least = 0.05;
    };
    // Of the wall below, as large as in the game's drawing: the blocks of one course, the joints beside them, and the worn edge on top of each, which takes the light
    struct Blocks {
        double wide = 25.5, tall = 11.8, joint = 0.26, edge = 0.75, worn = 0.5;
    };
    // What a row of points makes that goes all along a wall: how high each is, and how far it stands out.
    struct Point {
        double high, out;
    };

    StoreyMason(const StoreySite& site, const UpperStorey::Run& run, std::vector<Corner>& to, const Dusk& dusk);

    bool is_north() const { return run_.side == WallFrame::kNorth; }
    double right_of(double place) const { return run_.side == WallFrame::kWest ? -place : place; }  // of a place in the room
    double left_end(double from, double to) const { return right_of(run_.side == WallFrame::kWest ? to : from); }  // of what goes from one to the other
    double top() const { return UpperStorey::kHigh - crown_; }  // where nobody looks any more
    double floor() const { return floor_ - crown_; }            // of the room
    Modeller at(double light) const;
    Paint stone(int tone, double light = 1) const;  // of the wall below, from the dark of its joints (0) to its lightest (4)
    // What shines by itself: a pane with somebody behind it, a vein, a coal. It has no light from anywhere and gives none, so whoever wants that lays it around
    // it (Modeller::gleam). The colour says how bright it is, and it is the same in a dark room.
    static Paint glow(PaintBox::Colour colour) { return painted(colour, Matter::kFire, 1, 1); }

    // Where the wall ends in a corner both of these meet the same of the other wall there, however far out or back they are.
    void flat(double from, double to, double low, double high, double out, const Paint& paint) const;
    // From `low` up to `high`. There is less light at both ends, where something stands before them, and in the uppermost course, over which something hangs.
    void courses(double from, double to, double low, double high, double out, const Paint& paint, const Blocks& blocks) const;
    // Goes all along the wall, in pieces from one of these places to the next. Where two walls meet both end in the line between them.
    void moulding(const std::vector<Point>& points, const std::vector<double>& places, const Paint& paint) const;
    // Of a wall at a side: its foot where the wall below ends, and in the south, where that is not cut into the stone, nothing but the dark
    void finish() const;

protected:
    const StoreySite& site_;
    const UpperStorey::Run& run_;
    std::vector<Corner>& to_;

private:
    // Along a wall, from the north to the south
    struct Stretch {
        double from, to;
    };
    std::vector<Stretch> gaps() const;
    void foot(const Stretch& gap) const;
    void face(double from, double to, double low, double high, double out, const Paint& paint) const;
    double meets(double place, double out) const;

    const Dusk dusk_;
    const double floor_, crown_;
};

// Where a bay begins and where the last one ends, and both ends of the wall
std::vector<double> ends_of(const UpperStorey::Run& run, const std::vector<UpperStorey::Bay>& bays);

}  // namespace beyond
