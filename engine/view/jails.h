// The front of a cell in the prison as a body: bars of iron on a sill of stone, below the wall itself, which goes on over them.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/modeller.h"

namespace beyond {

struct Jail {
    int tiles = 12;        // from the top of one wall to that of the other
    bool is_open = false;  // two tiles in its middle are a way through
    static constexpr int kRows = 5, kAside = 3;  // of tiles, and how many of them lie over each wall
    static constexpr double kStones = 7.4;       // nothing of its sill is that high
    static constexpr double kOver = 27.8;        // and so high is the lower side of the wall over its bars

    int half() const { return tiles / 2; }  // where the way is
};
// What it covers of the floor, from the upper left corner of its drawing. `part` is 0 or 1: both sides of the way.
struct JailFoot {
    double left, top, right, bottom;
};
JailFoot jail_foot(const Jail& jail, int part);

// In the space of its upper left tile on the floor (models.h). Its colours are those of its sill.
void build_jail(Modeller& to, const Jail& jail);

}  // namespace beyond
