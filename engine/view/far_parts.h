// Where the picture of what is far away has what, in pixels of the game (made by tools/place_far.py).
#pragma once

#include "draw/graphics.h"

namespace beyond::far_parts {

constexpr int kWidth = 512, kHeight = 256, kFine = 2;  // so many pixels are one of the game
constexpr Area kPlain{8, 4, 96, 48};
constexpr Area kWorn{120, 4, 96, 48};
constexpr Area kOne{232, 4, 96, 48};
constexpr Area kTwo{8, 60, 96, 48};
constexpr Area kSlits{120, 60, 96, 48};
constexpr Area kBand{232, 60, 96, 48};
constexpr Area kArcade{8, 116, 96, 48};
constexpr Area kHall{120, 116, 96, 48};
constexpr Area kBandOne{232, 116, 96, 48};
constexpr Area kBattlements{352, 12, 96, 14};
constexpr Area kRing{352, 40, 96, 14};
constexpr Area kSlates{8, 180, 56, 56};
constexpr Area kArch{88, 180, 48, 40};
constexpr Area kLitWindow{160, 180, 25, 30};
constexpr Area kLitHall{200, 180, 32, 50};

// The windows that are painted into the walls: which wall, and where their panes are in it
struct Window {
    const Area* wall;
    float x, y, width, height;
};
constexpr Window kWindows[] = {
    {&kOne, 19, 18, 7, 12},
    {&kTwo, 14, 18, 7, 12},
    {&kTwo, 60, 18, 7, 12},
    {&kHall, 11, 11, 10, 29},
    {&kHall, 43, 11, 10, 29},
    {&kHall, 75, 11, 10, 29},
    {&kBandOne, 66, 20, 7, 12},
};

}  // namespace beyond::far_parts
