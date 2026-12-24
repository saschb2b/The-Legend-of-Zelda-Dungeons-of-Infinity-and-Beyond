// Every stone of a wall, every board and every tile of a roof has a tone of its own, and leans a little to some side. And where a surface is
// larger than that, the years have left soft stains on it. In the game's drawings all of it is the same tile again and again, and that is what
// makes a wall look printed. Two tables that look the same stay the same, and nobody has spilled anything on them.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "view/thing_tiles.h"

namespace beyond {

class OwnTones {
public:
    static constexpr uint8_t kSame = 128;  // twice that is twice as bright

    OwnTones();
    // Where a picture is from: the number of a room, and how many pixels away from its corner it begins. Or it shows these things.
    struct Origin {
        int number = 0, left = 0, top = 0;
        const ThingTiles* things = nullptr;
    };
    // Finds the parts of a picture by what is thin between them: `seams` comes from Outlines, and `hands` says what everything is made of.
    // `tones` gets how bright every pixel is compared with the drawing.
    void find(const std::vector<uint8_t>& seams, const std::vector<uint8_t>& hands, int width, const Origin& origin, std::vector<uint8_t>& tones);

private:
    static constexpr int kStains = 128;    // pixels after which they begin again

    std::vector<int8_t> stains_;           // how much brighter or darker, for a whole tone 100
    // Pixels of a part beside each other. The first of all runs that touch each other stands for the part.
    struct Run {
        int line, from, to, first;
    };
    int first_of(int run);

    std::vector<Run> runs_;
    std::vector<int> owners_;              // of every pixel: 1 + the run that it belongs to, 0 for a seam, or kFree
    std::vector<uint32_t> left_, late_;    // places that have no part yet, and what has just found one
};

}  // namespace beyond
