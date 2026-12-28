// How the wood of bodies in one colour has grown (modeller.h). Its fibres run along every piece, and where one is cut off, one sees the rings of its
// years. So each corner says where on its piece it is, in real lengths: along the fibres and across them, or from the middle of those rings.
//
// It says so in the place of its colour. That is the middle of one pixel, a number has more digits than this needs, and no picture of a room is 2048
// pixels wide or high. So what is left of that place after it has been divided by them is enough. body_shaders.h takes all of it apart again.
#pragma once

#include <cstdint>

#include "draw/graphics.h"
#include "view/matter.h"
#include "view/vector.h"

namespace beyond {

constexpr bool has_fibres(Matter::Kind matter) { return kSurfaces[matter].grain[1] > 0; }

// In pixels of the room. Of a cut end it is to the right of the middle of its rings, and above it.
struct WoodPlace {
    double along = 0, across = 0;
};

struct WoodGrain {
    static constexpr double kPeriod = 64;  // after so many pixels the picture of it begins again (planed_wood.h)

    // Of the four corners of a face, which have the colour of one pixel. That is a side, a cut end, or a side that still has its bark (bark_picture.h).
    static void tell(Corner* corners, const WoodPlace (&places)[4], bool cut, bool bark = false);
    static bool is_bark(const Corner& corner);
    static bool is_told(const Corner& corner);
    static WoodPlace place_of(const Corner& corner, bool& cut);
    // The same place on its piece with another pixel for its colour, so much further to the right and down
    static void move(Corner& corner, double right, double down);
    // The place of its colour alone, or what is left of it
    static Corner without(Corner corner);
};

// A piece of wood like a box, in the pixels of its model: x to the right, y down and z out.
class Timber {
public:
    enum Way : uint8_t { kRight, kDown, kOut, kBoards };  // in which its fibres run. The last one: each of its sides is of upright boards
    Timber() = default;
    // They run along the longest side of it. Those of a piece that is `upright` (kGrownUp) or like a cube never run from west to east. `axes` are the ways of its
    // model in the room, where its first corner is at `there`.
    Timber(const Vector& from, const Vector& till, const Vector (&axes)[3], bool upright, const Vector& there);
    void turn_out(const Vector& pith) { way_ = kOut, pith_[0] = pith.x, pith_[1] = pith.y; }  // it is a slice of a log
    Way way() const { return way_; }
    // Where on it the corners of a face are. True if that is an end where it is cut off.
    bool lay(const Vector (&at)[4], WoodPlace (&places)[4]) const;

private:
    double from_[3] = {}, till_[3] = {}, scale_[3] = {1, 1, 1}, pith_[3] = {};
    double more_along_ = 0, more_across_ = 0;
    int up_ = 2, level_ = 1;  // of boards: which of its ways goes up in the room, and along which those on its top lie
    Way way_ = kRight;
};

// Where in the picture a piece begins that is there in the room and has fibres in this way. Whatever lies in one line with it goes on with the same ones,
// and beside it there is another wood.
WoodPlace begins_there(const Vector& at, const Vector& way);

}  // namespace beyond
