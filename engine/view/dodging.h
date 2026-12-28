// To which side the eye behind the player goes around what hides him, or will do so in a few steps: a pillar, a statue, the trunk of a tree. The scripts turn it
// (NovaHD_Dodge). What cannot be avoided gets thin (thinning.h).
#pragma once

#include <vector>

namespace beyond {

class Dodging {
public:
    struct Box {
        double left, top, right, bottom, low, high;
    };
    // He stands there and walks so far in a step. The eye looks that way, 0 to the north and 90 to the east, from so far behind him, and what it sees him by
    // rises by so much on every pixel of the way to it.
    struct Walk {
        double x = 0, y = 0, floor = 0, across = 0, down = 0, turn = 0, away = 0, rises = 0;
    };
    static constexpr double kReach = 70;  // So far around him and the eye something matters.
    void begin() { boxes_.clear(); }
    void add(const Box& box) { boxes_.push_back(box); }  // what stands there and never moves
    void update(const Walk& walk);
    // So many degrees to the right, or to the left below 0. Less of them for what is only on its way
    double degrees() const { return degrees_; }

private:
    struct Sides {
        double left, right;  // so far it has to turn to each until it sees him. More than kMost if it cannot
    };
    bool is_hidden(const Walk& walk, double steps, Sides& sides);

    struct Part {
        double from, to;  // of all ways around him, in degrees from the one to the eye
    };
    std::vector<Box> boxes_;
    std::vector<Part> parts_;
    double degrees_ = 0;
    int side_ = 0;  // on which it goes around already
};

}  // namespace beyond
