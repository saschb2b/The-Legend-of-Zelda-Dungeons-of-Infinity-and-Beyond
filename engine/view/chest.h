// Chests as bodies: a box with bands of metal around it and a round lid that turns back on its hinge. The game only has two pictures of
// each, one shut and one open. At Christmas they are presents. Their colours are those of these pictures, painted finely here.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>

#include "core/png.h"
#include "view/shape_maker.h"

namespace beyond {

struct ChestKind {
    // All colours of chests, each from light to dark. The gleam runs from white to gold.
    enum Paint : uint8_t { kRed, kGold, kGleam, kSilver, kIron, kVelvet, kBoard, kGreen, kScarlet, kPaints };
    const char* sprite;             // the game's
    uint8_t wide, deep, high;       // pixels. With the lid shut it is so high
    Paint panel, band, rim;         // what its bands hold together, they themselves, and the edge that is seen when it is open
    bool is_present = false;        // wrapped in paper: the lid is flat
    Paint bow = kPaints;            // that is tied on it. kPaints: none
};
constexpr int kChestKinds = 6;
extern const ChestKind kChestTable[kChestKinds];

// Adds one whose picture stands at 0, 0. `open` goes from 0 to 1, where the lid leans back. The corners carry places on the picture below.
void add_chest(const ChestKind& kind, double open, ShapeFaces& to);

// The opening of the box, inside of its round rim, for what comes out of there: from the lower left corner of its picture, `high` over the floor and down
// to `floor`.
struct ChestMouth {
    double left = 0, right = 0, back = 0, front = 0, high = 0, floor = 0;
};
ChestMouth mouth_of(const ChestKind& kind);

// A patch for each paint, side by side. The light end is above.
constexpr int kChestPatch = 16, kChestPaintWide = kChestPatch * ChestKind::kPaints, kChestPaintTall = 32;
Pixels paint_chests();

}  // namespace beyond
