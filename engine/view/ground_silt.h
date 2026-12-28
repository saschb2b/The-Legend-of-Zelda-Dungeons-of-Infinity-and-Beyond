// The silt of the sewers. The game draws it with three tones in a pattern of 16 x 16 pixels that repeats: low ridges that run slantwise in waves, and
// between them pebbles and grains. Here water has laid it: everything lies where it is drawn, but no ridge and no pebble is like the next one.
#pragma once

#include <cstdint>
#include <vector>

#include "view/ground_paint.h"

namespace beyond {

struct Silt {
    float high = 0;                      // pixels
    float light = 0;                     // from -1 to 1: how much of the drawing's light or shade falls there
    float wet = 0;                       // water stands beside a ridge
    float stone = 0, own = 0;            // how much of a pebble there is, and which one, from 0 to 1
};

class GroundSilt {
public:
    GroundSilt();
    Silt at(const GroundPlace& here, int phase) const;  // GroundPlan::Kind

private:
    static constexpr int kSide = 16, kDrawn = 8;        // pixels of the pattern, and pebbles in it
    static constexpr int kPatterns = 32;                // so many of it differ. Then the first one comes again, further on than one sees
    // Turned over beforehand, as every texel asks for one or two
    struct Pebble {
        float across_x = 0, down_x = 0, x = 0, across_y = 0, down_y = 0, y = 0;  // where in it something lies, 1 at its edge: from the pixels to where it is drawn
        float high = 0, own = 0;
    };
    struct Near {
        float across, down;              // from where it is drawn,
        int which;                       // and which pebble it is
    };
    // Of all copies of a pebble the nearest: in a pixel of its own pattern, or of the next one
    static Near nearest(int i, float in_x, float in_y, int pattern);
    static int pattern_at(int column, int row) { return (column + 11 * row) & (kPatterns - 1); }

    std::vector<Pebble> pebbles_;        // of one pattern after the other
    std::vector<uint8_t> near_;          // for each pixel of these patterns, which of them one sees there: a bit for each
};

}  // namespace beyond
