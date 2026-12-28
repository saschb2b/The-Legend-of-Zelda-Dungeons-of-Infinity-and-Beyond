// What has fallen from the trees (leaf_fall.h) on what one walks on: leaves of autumn, each with its rib and a side that the light meets first, and petals of spring. Where there are many
// they lie over each other, on older ones that are earth already. They are painted on the ground like all else that lies there (ground_litter.h), so none of them floats, and nobody takes
// one for something to pick up.
#pragma once

#include <cstdint>
#include <vector>

#include "view/ground.h"
#include "view/ground_paint.h"

namespace beyond {

class GroundLeaves {
public:
    GroundLeaves(const GroundPlan& ground, int fine);  // The plan has to stay, and to have some. So many texels lie side by side in a pixel.
    bool step();                                       // scatters some of them. False if nothing was left to do
    void find_row(int y, int begin, int end);          // of a row of texels, from one tile to another
    void lay(const GroundPlace& here, GroundTexel& texel) const;

private:
    enum Shape : uint8_t { kPointed, kLobed, kRound, kPetal };
    struct Leaf {
        float x = 0, y = 0;                            // its middle, in pixels of the room
        float across = 1, down = 0;                    // the way it points, of length 1
        float half = 1, wide = 1;                      // half of its length and of its width
        float own = 0;                                 // from 0 to 1, another number for each
        Shape shape = kPointed;
        Paint colour;
    };
    // All that lies over one texel, the last one over the others
    struct Cover {
        float red = 0, green = 0, blue = 0, much = 0;  // `much` is how much of the ground they hide, and the colours are as much less
        float high = 0, light = 1;                     // `light` is what their shadows leave of the light on the ground.
        float heap = 0;                                // how thick they lie around it
    };
    static float inside(const Leaf& leaf, float along, float aside);
    void drop(int column, int row);
    void paint(const Leaf& leaf, float at_y, int from, int to);

    const GroundPlan& ground_;
    const LeafFall& fall_;
    const int fine_, across_, down_;                   // cells in a row, and rows of them
    std::vector<Leaf> leaves_;                         // from the uppermost row of cells to the lowest one
    std::vector<size_t> first_;                        // Where those of each row begin, and at last their end
    std::vector<Cover> row_;                           // of every texel in the row in hand
};

}  // namespace beyond
