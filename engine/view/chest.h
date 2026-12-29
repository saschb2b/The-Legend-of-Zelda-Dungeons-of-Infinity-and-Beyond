// Chests as bodies: a box with bands of metal around it and a round lid that turns back on its hinge. The game only has two pictures of
// each, one shut and one open. At Christmas they are presents. Their colours are those of these pictures, painted finely here.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>

#include "core/png.h"
#include "view/model_files.h"
#include "view/shape_maker.h"
#include "view/vector.h"

namespace beyond {

struct ChestKind {
    // All colours of chests, each from light to dark. The gleam runs from white to gold.
    enum Paint : uint8_t { kRed, kGold, kGleam, kSilver, kIron, kVelvet, kBoard, kGreen, kScarlet, kPaints };
    ModelFiles::Name model;
    const char* sprite;             // the game's
    uint8_t wide, deep, high;       // pixels. With the lid shut it is so high
    Paint panel, band, rim;         // what its bands hold together, they themselves, and the edge that is seen when it is open
    bool is_present = false;        // wrapped in paper: the lid is flat
    Paint bow = kPaints;            // that is tied on it. kPaints: none
};
constexpr int kChestKinds = 6;
extern const ChestKind kChestTable[kChestKinds];
const ChestKind* chest_for(ModelFiles::Name model);

// The pieces of a chest: what moves by itself (chest_motion.h), and what is drawn at another time than the rest. Each is one block of faces in every list of its shape, and
// built as it hangs when all is calm.
struct ChestPieces {
    enum Piece : uint8_t { kInner, kBox, kWestSide, kWestHandle, kEastSide, kEastHandle, kLid, kHasp, kPieces };
    struct Block {
        uint32_t from = 0, count = 0;  // faces
    };
    Block seen[kPieces], behind[kPieces], mirrored[kPieces];
    Vector hinges[kPieces];  // a place on the line that it turns around: from the west to the east, and for a handle from the back to the front
    // So they lie one behind the other. Today's picture has no depths: a side that looks away from the eye comes before the inside, which hides it, and the other one after that.
    // The rim and the front come after both.
    enum Eye : uint8_t { kOver, kInWest, kInEast };  // where it is from the chest. Over it it sees neither side from outside.
    static constexpr Piece kSeenOrder[3][kPieces] = {{kWestSide, kWestHandle, kEastSide, kEastHandle, kInner, kBox, kLid, kHasp},
                                                     {kEastSide, kEastHandle, kInner, kWestSide, kWestHandle, kBox, kLid, kHasp},
                                                     {kWestSide, kWestHandle, kInner, kEastSide, kEastHandle, kBox, kLid, kHasp}};
    static constexpr Piece kMirroredOrder[kPieces] = {kLid, kHasp, kWestSide, kWestHandle, kEastSide, kEastHandle, kInner, kBox};
};
double open_of(const ChestKind& kind);  // how far the lid of an open one leans back, in radians

// Adds one whose picture stands at 0, 0. `open` is the part of that way that its lid has gone. The corners carry places on the picture below. What an eye there sees somewhere in
// the picture is all in `seen`, so only its faces that look at the eye may be drawn. A present shows both sides of its paper.
ChestPieces add_chest(const ChestKind& kind, double open, ShapeFaces& to, bool fine = true, ChestPieces::Eye eye = ChestPieces::kOver);
ChestPieces::Eye eye_on(const ChestKind& kind, double aside);  // if its middle is so far in the east of the eye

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
