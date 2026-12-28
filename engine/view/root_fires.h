// Bowls with fire that stand before a curtain of roots (wall_roots.h). Its roots have grown aside from the hot air over them, so in every room the eye of the game sees some of
// the wall between the flame and what could burn. A bowl that nobody has lit yet counts as well: it will burn.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/wall_frame.h"

namespace beyond {

class RootFires {
public:
    static constexpr int kMost = 2;
    // The foot of a flame, as the eye of the game sees it from the corner of the drawing of a curtain
    struct Fire {
        int x = 0, y = 0;
    };
    // Of all bowls in the picture, given as the places where their flames stand, those that matter for a curtain
    static RootFires before(const WallFrame& frame, const std::vector<WallFrame::Place>& flames);
    // All of them as one number of 28 bits, 0 if there is none, and back. Curtains with the same one look alike.
    int number() const;
    static RootFires of(int number);

    int count() const { return count_; }
    const Fire& operator[](int i) const { return fires_[i]; }

private:
    void add(const Fire& fire) { fires_[count_++] = fire; }
    Fire fires_[kMost];
    int count_ = 0;
};

// Where the roots of a curtain go to instead of straight down. What holds together goes aside together and gets narrower, so nothing is torn.
class RootWay {
public:
    static constexpr int kRows = 34;
    RootWay() = default;
    // `turned`: the curtain hangs there the other way round. `along` and `down` are those of its drawing before that (wall_roots.cpp).
    RootWay(const WallFrame& frame, const RootFires& fires, bool turned);
    bool is_straight() const { return count_ == 0; }
    // Where a place of something is that would reach from `first` to `last` along the wall
    double along(double along, double down, double first, double last) const;
    // Whether that lies right across the hot air. It has burnt long ago.
    bool is_across(double first, double last) const;

private:
    // From where to where the hot air is in each row, and nowhere if it ends before it begins
    struct Air {
        double from[kRows], to[kRows], middle;
    };
    Air airs_[RootFires::kMost];
    int count_ = 0;
};

}  // namespace beyond
