// What a tile of a room is for its model, and the measures of that. All heights are in pixels, and the upper floor lies at 0.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace beyond {

constexpr int kTile = 8;              // pixels
constexpr int kRim = 5;               // tiles that a model reaches past its room, so that no gap opens behind a raised edge
constexpr float kWallHeight = 34;
constexpr float kLowerFloor = -22;
constexpr float kLavaFloor = kLowerFloor - 6;
// So far to the right and down the shadow of the main light falls for every pixel of height.
constexpr double kShadowAcross = 0.55 / 1.65, kShadowDown = 0.4 / 1.65;

constexpr uint16_t kCellWall = 1;     // rises from the upper floor
constexpr uint16_t kCellAbove = 2;    // has a tile over the player, like a ceiling or the frame of a door
constexpr uint16_t kCellCover = 4;    // the upper floor or anything on it
constexpr uint16_t kCellUnder = 8;    // rises from the lower floor
constexpr uint16_t kCellRoof = 16;    // a ceiling
constexpr uint16_t kCellInner = 32;   // inside the room, not in the rim
constexpr uint16_t kCellWay = 64;     // the opening of a door that may be seen
constexpr uint16_t kCellBed =
    128;    // there is something to see on the lower floor. Under the open sky: past the cliffs, where another room begins
constexpr uint16_t kCellHigher = 256; // has a tile that is over the player and below other things there
constexpr uint16_t kCellWater = 512;  // a liquid lies there on one of the floors
constexpr uint16_t kCellRagged = 1024; // the upper floor ends here, with a ragged edge over what is below it
constexpr uint16_t kCellDusk = 2048;   // at the end of a room under the open sky, on the side where a way leads into one with a ceiling

// What the pictures have on a wall there: nothing, something else, a wall, or a straight piece of one, of which each tile is known. Added
// to that one: 6 for every side of the room, 2 for every tile from the outer edge of the drawing, and 1 for its second tile along the wall.
struct WallMark {
    enum : uint8_t { kNone, kElse, kWall, kStraight };
    enum Side : uint8_t { kNorth, kSouth, kWest, kEast };
    // The middle of a pixel of the drawing in its tile: so many along it, and so many from its outer edge.
    static constexpr double across(int side, int along, int deep) {
        return (side == kWest ? deep % kTile : side == kEast ? kTile - 1 - deep % kTile : along % kTile) + 0.5;
    }
    static constexpr double down(int side, int along, int deep) {
        return (side == kNorth ? deep % kTile : side == kSouth ? kTile - 1 - deep % kTile : along % kTile) + 0.5;
    }
};

// One half of a crack in a wall. It is as wide as a tile, and as high as two of the three that the drawing of a wall has.
struct WallCrack {
    uint8_t side = 0;         // of the room (WallMark::Side)
    uint8_t half = 0;         // the left one, as the game drew it, or the right one
    bool lower = false;       // on a wall around the lower floor
    bool backwards = false;   // it goes from its left to its right against x or y
    int column = 0, row = 0;  // its tile at the foot of the wall
};

// A pool of lava in the lower floor. It lies as deep below that as that one below the upper one, and rock falls to it on all four sides (lava_banks.h).
struct LavaPit {
    static constexpr double kBank = 3 * kTile;        // so wide is that rock
    double left = 0, top = 0, right = 0, bottom = 0;  // of the lava, in the room
    double from_lava(double x, double y) const { return std::max({left - x, x - right, top - y, y - bottom, 0.0}); }
    bool has(double x, double y) const { return from_lava(x, y) < kBank; }
    double height_at(double x, double y) const { return kLavaFloor + (kLowerFloor - kLavaFloor) * std::min(from_lava(x, y) / kBank, 1.0); }
};

// All tiles of a room with the rim around it, row by row.
struct CellGrid {
    int width = 0, height = 0;        // tiles
    double x = 0, y = 0;              // where it starts in the room
    std::vector<uint16_t> cells;
    // What the pictures of the lower floor, of the upper one and of the tops show (Matter::Kind), one after the other. Empty: stone
    enum Storey { kLower, kUpper, kTops, kStoreys };
    std::vector<uint8_t> matters;
    std::vector<uint8_t> walls[kTops];  // of the first two storeys (WallMark). Empty: nobody knows
    std::vector<uint8_t> hung[kTops];   // where a body hangs on them, for an eye that goes around the player and sees it from the side. Empty from above
    int wall_kind = -1;                 // of dungeon that these walls belong to
    uint32_t beam = 0;                  // of a house: the first tile of the sheet that shows the beam on its walls (Sheet::beam_of)
    std::vector<WallCrack> cracks;      // in these walls
    // What stands on them where a room is seen from all around (closed_walls.h): more of them, until it is dark, or nothing but the sky, also beside the floor,
    // or a storey of the building on the outer ones, but not in the south (upper_storey.h), or one on all four sides, as under the roof of a house
    enum Over : uint8_t { kDark, kSky, kStorey, kRoof };
    Over over = kDark;
    std::vector<LavaPit> pits;
    bool is_seen_beside = false;        // a window shows more of the room than the game's picture, and so more of its ways out

    bool snows = false;  // the exposed ledges of the cliffs carry snow

    size_t at(int column, int row) const { return static_cast<size_t>(row) * static_cast<size_t>(width) + static_cast<size_t>(column); }
    bool has(int column, int row) const { return column >= 0 && row >= 0 && column < width && row < height; }
    uint16_t& cell(int column, int row) { return cells[at(column, row)]; }
    uint16_t cell(int column, int row) const { return cells[at(column, row)]; }
    bool has_pit(int column, int row) const {
        return std::any_of(pits.begin(), pits.end(), [&](const LavaPit& pit) { return pit.has(x + (column + 0.5) * kTile, y + (row + 0.5) * kTile); });
    }
};

struct Stairs {
    int x = 0, y = 0, height = 0;     // in pixels from the room's corner, always four tiles wide
    bool north = false;               // rises to the north
    bool has(double at_x, double at_y) const { return at_x >= x && at_x < x + 4 * kTile && at_y >= y && at_y < y + height; }
};
// Where the picture of every step begins, in rows of pixels from the upper end, and at last the lower end. The first step is level with
// the upper floor.
constexpr int kStairSteps = 5;
constexpr int kStairRows[kStairSteps + 1] = {0, 10, 16, 21, 26, 32};

}  // namespace beyond
