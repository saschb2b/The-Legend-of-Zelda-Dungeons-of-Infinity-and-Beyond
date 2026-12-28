// The four colours that the pieces of the golden skull show (skull_shards.h), side by side in the graphics chip. As the pictures of clay pots (pot_pictures.h) they are
// painted here, and have a skin that says how much they shine.
#pragma once

#include "draw/graphics.h"
#include "view/fitting.h"

namespace beyond {

class BonePicture {
public:
    explicit BonePicture(Graphics& graphics) : graphics_(graphics) {}
    void close();

    // Tells the present shader where it lies, as PotPictures::put does. Gives its texture, which is there from the first time on.
    int put(bool full, const Density& density);

    enum Shows { kGolden, kHollow, kRaw, kBroken, kFields };  // what is left of its outside, its eyes and the hole of its nose, its inner side, and where it is broken
    static constexpr int kField = 4;                          // so many texels each of them is wide and high
    static constexpr double across_of(Shows what) { return (static_cast<int>(what) + 0.5) * kField; }  // Its middle is there,
    static constexpr double kDown = kField / 2.0;                                                      // and that of all of them so far down.

private:
    Graphics& graphics_;
    bool full_ = true;
    int colours_ = 0, skin_ = 0;
};

}  // namespace beyond
