// What lies around and far below the rooms of an area: roofs in the storm, halls on pillars, a village at dusk, clouds around a tower. It is made
// up, always the same at the same place, and never one of the game's rooms.
//
// All of it is out of focus, so nothing there has an edge: it is painted with soft patches (distant_shaders.h), some of which stand, some lie and
// some face the eye. Every cell of the ground has one thing on it, with room around it. So whoever draws the rows from north to south, and each from
// its ends to its middle, needs no depth buffer. Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

enum class Distance { kNone, kCastle, kHalls, kPrison, kCrypts, kSewers, kVillage, kDunes, kCrowns, kReef, kCaverns, kClouds, kFortress, kCaves, kStars };

Distance distance_of(int floor, bool is_house);  // the game's number, 0 to 13

// The corners of a patch are its upper left one, then the others clockwise. Their colours have the light there in them already, the texture
// coordinates are the way from its middle in the game's pixels, and alpha says what it is.
struct Patch {
    enum Kind : uint8_t {
        kBlock,    // a rectangle with round corners
        kBall,     // round, and softer than that
        kPointed,  // like a block that gets narrow towards its top
        kBand,     // soft on its sides only, so that one can go on in the next
        // These are light, which is added to what is there:
        kShaft,    // like a band,
        kLamp,     // out of focus, and
        kGlow,     // what is around a lamp, or a cloud: the further from its middle, the less there is.
    };
    static constexpr int kStep = 40;  // from the alpha of one to that of the next
};

constexpr float kDistantTop = -34;  // nothing is higher, so the rooms stand over all of it
constexpr int kDistantWide = 88, kDistantDeep = 64;  // of a cell

// Adds what stands in one of them, four corners for each patch and in the order in which they are drawn.
void add_distant(std::vector<Corner>& to, Distance place, int column, int row);

}  // namespace beyond
