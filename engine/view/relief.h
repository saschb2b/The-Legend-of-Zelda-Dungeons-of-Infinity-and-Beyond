// The raised model of a room: heights from its tiles, and the faces that show them.
//
// The upper floor lies at height 0, its walls rise from it, and a lower floor lies below. Both reach a little past the room, the
// rim, so that no gap opens behind a raised edge. Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

constexpr int kTile = 8;              // pixels
constexpr int kRim = 5;               // tiles that the model reaches past the room
constexpr float kWallHeight = 34;     // in pixels, like all heights
constexpr float kLowerFloor = -22;    // the height of the lower floor

// What a tile of a room is, as bits.
constexpr uint8_t kCellWall = 1;      // rises from the upper floor
constexpr uint8_t kCellAbove = 2;     // has a tile over the player, like a ceiling
constexpr uint8_t kCellCover = 4;     // the upper floor or anything on it
constexpr uint8_t kCellUnder = 8;     // rises from the lower floor
constexpr uint8_t kCellRoof = 16;     // a ceiling
constexpr uint8_t kCellInner = 32;    // inside the room, not in the rim
constexpr uint8_t kCellHigher = 64;   // has a tile that is over the player and below other things there, like the frame of a door

struct Stairs {
    int x = 0, y = 0, height = 0;     // in pixels from the room's corner, always four tiles wide
    bool north = false;               // rises to the north
    bool has(float at_x, float at_y) const {
        return at_x >= static_cast<float>(x) && at_x < static_cast<float>(x + 4 * kTile) && at_y >= static_cast<float>(y) && at_y < static_cast<float>(y + height);
    }
};

struct Relief {
    // The last one has the tiles over which the ceiling ends. It hides what lies below them.
    enum Pass { kLowerRim, kLower, kUpperRim, kUpper, kHigher, kRoof, kBeyond };
    // Some rows of tiles of one pass.
    struct Part {
        Pass pass;
        uint32_t first, count;        // quads in `corners`
        float top, bottom;            // in the room
    };

    int width = 0, height = 0;        // tiles, with the rim
    float x = 0, y = 0;               // where the model starts in the room
    bool indoors = false;             // some of it has a ceiling
    bool sky = false;                 // nothing closes the room's top edge
    std::vector<float> heights;       // of the upper floor at every corner of a tile, row by row
    std::vector<float> depths;        // of the lower floor, empty if the room has none
    std::vector<Stairs> stairs;
    std::vector<Part> parts;
    // Four for each quad. u and v are x and y of the normal. Red is how bright the slope is without real light, green how much is there
    // at all: behind the walls of a room its ceiling ends. For real light blue says how bright the side of a platform is, and alpha how
    // much of the sky can be seen past everything higher.
    std::vector<Corner> corners;

    // Height of the floor at a point of the room. That of the lower floor if `deep`, and on every stair.
    float height_at(float at_x, float at_y, bool deep) const;
};

// `cells` has width * height tiles with the rim. The model starts at x, y.
Relief build_relief(const uint8_t* cells, int width, int height, float x, float y, std::vector<Stairs> stairs);

}  // namespace beyond
