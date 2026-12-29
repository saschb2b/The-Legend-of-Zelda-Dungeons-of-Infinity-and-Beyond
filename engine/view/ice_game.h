// A picture of the arcade table. Only the script moves the disc.
#pragma once

#include <vector>

#include "draw/drawing.h"
#include "view/vector.h"

namespace beyond {

class World;

struct IceGame {
    struct Block {
        Vector at, hand;
        int colour = 0;
    };
    explicit IceGame(const Game& game);
    void follow(World& world, const Drawing& drawing);

    int table = 0, left = 0, right = 0;
    Vector middle, disc, pupil;
    Drawing::Picture slab;
    std::vector<Block> blocks;
    std::vector<Vector> track;

private:
    int furniture_, game_, picture_, hero_;
};

}  // namespace beyond
