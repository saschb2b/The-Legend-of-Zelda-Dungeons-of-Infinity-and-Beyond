// The hand with which the painter of skins (skin_painter.h) treats a surface. Mostly that is what it is made of (matter.h). There are a few more
// for what one must be able to read and for what stays as it is drawn, and a table says which tiles have those.
#pragma once

#include <cstdint>

#include "view/matter.h"
#include "view/sheet.h"

namespace beyond {

struct Hand {
    enum Kind : uint8_t {
        kStaves = Matter::kKinds + 1,  // wood whose fibres run up and down. Those of all other wood run across
        kClear,                       // letters, signs and everything small that tells the player something: nothing is taken away, and nothing added
        kSquares,                     // every pixel stays the square that it is
        kKinds,
    };
};

// That of a tile, a Matter::Kind or one of the others. Matter::kNone for what shows more of the surface below it, which keeps its own.
uint8_t hand_of(const Sheet& sheet, uint32_t tile);

}  // namespace beyond
