// What hangs on the walls of a dungeon and stands out from them: banners, shields, faces, pipes. The game draws each of them as seen from
// the front, and here is written for every two by two pixels of such a drawing how far they come forward.
//
// Plain data, so it can be tested by itself.
#pragma once

#include <cstdint>

#include "view/matter.h"

namespace beyond {

struct Carving {
    enum Fold : uint8_t { kWhole, kMirrored, kRepeated };  // the right half is given, or the left one turned around, or that once more
    static constexpr int kCell = 2;             // pixels
    static constexpr double kStep = 0.7;        // pixels that one more in `heights` stands out further
    static constexpr int kNothing = -1;

    uint8_t columns = 0, rows = 0;              // cells of the whole drawing
    Fold fold = kWhole;
    // Row by row. '.': nothing, one sees the wall. '0' to '9': heights of what is made of `own`. 'A' to 'J': the same heights of `other`.
    const char* heights = nullptr;
    Matter::Kind own = Matter::kStone, other = Matter::kStone;
    uint8_t flags = 0;                          // BodyFlag for the other
    uint8_t cap = 0;                            // so many of its first rows are its level top, and the others hang below the wall's edge
    bool outlined = false;                      // the sides of the other are as dark as the line around it
    uint8_t plain_along = 0, plain_down = 0;    // what is made of `own` has only the colour of this pixel of the drawing. 0: all its colours

    int height(int column, int row) const;      // kNothing outside
    bool is_other(int column, int row) const;

private:
    char at(int column, int row) const;
};

// The decoration of a wall, one of two styles for every kind of floor in the order of the sheet. nullptr: it stays flat.
constexpr int kFloorKinds = 12, kMuralStyles = 2;
// Some drawings have far lighter stones for what is built into their walls than for the walls: for doors, pillars, rails and borders. So much of
// the light is left to those, for otherwise they would be brighter than all that matters in the room.
constexpr double kQuiet[kFloorKinds] = {0.50, 0.68, 0.58, 0.60, 0.74, 0.80, 0.66, 0.72, 0.74, 0.90, 0.74, 0.68};
// Kinds whose pillars, frames, rails and borders are cut from the same stone as their walls (wall_paint in paint_box.h)
constexpr bool kOfTheWall[kFloorKinds] = {true, true, true, false, true, false, false, true, true, false, false, true};
const Carving* find_mural(int kind, int style);

}  // namespace beyond
