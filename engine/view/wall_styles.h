// How each kind of dungeon builds its walls (wall_courses.h).
#pragma once

#include <cstdint>

namespace beyond {

// The drawings of walls have five tones, from the dark of their joints to the light of their upper edges.
constexpr int kTones = 5;

// Every kind of dungeon has walls of its own, and so has the way to the last enemy.
constexpr int kLastWalls = 12, kWallKinds = kLastWalls + 1;

// How the stones of a course are cut.
struct StoneCut {
    enum Shape : uint8_t {
        kHewn,
        kSplit,   // rock: flat faces that meet in sharp edges
        kBrick,   // so small that its front is one face
        kEyed,    // with an eye between two raised edges (wall_friezes.cpp)
        kPeaked,  // a rock that gets narrow towards its lower end, and its light face, too
        kCrag,    // no stones at all but the rock itself, of which a course is the whole wall (wall_crags.cpp)
        // What hangs from the top of a wall and ends in the air, before what was added earlier (wall_fringes.cpp)
        kScale,   // round at its lower end
        kFold,    // of a curtain: it stands out in its middle, and there it has a point
        kThorn,   // thin and pointed. The wider one is, the longer
    };
    Shape shape = kHewn;
    double round = 1.2;     // of their edges, in pixels
    double corner = 0;      // and of their corners as one looks at their front
    double joint = 1;       // so deep are the gaps between them
    double bulge = 0;       // so far the middle of a front stands out
    double uneven = 0;      // so much one differs from the others in every way
    double broken = 0;      // so many of their corners have broken off
    double varied = 0;      // so much of their length may one be longer or shorter than the others,
    double stands = 0;      // and so many pixels does one of them stand out, or has sunk back
    double mottled = 0.26;  // and so much darker than the others is one of them at most. Still darker ones are bricks for the shader
    bool seamless = false;  // one does not see where one of them ends and the next begins
    double full = 0.45;     // so much of its bulge has a front near its ends: with 1 it is a cushion, with 0 half a ball
    bool loose = false;     // a pebble: its upper corners are as round as its lower ones, and beside it one sees the dark behind it
};
constexpr bool hangs(StoneCut::Shape shape) { return shape >= StoneCut::kScale; }

struct WallCourse {
    double low = 0, high = 1;       // where it lies on its piece of wall: 0 is the foot, 1 the top
    double length = 16;             // of a stone along the wall, in pixels
    StoneCut cut;
    uint8_t front = 2, top = 3;     // tones
    double out = 0;                 // so many pixels it stands out
    double ledge = 0.7;             // a wall leans back. So much of that is level, on top of a course, and the rest is its front
    bool shifted = false;           // its stones lie over the joints of the course below
    double rises = 0;               // so much higher than its point is the lower edge of what hangs at its ends, or where a thorn gets thin
    double joined = -1;             // its joints lie over those that a course has in the middle at this height. Below 0: they are its own
};

struct WallStyle {
    const WallCourse* courses = nullptr;
    int count = 0;
};

// Bricks around a lower floor, walls that rise from a floor, and those south of one, which end at one's knees. Without courses a kind keeps
// the game's drawing. The last course of an upper and of a low wall also lies on its top.
enum class WallPart : uint8_t { kLower, kUpper, kLow };
WallStyle wall_style(int kind, WallPart part);
// The ledge below the top of a high wall that leans back so far: how far behind its foot that begins, and behind it the stones of the top. If
// something hangs there instead, it is not there, and both are where the top begins.
struct WallLedge {
    const WallCourse* course = nullptr;
    double from = 0, to = 0;
};
WallLedge wall_ledge(int kind, double lean);
// Whether the stones around a lower floor are round, and no bricks.
bool has_pebbles(int kind);

// Where the drawing of a wall that is seen from the front has a tone: pixels along it, up to 15, and from its outer edge, up to 23. From
// its other end it is the same.
struct TonePlace {
    uint8_t along, down;
};
TonePlace tone_place(int kind, bool lower, int tone);

// And the colour that it has there
uint32_t wall_colour(int kind, int tone);

// What grows or lies on the stones: its colour against their own grey, and how much there is of it.
struct WallGrowth {
    float red = 1, green = 1, blue = 1, much = 0;
    bool low = false;  // it is no growth, but the shade that the drawing has at the foot of every stone
};
WallGrowth wall_growth(int kind);

// How rough the stones are: 1 as they came from the quarry, 0 without a trace of the chisel.
float wall_roughness(int kind);

// The rock itself instead of stones (StoneCut::kCrag)
bool is_crag(int kind);

}  // namespace beyond
