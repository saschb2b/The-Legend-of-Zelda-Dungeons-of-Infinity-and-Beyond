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
        kBars,    // the front of a cell in the prison. Where it is whole it is built as a body (jails.h). Else it is like what stands, but
                  //   lower, so that a prisoner can be seen over it
        kFront,   // the wall of a house or the front of a counter
        kTop,     // the level top above such a front
        kRoof,    // a top that slopes up from its edges
        kSmall,   // several small things that each stand by themselves
        kLow,     // a rail or the stone border of a platform, seen from above
        kStairs,  // from the lower floor to the upper one
        kSlope,   // the side of the castle's outer wall, which leans outwards
        kLog,     // one of a bridge that is level with the upper floor
        kBuilt,   // of a bridge or a bank of the village, which are built as a whole (bridges.h)
        kStep,    // of the few before a platform. They lie on its floor
    };
    Shape shape = kFlat;
    uint8_t rows = 0;    // of tiles down to its foot, with this one. For a top the height of its front. A front with 0 rows is as high
                         //   as the tiles below it say. Of a log: 2 for one that lies across the way
    uint8_t gap = 0;     // empty pixels between the picture of what stands and the end of its last tile. Of what is low: rows of its
                         //   front. Of stairs and small things: its row
    uint8_t across = 0;  // 1 to 8 in the crown of a tree and 9 to 12 in that of a bush. Of stairs and small things: its column. Of what is
                         //   low: which piece of a rail it is (RailTile in rails.h), from kBorder on which one of a border
                         //   (borders.h), from kRim on which one of a rim (rims.h), and from kParapet on which one of a low wall
                         //   (parapets.h)
    uint8_t piece = 0;   // the whole piece of furniture that it belongs to, from 1 (pieces.h),
    uint8_t at = 0;      // and which tile of it this is, counted as they lie there. Bars know that, too. Of a border: where it has a notch (outlets.h)
    bool mirrored = false;  // whichever way round the room has it
    uint8_t kind = 0;    // of dungeon. Only stairs and what is low know it
    static constexpr int kBorder = 4, kRim = 16, kParapet = 48;

    bool stands() const { return shape == kStand || shape == kBars; }
    bool is_top() const { return shape == kTop || shape == kRoof; }
    bool operator==(const Prop& other) const {
        return shape == other.shape && rows == other.rows && gap == other.gap && across == other.across && piece == other.piece &&
            at == other.at && mirrored == other.mirrored && kind == other.kind;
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
    // Which piece of the drawing of a wall it is (WallMark in cells.h), and to which kind of dungeon that belongs (wall_styles.h). The game puts some
    // bricks of lower walls on the map of the upper ones, whose tones they do not have.
    static uint8_t wall_mark(uint32_t tile, bool lower);
    static constexpr int kNoKind = -1;  // of dungeon: a house's
    static int wall_kind(uint32_t tile);
    // For a tile of a house's wall the first of the two that show the outer edge of such a wall in the south, from its beam to the middle of that. 0 for all others.
    static uint32_t beam_of(uint32_t tile);
    // The way through a door. A secret one that opens takes the wall behind it away.
    static bool is_doorway(uint32_t tile);
    // The ragged edge of a floor over a pit. Much of it is empty.
    static bool is_broken(uint32_t tile);
    static constexpr uint32_t kFullTile = 94 * 156 + 126;  // one without holes
    // The rock around lava is painted red. This gives the same without that paint, because it lies in the light of the lava here.
    static uint32_t cooled(uint32_t tile);
    // The edge of a pit with lava, painted as well: a red pattern on the lava along the walls.
    static bool is_lava_edge(uint32_t tile);
    // The shadows that the game draws below what one walks through in the village. Here that has shadows of its own.
    static bool is_gate_shadow(uint32_t tile);
    static Liquid liquid(uint32_t tile);
    static bool is_film(uint32_t tile);  // the edge of a liquid that has run onto a floor (free_pools.h): a thin film, and damp ground around it
    // The outer wall of the castle, which covers what the level has below it. The tile behind it is its moat, a liquid.
    static bool is_rampart(uint32_t tile);

private:
    std::vector<Prop> props_;  // of every tile, for one use after the other
    std::vector<Matter::Kind> matters_;
    std::vector<uint8_t> upons_;
};

}  // namespace beyond
