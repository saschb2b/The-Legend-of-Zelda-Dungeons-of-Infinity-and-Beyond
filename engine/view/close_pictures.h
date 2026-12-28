// What a ground is made of, for an eye close to it (all_around.h): crumbs and pebbles of earth, the pores and the lichen of stone, the grains of snow and of sand. The skin of a floor
// (ground_painter.h) has three texels for a pixel of the game, which is right from above, and far too little a few steps away. This is four times as fine, one
// picture for each matter and the same in all rooms. It goes on past its edges, and fades where a pixel of the game is no larger than a few of the screen
// (close_shaders.h). So nobody who looks from above ever sees it.
//
// A slow processor paints them for a second, and nobody waits: they are made in small steps while the game goes on (workshop.h).
#pragma once

#include <memory>

#include "core/png.h"

namespace beyond {

class ClosePicture {
public:
    enum Matter { kSoil, kStone, kSnow, kSand, kMatters };
    static constexpr int kSide = 512, kFine = 12;         // texels, and for a pixel of the game
    // Red and green say how it falls to the right and down, up to kSteep, blue how light it is, a half for as light as the floor below it, and alpha how much this is
    // something else than the rest: a pebble in earth, lichen on a stone, a crystal in snow.
    static constexpr float kSteep = 1.7f, kTone = 0.6f;   // blue goes so far to both sides

    explicit ClosePicture(Matter matter);
    ~ClosePicture();

    // The next step. Gives how long it takes on a PC, in thousandths of a millisecond, and 0 if it is done.
    float step();
    Matter matter() const { return matter_; }
    const Pixels& picture() const { return picture_; }

private:
    class Heap;
    const Matter matter_;
    std::unique_ptr<Heap> heap_;
    Pixels picture_;
    int layer_ = 0, part_ = 0;
};

}  // namespace beyond
