// What the game lays into a floor as things of their own: belts that carry one along, buttons for feet, blocks that have sunk, and the plates from
// which one is taken elsewhere. Each is a kind of ground (GroundStyle::kPieces and after it), so the same painter makes them, all once in a row. floor_pieces.h
// lays them where they belong.
#pragma once

#include "view/ground.h"
#include "view/ground_paint.h"

namespace beyond {

struct GroundPieces {
    static constexpr int kSide = 16;                // pixels
    static constexpr int kCount = GroundStyle::kWarp - GroundStyle::kPieces + 1;
    static constexpr float kStep = 8;               // after so many pixels the pattern of a belt begins again
    static constexpr float kRing = 4.5f;            // and after so many the next ring of a warp follows, measured along both axes

    static GroundPlan plan();                       // all of them side by side
    // How far along both axes together it is to the middle of a piece from a place in it
    static float far(float x, float y) { return std::fabs(x - kSide / 2) + std::fabs(y - kSide / 2); }
};

GroundTexel shade_piece(const GroundPlace& here, uint8_t ground);

}  // namespace beyond
