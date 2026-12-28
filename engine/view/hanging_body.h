// The body of something that hangs on a wall (hangings.h, wall_pictures.h) and how it looks while it swings (swings.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/swings.h"
#include "view/vector.h"
#include "view/wall_frame.h"

namespace beyond {

class HangingBody {
public:
    static constexpr double kHeap = 14, kNothing = 1000;
    // Its corners as it hangs at rest on this wall. On one at a side things stand out only a part as far (`flat`). What is further down than `lies` lies on the
    // floor and stays there: kHeap for roots that have been cut, half way between their stumps and what lies below them (wall_roots.h).
    void hang(Swing::Kind kind, const WallFrame& frame, double flat, std::vector<Corner> corners, double lies = kNothing);
    void clear();
    size_t quads() const { return corners_.size() / 4; }
    // Adds the same corners in the same order, where they are now.
    void move(const Swing& swing, float early, std::vector<Corner>& to) const;

private:
    // Where a corner is among the places for which its way is found out: along the wall and down it. Below 0 it stays where it is.
    struct Place {
        float across = -1, low = -1;
    };
    void turn(const Swing& swing, float early, std::vector<Corner>& to) const;

    Swing::Kind kind_ = Swing::kNone;
    double flat_ = 1;
    Vector corner_, along_, down_, out_;  // of the wall, as long as one pixel of the drawing
    float first_ = 0, last_ = 0;          // where the wall begins and ends beside it
    double wide_ = 1;
    std::vector<Corner> corners_;
    std::vector<Place> places_;
};

}  // namespace beyond
