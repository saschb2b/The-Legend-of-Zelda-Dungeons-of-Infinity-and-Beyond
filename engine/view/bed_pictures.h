// The bed of water and the light on it: the right half of the picture with the fine structures (made_pictures.h), four parts as wide as they are high.
//
// Only water needs them, and a slow processor paints them for seconds. So nobody waits: they are made in small steps while the game goes on (workshop.h),
// and until they are done there is a bed of plain sand in their place, with the same light everywhere.
//
// The first part is that bed: ripples of sand with stones on them, which go on at the other side. Red is the light of the upper left on them, a half of what
// fits in a byte where it is flat, green says where a stone is, blue how light that is, and alpha how high it all lies.
//
// In the others lies the net that the sun throws on a bed through small waves: a loop of 36 pictures, each half as wide and high as a part, in which it goes on
// at the other side as well. Twelve places have three of them, one after the other in red, green and blue, and in alpha the first one of the next place. So one
// read finds any two that follow each other. A quarter of a byte is the light on a bed without waves.
#pragma once

#include <memory>

#include "core/png.h"

namespace beyond {

class BedPictures {
public:
    static constexpr int kParts = 4;
    static constexpr int kPictures = 36, kPlaces = kPictures / 3;  // of the net

    BedPictures();
    ~BedPictures();

    // The next step. Gives how long it takes on a PC, in thousandths of a millisecond, and 0 if they are done.
    float step();
    const Pixels& picture() const { return picture_; }

    // What lies in their place before, from this column on.
    static void lay_plain(Pixels& picture, int left);

private:
    class Bed;
    class Net;
    Pixels picture_;
    std::unique_ptr<Bed> bed_;
    std::unique_ptr<Net> net_;
};

}  // namespace beyond
