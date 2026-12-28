// Grows the shadow of a bough as it lies on the ground: itself, twigs on it, and leaves on both. All of them are pointed at both ends (kBoughFragment). A whole crown
// is made of these (boughs.h), and so is what hangs before an opening in a wall (leaf_shade.h).
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/chance.h"

namespace beyond {

class BoughGrower {
public:
    struct Point {
        float x, y;
    };
    // How a tree grows, all in parts of the length of a bough or from 0 to 1, but the twigs in pixels.
    struct Habit {
        float twigs_from, twigs_often, shortest, longest;
        float bare, leafy;  // so much of a bough that has twigs is bare at its beginning, and so many leaves there are of those that it has room for
        float large = 1, apart = 7;  // its leaves, as a part of those of an oak, and pixels from one pair of them to the next
        float thin = 1.1f, edge = 9; // no bough gets thinner, half of it, and pixels of the soft edge of all of it, at most kSoftest of half of it
    };

    BoughGrower(std::vector<Corner>& corners, const Habit& habit) : corners_(corners), habit_(habit) {}

    // From a place on that way. `thick` is half of what it is where it begins.
    void bough(Point at, float angle, float length, float thick, bool has_twigs);
    void leaf(const Point& stem, float angle, float size = 1);
    Dice& dice() { return dice_; }

    static constexpr float kSoftest = 0.60f;

private:
    void add(const Point& middle, float angle, float length, float wide);

    std::vector<Corner>& corners_;
    const Habit habit_;
    Dice dice_;
};

}  // namespace beyond
