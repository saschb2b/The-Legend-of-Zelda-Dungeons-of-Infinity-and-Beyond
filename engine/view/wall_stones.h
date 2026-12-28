// The stones on the tops of walls and on the sides of floors. The game has nothing but one small tile with a few dots for all of that. For
// dungeons this paints a piece of a top, one of a side and one of a ledge in its colour, once for every room. The model lays them again and
// again (wall_faces.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "core/png.h"
#include "view/cells.h"

namespace beyond {

struct WallStones {
    static constexpr int kStone = 16, kStones = 4;   // pixels, and so many stones in a row and in a column of a top
    static constexpr int kSide = kStone * kStones;   // of that piece. So wide are the others, too
    static constexpr int kDeep = 48;                 // of the sides, from their upper edge down
    static constexpr int kMargin = 4;                // around each of them
    // The sides and the ledge lie below the tops, so many pixels from the first one.
    static constexpr int kSides = kSide + 2 * kMargin, kLedge = kSides + kDeep + 2 * kMargin;
    static constexpr int kWidth = kSide + 2 * kMargin, kHeight = kLedge + kTile + 2 * kMargin;

    // Where the picture of a place begins, in pixels from the first top. Tiles are counted in the room's model, those of a side and of a
    // ledge along the wall.
    struct Spot {
        int x, y;
    };
    static Spot top(int kind, int column, int row);
    static Spot side(int along) { return {along % kTiles * kTile, kSides}; }
    static Spot ledge(int along) { return {along % kTiles * kTile, kLedge}; }
    // Single pixels of one colour, in the lowest margin: that of the tops, that of the sides, that of the pale edge around all of them, that of
    // rocks which stand on them, those of the rows of stones around a lower floor, from the one beside it on, and that of a ledge which goes on
    // over a top (WallRidges::kLedge). The last are those of rocks around lava, burnt, in the order of the rows.
    enum Colour { kOfTops, kOfSides, kOfEdges, kOfCrests, kOfRows, kOfLedges = kOfRows + 3, kOfBurnt, kColours = kOfBurnt + 3 };
    static_assert(kOfCrests == 3 && kOfLedges == 7 && kOfBurnt == 8, "by these numbers the shaders know them (is_pale, is_ledge, rock_of_pit)");
    static Spot colour(Colour which) { return {which, kLedge + kTile + kMargin - 1}; }
    static constexpr int kKinds = 12;  // of dungeon
    static uint32_t colour_of_tops(int kind);
    // How much higher the rows lie that a side shows from one depth to another, because they begin again further down.
    static double higher(double lower);

private:
    static constexpr int kTiles = kSide / kTile;
};

// `kind` is that of the dungeon, `number` tells rooms apart. All of a picture that is kWidth wide and kHeight high, or nothing for a kind that
// keeps the game's tile.
Pixels paint_wall_stones(int kind, int number);

}  // namespace beyond
