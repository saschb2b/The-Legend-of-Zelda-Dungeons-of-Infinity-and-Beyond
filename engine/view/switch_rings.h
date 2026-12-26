// Where the low walls are that a switch of crystal lowers and raises (switch_walls.h). The game has a whole ring of them, with its corners and sides, as one
// object.
#pragma once

#include "script/instance.h"
#include "script/names.h"
#include "view/read.h"

namespace beyond {

class SwitchRing {
public:
    explicit SwitchRing(Names& names);

    // Which of its pictures the game shows: 0 in the floor, 4 when it is up.
    double picture(Instance& ring) const { return read(ring, picture_); }
    // Calls `part(x, y, wide, deep)` for each corner and each side, with its far left corner.
    template <typename Part>
    void each(Instance& ring, Part&& part) const {
        constexpr int kSide = 16;
        const double sides[2] = {read(ring, x1_), read(ring, x2_) - kSide + 1}, ends[2] = {read(ring, y1_), read(ring, y2_) - kSide + 1};
        for (int i = 0; i < 4; i++) {
            if (read(ring, corners_[i]) > 0.5) part(sides[i % 2], ends[i / 2], kSide, kSide);
        }
        for (int i = 0; i < 4; i++) {
            if (read(ring, segments_[i]) <= 0.5) continue;
            const double start = read(ring, starts_[i]), length = read(ring, lengths_[i]);
            if (i < 2) part(sides[i], start, kSide, length);
            else part(start, ends[i - 2], length, kSide);
        }
    }

private:
    static double read(Instance& ring, Name name) { return read_number(ring.find(name), 0); }

    const Name picture_, x1_, y1_, x2_, y2_;
    const Name corners_[4], segments_[4], starts_[4], lengths_[4];
};

}  // namespace beyond
