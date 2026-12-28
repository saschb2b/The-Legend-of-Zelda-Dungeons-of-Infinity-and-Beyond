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
#include "view/solids.h"
#include "view/upper_storey.h"
#include "view/wall_fill.h"
#include "view/wall_styles.h"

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
    // Stones as those of the walls (wall_styles.h): the lip of one, its rows of lumps, pointed rocks. `style` has their courses from the foot of the piece to its top, so
    // a floor takes that of its walls, or a table of its own with the same cuts. All sizes are those of the piece as it stands, but the stones in it are so many
    // times as large as in a wall.
    struct Stones {
        WallStyle style;
        double foot = 0, high = Walls::kLowRise;  // over the crown, and how high it is from there
        double out = 0, lean = 0;                 // so far it stands out at its foot, and so far its top lies behind that
        double size = 1, light = 1;
    };
    // What a row of points makes that goes all along a wall: how high each is, and how far it stands out.
    struct Point {
        double high, out;
    };

    StoreyMason(const StoreySite& site, const UpperStorey::Run& run, std::vector<Corner>& to, const Dusk& dusk);

    bool is_north() const { return run_.side == WallFrame::kNorth; }
    // Whether one sees the places along it from the last one to the first, from the left to the right
    bool is_turned() const { return run_.side == WallFrame::kWest || run_.side == WallFrame::kSouth; }
    double right_of(double place) const { return is_turned() ? -place : place; }  // of a place in the room
    // The same place, but a little into the other wall where that is a corner between two. What lies back a little ends there, so that no gap is left.
    double into_corner(double place) const {
        constexpr double kInto = 1.5;
        return place == run_.from && run_.begins > 0 ? place - kInto : place == run_.to && run_.ends > 0 ? place + kInto : place;
    }
    double left_end(double from, double to) const { return right_of(is_turned() ? to : from); }  // of what goes from one to the other
    double top() const { return UpperStorey::kHigh - crown_; }  // where nobody looks any more
    double floor() const { return floor_ - crown_; }            // of the room
    Modeller at(double light) const;
    Paint stone(int tone, double light = 1) const;  // of the wall below, from the dark of its joints (0) to its lightest (4)
    // The one stone of that wall. It gets paler where it looks up, so no edge of it has to be painted (own_paint). `dice`: in one of the tints that single stones have
    Paint own_stone(double light = 1, double dice = 0) const;
    // What shines by itself: a pane with somebody behind it, a vein, a coal. It has no light from anywhere and gives none, so whoever wants that lays it around
    // it (Modeller::gleam). The colour says how bright it is, and it is the same in a dark room.
    static Paint glow(PaintBox::Colour colour) { return painted(colour, Matter::kFire, 1, 1); }
    // The same with a brightness of its own, up to 1. That gets less towards the top as all light does, may be another one in each corner (`darken`), and beats as the
    // floor has it (Hall::glow).
    static Paint glow(PaintBox::Colour colour, double strong) {
        Paint paint = painted(colour, Matter::kFire, strong, 1);
        paint.flags = kBeats;
        return paint;
    }
    // And this keeps the brightness of its corners at any time, also where the floor has a beat: the day behind an opening.
    static Paint steady_glow(PaintBox::Colour colour, double strong) {
        Paint paint = glow(colour, strong);
        paint.flags |= kSteady;
        return paint;
    }
    // The light of what beats on the stone beside it, on all faces that were added since `first`: `much(place, facing)` says how much of it gets to a place that faces
    // this way, both in the ways of this wall, from 0 to 1. A corner keeps that where wood has its grain, so this is nothing for wood, and stone that is smooth
    // (wall_paint) is rough where any of that light gets.
    template <typename Much>
    void lit(size_t first, Much&& much) const {
        for (size_t i = first; i + 3 < to_.size(); i += 4) {
            double much_there[4];
            for (size_t j = 0; j < 4; j++) much_there[j] = much(place_of(to_[i + j]), facing_of(to_[i + j]));
            keep_light(&to_[i], much_there);
        }
    }

    // Where the wall ends in a corner both of these meet the same of the other wall there, however far out or back they are.
    void flat(double from, double to, double low, double high, double out, const Paint& paint) const;
    // From `low` up to `high`. There is less light at both ends, where something stands before them, and in the uppermost course, over which something hangs.
    void courses(double from, double to, double low, double high, double out, const Paint& paint, const Blocks& blocks) const;
    void stones(const Stones& row, double from, double to) const;  // storey_stones.cpp
    // Goes all along the wall, in pieces from one of these places to the next. Where two walls meet both end in the line between them.
    void moulding(const std::vector<Point>& points, const std::vector<double>& places, const Paint& paint) const;
    // Of a wall at a side: its foot where the wall below ends, and in the south, where that is not cut into the stone, what comes after it: nothing but the dark, or for a storey
    // that has light up to its top so much of that, which gets lost on the way
    void finish(double light = 0) const;
    // Where no wall lies below it, the light on all that was added since `first` gets lost on the way from the last one: one looks down into a shaft there.
    void lose_in_gaps(size_t first) const;

protected:
    double meets(double place, double out) const;  // where what stands so far out ends, if that place is an end of the wall
    // Along a wall, from the north to the south
    struct Stretch {
        double from, to;
    };
    std::vector<Stretch> gaps() const;  // where the wall below ends and one sees the foot of this one

    const StoreySite& site_;
    const UpperStorey::Run& run_;
    std::vector<Corner>& to_;

private:
    Vector place_of(const Corner& corner) const;
    Vector facing_of(const Corner& corner) const;
    static void keep_light(Corner* corners, const double (&much)[4]);
    bool stands_on(const WallFill::Place& stone) const;
    void foot(const Stretch& gap) const;
    void foot(const WallFill::Place& place) const;
    void face(double from, double to, double low, double high, double out, const Paint& paint) const;

    const Dusk dusk_;
    const double floor_, crown_;
    const WallFill fill_;
};

// Where a bay begins and where the last one ends, and both ends of the wall
std::vector<double> ends_of(const UpperStorey::Run& run, const std::vector<UpperStorey::Bay>& bays);

}  // namespace beyond
