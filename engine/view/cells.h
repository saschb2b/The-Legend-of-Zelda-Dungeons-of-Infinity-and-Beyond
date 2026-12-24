// What a tile of a room is for its model, and the measures of that. All heights are in pixels, and the upper floor lies at 0.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace beyond {

constexpr int kTile = 8;              // pixels
constexpr int kRim = 5;               // tiles that a model reaches past its room, so that no gap opens behind a raised edge
constexpr float kWallHeight = 34;
constexpr float kLowerFloor = -22;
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

// All tiles of a room with the rim around it, row by row.
struct CellGrid {
    int width = 0, height = 0;        // tiles
    double x = 0, y = 0;              // where it starts in the room
    std::vector<uint16_t> cells;
    // What the pictures of the lower floor, of the upper one and of the tops show (Matter::Kind), one after the other. Empty: stone
    enum Storey { kLower, kUpper, kTops, kStoreys };
    std::vector<uint8_t> matters;

    size_t at(int column, int row) const { return static_cast<size_t>(row) * static_cast<size_t>(width) + static_cast<size_t>(column); }
    bool has(int column, int row) const { return column >= 0 && row >= 0 && column < width && row < height; }
    uint16_t& cell(int column, int row) { return cells[at(column, row)]; }
    uint16_t cell(int column, int row) const { return cells[at(column, row)]; }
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
