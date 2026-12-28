// The golden skull breaks as a clay pot does (pot_shards.h), but it comes apart as bone does: its face with the eyes and the nose, its crown in two plates, its jaw with the
// teeth, its back in two shells, and splinters from between those. There are three ways to cut it (shell_cuts.h), and in two of them a crack goes through one of the eyes.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <array>
#include <vector>

#include "view/shards.h"
#include "view/shell_cuts.h"

namespace beyond {

// The middle around which it turns in the air (SolidThings::corner_of), from the left end of its picture, the row of its foot and the floor
constexpr double kSkullX = 8, kSkullY = -4.9, kSkullMiddle = 3.9;

// Its pieces, as they lie in it from the place on the floor below that. They are cut before one breaks, one piece in a step, and then they are there for all skulls.
class SkullCuts {
public:
    static constexpr int kWays = 3;

    void open(bool fine);
    void clear();
    void expect() { is_expected_ = true; }  // One stands there in this step.
    bool go_on();                           // true if there was something to do
    std::vector<Shard> take(int way);       // all of its pieces

private:
    struct Way {
        std::vector<Shard> pieces;
        size_t next = 0;
        bool is_done = false;
    };
    void cut_next(int number);

    bool fine_ = true, is_expected_ = false;
    Shell shell_;                           // as long as something has to be cut
    std::array<Way, kWays> ways_;
};

}  // namespace beyond
