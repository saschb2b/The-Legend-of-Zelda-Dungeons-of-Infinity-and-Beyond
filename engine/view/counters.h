// The counters of shops and taverns: a chest of brown wood whose front has a row of raised panels, and over its top a heavy cloth of dark red with
// a braid of rose along its ends. The level lays them from tiles, and the drawing of each says where the cloth ends there. So they go around corners,
// and into walls and hearths.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/cells.h"
#include "view/modeller.h"
#include "view/props.h"

namespace beyond {

class PropBuilder;

struct CounterTile {
    enum Side : uint8_t { kNorth = 1, kEast = 2, kSouth = 4, kWest = 8 };
    enum Part : uint8_t { kNothing, kTop, kFront };
    Part part = kNothing;
    uint8_t ends = 0;    // the sides at which the cloth ends, or the chest,
    uint8_t corner = 0;  // or the two between which a corner of the floor reaches up to it,
    uint8_t seam = 0;    // and the one at which its leaf begins (counter_leaf.h)
};
CounterTile counter_tile(int tile);  // of the sheet

constexpr double kCounterHigh = kTile * kPropRise;
// The body of one tile. The top goes from its upper left corner on the floor to the lower right one, and the front stands at 0 and goes to the north.
// What stands out further than what lies beside it comes after that of all tiles of the row, or the next tile would cover its end.
void add_counter_top(Modeller& to, const CounterTile& tile);
void add_counter_braid(Modeller& to, const CounterTile& tile);
void add_counter_back(Modeller& to, const CounterTile& tile);
void add_counter_front(Modeller& to, const CounterTile& tile);

// Builds all of them, and says in `props` which tiles are theirs.
void build_counters(PropBuilder& builder, Props& props, bool fine);

}  // namespace beyond
