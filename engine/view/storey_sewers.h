// What rises over the walls of the sewers (hall.h): the drain itself, one storey higher. Right behind the ledge lies a channel, and behind that stand round arches of
// brick on piers of the wall's own stone. In an arch is an inlet of the street behind its bars, the mouth of a pipe, a gate before the next tunnel, or the dark. Where
// the game has a curtain of roots on the wall they come out of the arch over it, and nowhere else: a sword cuts them. Whatever comes from above falls into the channel,
// so no water falls into the room, and it hides nothing.
//
// The water is not made of these faces. This only says where it leaves an edge up there and where it lands.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/upper_storey.h"

namespace beyond {

struct SewerBay : UpperStorey::Bay {
    enum What : uint8_t { kDark, kInlet, kMouth, kGate, kRoots } what = kDark;
    bool pours = false;
    bool has_day = false;  // of an inlet, unless the room is dark. Where the room has its window this falls to the floor (openings.cpp), and any other one gives a softer share (Hall::shows)
};
std::vector<SewerBay> lay_sewer_bays(const StoreySite& site, const UpperStorey::Run& run);
// The end of a wall that juts into the room has nothing at its sides, so it is only brick between two pipes, and nothing pours there.
bool stands_alone(const UpperStorey::Run& run);

// Along a wall of the storey, out of it, and over the crown of the wall below
struct SewerPour {
    UpperStorey::Run run;
    double from = 0, to = 0;    // columns of a wall in the north, and rows of one at a side
    double top = 0, foot = 0;
    double out = 0, lands = 0;
    double runs = 0;            // so far before the edge one sees it come
    bool is_inlet = false;      // or the mouth of a pipe
    bool has_day = false;       // behind it, as its inlet has
};
struct SewerChannel {
    static constexpr double kWater = 1.6, kBack = -15, kFront = 0.4;  // how high it stands, and its two sides. It goes on below the arches:
    static constexpr double kFree = -3.2;                              // from here on nothing stands before it but the kerb
};
std::vector<SewerPour> find_sewer_pours(const StoreySite& site);

// The arches over it: how far out of the wall their face is and half as wide as a pier, and over the crown the sill in each of them, where they begin, how much they
// rise, and the ring of stones around them.
struct SewerArch {
    static constexpr double kFace = -5, kPier = 5, kSprings = 20, kRise = 18, kRing = 5.5, kSill = 6;
};
// The bars before an inlet: so far behind the front of their arch, and from one to the next. One stands in its middle, and one lies across them (openings.cpp has the
// same for the light that falls through).
struct SewerBars {
    static constexpr double kBehind = 4.4, kApart = 4.375, kHalf = 0.5, kAcross = SewerArch::kSprings;
    static constexpr int kCount = 7;
};

const Hall& hall_of_the_sewers();

}  // namespace beyond
