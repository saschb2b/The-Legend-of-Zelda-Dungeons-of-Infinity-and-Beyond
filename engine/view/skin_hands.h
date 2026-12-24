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
        kBand,                        // iron around it, which is dark and stands out, whatever its drawing shows
        kClear,                       // letters, signs and everything small that tells the player something: nothing is taken away, and nothing added
        kShelf,                       // small things on a shelf. The dark between them is no line, but the shade in there
        kRocks,                       // and so it is where rocks lie upon each other
        kSquares,                     // every pixel stays the square that it is
        kGround,                      // what one walks on. It has a skin of its own (ground_painter.h)
        kKinds,
    };
};

// That of a tile, a Matter::Kind or one of the others. Matter::kNone for what shows more of the surface below it, which keeps its own.
uint8_t hand_of(const Sheet& sheet, uint32_t tile);
// Which of its pixels show iron bands instead, a bit for each of them, row by row. The drawings of barrels only have a light stroke there.
uint64_t bands_of(uint32_t tile);

}  // namespace beyond
