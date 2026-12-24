// What lies around and far below the rooms of an area: roofs in the storm, halls on pillars, a village at dusk, clouds around a tower. It is made
// up, always the same at the same place, and never one of the game's rooms.
//
// Every cell of the ground has one thing on it, with room around it. So whoever draws the rows from north to south, and each from its ends to its
// middle, needs no depth buffer. Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/mood.h"

namespace beyond {

enum class Distance { kNone, kCastle, kHalls, kPrison, kCrypts, kSewers, kVillage, kDunes, kCrowns, kReef, kCaverns, kClouds, kFortress, kCaves };

Distance distance_of(int floor, bool is_house);  // the game's number, 0 to 13

// The light there, which has nothing to do with that in the rooms: from the whole sky, and from the upper left.
struct DistantLight {
    Colour sky, sun;
};
const DistantLight& light_of(Distance place);

// Corners say what the shader (distant_shaders.h) does with them: the texture coordinates are the way that a face looks to the east and to the south,
// upwards is the rest, and alpha is one of these.
struct DistantCorner {
    enum Kind : uint8_t { kShines = 64, kSoft = 128, kSolid = 255 };  // a window with light in it, something round, and what has a back that nobody sees
};
struct DistantMesh {
    std::vector<Corner> solid;  // four for each face, in the order in which they are drawn
    std::vector<Corner> glow;   // light around lamps, which is added to that
};

constexpr float kDistantTop = -34;  // nothing is higher, so the rooms stand over all of it
constexpr int kDistantWide = 88, kDistantDeep = 64;  // of a cell

// Adds what stands in one of them. Without `fine` things have no small parts.
void add_distant(DistantMesh& to, Distance place, int column, int row, bool fine);

}  // namespace beyond
