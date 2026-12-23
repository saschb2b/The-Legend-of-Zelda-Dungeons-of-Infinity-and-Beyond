// Scenery made of tiles: houses, trees, fences and furniture, which rise from the floor. Which tiles these are is in sheet.h.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/sheet.h"

namespace beyond {

constexpr double kPropRise = 1.65;  // height of a front for every pixel of its picture, as the camera looks down on it
constexpr double kBarsRise = 0.83;  // of bars in the same way as of a sprite, which is 1. As long as the floor behind them looks

// Where something stands that the flat picture shows somewhere.
struct Spot {
    double y = 0, z = 0;  // on the floor and above it
    double foot = 0;      // the row of the flat picture that touches it
    double order = 0;     // things further south are in front
    bool step = false;    // whether everything can stand there and not only what the game has put there
    bool wall = false;    // of a house, or the front of a counter
};

struct PropCell {
    Prop prop;
    uint8_t first = 0;   // the lowest tile layer that belongs to it. Those above it on this plane do too
    bool cover = false;  // the upper floor is here

    bool operator==(const PropCell& other) const { return prop == other.prop && first == other.first && cover == other.cover; }
};

struct Props {
    // The tiles of a room lie on three planes: on the lower floor, on the upper one and over the player.
    enum Plane { kLower, kUpper, kOver, kPlanes };
    // They are drawn in groups: on the lower floor, there too but with upper parts that reach in front of the upper floor, and on
    // the upper floor.
    enum Group { kOnLower, kReachingUp, kOnUpper, kGroups };

    int width = 0, height = 0;     // tiles
    double x = 0, y = 0;           // where they start in the room
    std::vector<PropCell> cells;   // the planes one after another
    // Four for each quad. u and v are the place in the flat room. Red is the light on it, blue is the height over the foot of what
    // stands: its place is that of the foot. Green is a number: 1 if the picture is overhead, 2 for a copy beyond the room's edge,
    // and 4 times the kind of ball. Alpha is 128 and how far it lies from the middle of what stands, 128 if that is not known.
    std::vector<Corner> corners;
    int rows = 0;                  // that the quads are sorted by, from north to south
    std::vector<uint32_t> starts;  // the first quad of every row of one group after the other, and at last the end

    // The walls of a house, which are drawn with what stands at its back: someone in the doorway comes after them, but still under the
    // roof. This says where they really stand, both as rows of the room.
    struct Wall {
        int group = 0;
        double order = 0, foot = 0;
        uint32_t first = 0, count = 0;  // quads
    };
    std::vector<Wall> walls;

    const PropCell& cell(int plane, int column, int row) const;  // an empty one outside of the room

    // The quads of a group whose foot lies north of `to` but not of `from`, both in the room.
    struct Range {
        uint32_t first = 0, count = 0;
    };
    Range between(Group group, double from, double to) const;

    // Where something is that the game shows at a point, if scenery carries it. `lower` asks for the lower floor.
    bool find_spot(double at_x, double at_y, bool lower, Spot& spot) const;
};

// `cells` holds the three planes, width * height tiles each.
Props build_props(std::vector<PropCell> cells, int width, int height, double x, double y);

}  // namespace beyond
