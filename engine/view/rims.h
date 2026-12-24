// The ring of stones around the hole that the pipes of the sewers lead into. The floor within it stays the game's drawing, with the wall of a
// shaft.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/modeller.h"

namespace beyond {

struct RimTile {
    enum Column : uint8_t { kLeft, kBetween, kRight };
    enum Row : uint8_t { kTop, kSide, kBottom };
    static constexpr int kColumns = 3, kRows = 3;
    Column column = kLeft;
    Row row = kTop;

    int number() const { return row * kColumns + column; }
    static RimTile of_number(int number) { return {static_cast<Column>(number % kColumns), static_cast<Row>(number / kColumns)}; }
};

// In the space of its tile on the floor (models.h), whose drawing has its colours.
void build_rim(Modeller& to, const RimTile& tile, int seed);

}  // namespace beyond
