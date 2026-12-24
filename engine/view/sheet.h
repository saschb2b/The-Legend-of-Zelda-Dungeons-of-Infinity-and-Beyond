// What the tiles of the game's sheet show, as far as the view shows them in another way than flat: scenery that rises from the floor,
// walls, doorways and liquids, and what each of them is made of.
//
// The sheet is 156 tiles wide and 100 high. The tile maps name a tile by its place there, counted row by row, and by three bits that
// turn it (draw/tiles.h). docs/VIEW.md says how to add scenery.
#pragma once

#include <cstdint>
#include <vector>

#include "view/matter.h"

namespace beyond {

// What a tile is a part of.
struct Prop {
    enum Shape : uint8_t {
        kFlat,    // painted on the floor or the wall
        kStand,   // upright and facing the camera, like a sprite
        kBars,    // the same, but lower, so that a prisoner can be seen over them
        kFront,   // the wall of a house or the front of a counter
        kTop,     // the level top above such a front
        kRoof,    // a top that slopes up from its edges
        kSmall,   // several small things that each stand by themselves
        kLow,     // a rail or the stone border of a platform, seen from above
        kStairs,  // from the lower floor to the upper one
        kSlope,   // the side of the castle's outer wall, which leans outwards
        kLog,     // one of a bridge that is level with the upper floor
        kBuilt,   // of a bridge or a bank of the village, which are built as a whole (bridges.h)
    };
    Shape shape = kFlat;
    uint8_t rows = 0;    // of tiles down to its foot, with this one. For a top the height of its front. A front with 0 rows is as high
                         //   as the tiles below it say. Of stairs: 2 for those of rocks. Of a log: 2 for one that lies across the way
    uint8_t gap = 0;     // empty pixels between the picture of what stands and the end of its last tile. Of what is low: rows of its
                         //   front. Of stairs and small things: its row
    uint8_t across = 0;  // 1 to 8 in the crown of a tree and 9 to 12 in that of a bush. Of stairs and small things: its column. Of what is
                         //   low: 1 for a post
    uint8_t piece = 0;   // the whole piece of furniture that it belongs to, from 1 (pieces.h),
    uint8_t at = 0;      // and which tile of it this is

    bool stands() const { return shape == kStand || shape == kBars; }
    bool is_top() const { return shape == kTop || shape == kRoof; }
    bool operator==(const Prop& other) const {
        return shape == other.shape && rows == other.rows && gap == other.gap && across == other.across && piece == other.piece &&
            at == other.at;
    }
};

enum class Liquid : uint8_t { kNone, kBlue, kGreen, kRed };

class Sheet {
public:
    static constexpr int kColumns = 156, kRows = 100;
    enum Use { kFloor, kWall, kOverhead, kUses };  // the kind of layer that a tile lies on

    Sheet();
    Prop prop(uint32_t tile, Use use) const;
    Matter::Kind matter(uint32_t tile) const;  // kNone for what shows more of the floor below it
    // Whether it shows something small that stands on furniture or on the floor, like a bottle.
    bool shows_upon(uint32_t tile) const;

    // Whether a tile of the wall layers is a wall. They also hold scenery, stairs and rails.
    static bool is_wall(uint32_t tile);
    static bool is_lower_wall(uint32_t tile);  // the bricks around a lower floor. They are walls as well
    // The way through a door. A secret one that opens takes the wall behind it away.
    static bool is_doorway(uint32_t tile);
    // The ragged edge of a floor over a pit. Much of it is empty.
    static bool is_broken(uint32_t tile);
    static Liquid liquid(uint32_t tile);
    // The outer wall of the castle, which covers what the level has below it. The tile behind it is its moat, a liquid.
    static bool is_rampart(uint32_t tile);

private:
    std::vector<Prop> props_;  // of every tile, for one use after the other
    std::vector<Matter::Kind> matters_;
    std::vector<uint8_t> upons_;
};

}  // namespace beyond
