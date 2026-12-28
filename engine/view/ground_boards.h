// The boards of a floor: sawn by hand out of trees that had branches, nailed down long ago, and walked on since. One sees the years of the tree in each of them,
// and no two are alike. ground_looks.h asks for every texel, and ground_styles.h has the numbers that boards share with stones.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/ground_paint.h"

namespace beyond {

class Grit;
struct GroundPlan;
struct Slab;

// What a board has of its own. All places are pixels from its middle, to the right and down.
struct Board {
    static constexpr float kLongestSplit = 9.5f;
    float heart = 0, deep = 3, tapers = 0;  // The middle of its tree was so far below that line of it, so deep, and for each pixel to the right so much deeper
    float knot = 0, knot_x = 0, knot_y = 0; // half as wide as the branch that grew there. 0: none
    float nails[4][2] = {};                 // from its corners: the upper left one, the upper right one, and those below them
    float splits[2] = {}, split_y[2] = {};  // so far it has split from its left and from its right end
    float cups = 0;                         // so much higher is its middle than its edges, or lower
    float proud = 0;                        // so much further than the others it has come up over the years
    float curls[2] = {};                    // and so much its left and its right end have
};
// `roll` gives a number from 0 to 1 for each of its own
template <typename Roll>
Board saw_board(float wide, float tall, Roll&& roll) {
    const auto around = [&](int which) { return roll(which) * 2 - 1; };
    Board board;
    board.heart = 1.1f * tall * around(0);
    board.deep = 1.2f + 3.2f * roll(1);
    board.tapers = (0.035f + 0.075f * roll(2)) * (roll(3) < 0.5f ? -1.0f : 1.0f);
    constexpr float kKnotty = 0.42f, kSplit = 0.30f;
    if (roll(4) < kKnotty && wide > 7) board.knot = 0.55f + 0.65f * roll(5), board.knot_x = (wide - 5) * around(6), board.knot_y = (tall - 1.6f) * around(7);
    for (int i = 0; i < 4; i++) board.nails[i][0] = 1.7f + 0.7f * roll(8 + i), board.nails[i][1] = 1.6f + 0.8f * roll(12 + i);
    for (int i = 0; i < 2; i++) {
        if (roll(16 + i) < kSplit) board.splits[i] = 3 + (Board::kLongestSplit - 3) * roll(18 + i) * roll(20 + i), board.split_y[i] = 0.55f * tall * around(22 + i);
    }
    // Most have stayed nearly flat. Here and there one has warped, come up or let go of its nails, and there the light tells.
    constexpr float kWarped = 0.24f, kProud = 0.16f, kLoose = 0.14f;
    board.cups = roll(24) < kWarped ? (roll(25) < 0.7f ? 0.17f + 0.09f * roll(26) : -0.15f) : 0.07f * around(26);
    if (roll(27) < kProud) board.proud = 0.18f + 0.12f * roll(28);
    for (int i = 0; i < 2; i++) board.curls[i] = roll(29 + i) < kLoose ? 0.14f + 0.12f * roll(31 + i) : 0;
    return board;
}

// How one is worked at a place that lies `edge` inside of it: its colour, how light it is, and how high and how smooth the texel is
void work_board(const GroundPlace& here, const Grit& grit, bool is_fine, const Slab& slab, float edge, Paint& colour, float& bright, GroundTexel& texel);

// The broad boards along the walls of a house, which hold the ends of all the others. Where two walls meet they are cut slantwise.
class BorderBoards {
public:
    static constexpr int kLong = 46;                   // of one, in pixels
    static int shift(int line) { return line * 29 % kLong; }  // In each row and column of tiles they begin somewhere else.
    explicit BorderBoards(const GroundPlan& ground);  // It has to stay.
    ~BorderBoards();
    // What the drawing has there is painted already (shade_kerb).
    void work(const GroundPlace& here, const Grit& grit, bool is_fine, GroundTexel& texel) const;

private:
    const GroundPlan& ground_;
    std::vector<Slab> boards_;
};

}  // namespace beyond
