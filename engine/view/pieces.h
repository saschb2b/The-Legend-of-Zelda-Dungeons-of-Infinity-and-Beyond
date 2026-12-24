// Whole pieces of furniture and small things, as they stand in the game's sheet of tiles, and what they look like in space (solids.h). All
// numbers of their pictures are in pixels from the upper left tile.
#pragma once

#include <cstdint>

#include "view/solids.h"
#include "view/thing_shapes.h"

namespace beyond {

struct Piece {
    static constexpr int kMostParts = 4;
    uint8_t left = 0, top = 0, width = 0, height = 0;  // tiles
    Solid parts[kMostParts];
    uint8_t below = 0;  // its rows from the third on are somewhere else: in this column, beside the first ones
    bool step = false;  // Link climbs it, so whatever is there stands on it
    ThingShape shape = ThingShape::kNone;  // what it looks like, instead of these parts
    uint8_t under = 0;     // rows between its picture and the ground: it lies on others
    bool doubled = false;  // the room has its mirrored picture right beside it, and both are one body

    int count_parts() const {
        int count = 0;
        while (count < kMostParts && parts[count].right) count++;
        return count;
    }
    // Whether it stands in the rooms of a dungeon, four to each kind of them. Those are laid either way round.
    bool is_furniture() const { return left >= 116 && left < 132 && top >= 4 && top < 76; }
    // The tile of the sheet that shows one of its own, counted row by row.
    int tile(int at) const;
};
constexpr int kPieceCount = 134;
extern const Piece kPieceTable[kPieceCount];

// What stands on furniture and on the floor, by the upper left tile of its picture. All of it has bodies of its own (furniture.h). The part says
// where the picture has its foot.
struct Upon {
    uint8_t left = 0, top = 0, width = 0, height = 0;
    Solid part;
};
constexpr int kUpons = 29;
extern const Upon kUponTable[kUpons];

// Crystals and mushrooms of the mines: the tile on which one stands, and its picture as seen from that tile's corner. What they look like is in
// crystals.h and in growth.h.
struct Small {
    static constexpr int kLeft = 119, kTop = 80, kWidth = 17, kHeight = 4;  // the part of the sheet where they are
    static constexpr int kMushrooms = 128;  // the first column of those
    uint8_t column = 0, row = 0;
    int8_t left = 0, top = 0, right = 0, bottom = 0;
    bool is_mushroom() const { return column >= kMushrooms; }  // which the meadow has (meadow.h)
    int tile() const;                                          // of the sheet
    static bool is_crystal(uint32_t tile);                     // whether that shows one, or a part of it
};
constexpr int kSmalls = 45;
extern const Small kSmallTable[kSmalls];

}  // namespace beyond
