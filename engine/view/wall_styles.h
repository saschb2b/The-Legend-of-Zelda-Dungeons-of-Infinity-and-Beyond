// How each kind of dungeon builds its walls (wall_courses.h).
#pragma once

#include <cstdint>

#include "view/matter.h"

namespace beyond {

// The drawings of walls have five tones, from the dark of their joints to the light of their upper edges.
constexpr int kTones = 5;

// Every kind of dungeon has walls of its own, and so has the way to the last enemy.
constexpr int kLastWalls = 12, kWallKinds = kLastWalls + 1;
// And so have the houses of the village: of plaster, of blue stone and of red stone (house_walls.h). Their numbers come after those.
constexpr int kHouseWalls = kWallKinds, kHouseKinds = 3, kAllWalls = kHouseWalls + kHouseKinds;
constexpr bool is_house_kind(int kind) { return kind >= kHouseWalls && kind < kAllWalls; }

// How the stones of a course are cut.
struct StoneCut {
    enum Shape : uint8_t {
        kHewn,
        kSplit,   // rock: flat faces that meet in sharp edges
        kBrick,   // so small that its front is one face
        kEyed,    // with an eye between two raised edges (wall_friezes.cpp)
        kRinged,  // or with a ring between two pale ones: a block of the houses
        kPeaked,  // a rock that gets narrow towards its lower end, and its light face, too
        kGrown,   // a lump of rock that has grown together with those beside it, with a broad head on a narrower shank (wall_lumps.cpp),
        kLoaf,    // or one that stands on its end, with a ledge in its middle,
        kTooth,   // or a broken one with a ridge down its front, which ends in a point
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
    bool firm = false;      // a block that a mason has cut: each of its faces is flat, and only a narrow edge is worn,
    double chips = 0;       // from which so many of them have lost a splinter
};
constexpr bool hangs(StoneCut::Shape shape) { return shape >= StoneCut::kScale; }
constexpr bool grows(StoneCut::Shape shape) { return shape >= StoneCut::kGrown && shape <= StoneCut::kTooth; }

struct WallCourse {
    double low = 0, high = 1;       // where it lies on its piece of wall: 0 is the foot, 1 the top
    double length = 16;             // of a stone along the wall, in pixels
    StoneCut cut;
    uint8_t front = 2, top = 3;     // tones
    double out = 0;                 // so many pixels it stands out
    double ledge = 0.7;             // a wall leans back. So much of that is level, on top of a course, and the rest is its front
    bool shifted = false;           // its stones lie over the joints of the course below
    double rises = 0;               // so much higher than its point is the lower edge of what hangs at its ends, or where a thorn gets thin, and every other lump of rock
    double joined = -1;             // its joints lie over those that a course has in the middle at this height. Below 0: they are its own
    double shaded = 0;              // so much of its light does what hangs before it keep away at its upper edge,
    double shaded_below = -1;       // and so much at its lower one. Below 0: as much
    Matter::Kind matter = Matter::kStone;  // In houses some are of wood. One that is seamless is a beam then, and any other one a row of upright boards
    bool hewn = false;              // One still sees the strokes of the axe on such a beam.
};

struct WallStyle {
    const WallCourse* courses = nullptr;
    int count = 0;
};

// Bricks around a lower floor, walls that rise from a floor, and those south of one, which end at one's knees. Without courses a kind keeps
// the game's drawing. The last course of an upper and of a low wall also lies on its top.
// `kAbove` goes on over all others where one sees a room from all around (closed_walls.h).
enum class WallPart : uint8_t { kLower, kUpper, kLow, kAbove };
WallStyle wall_style(int kind, WallPart part, bool deep = false);  // `deep`: of a low wall south of a lower floor, where the rock around that goes on
// The ledge below the top of a high wall that leans back so far: how far behind its foot that begins, and behind it the stones of the top. If
// something hangs there instead, it is not there, and both are where the top begins.
struct WallLedge {
    const WallCourse* course = nullptr;
    double from = 0, to = 0;
};
WallLedge wall_ledge(int kind, double lean);
// Whether lumps of rock lie around a lower floor, and no bricks.
bool has_lumps(int kind);
// Whether the drawing has a pale line around the whole room, where the solid stone begins. Rough rock has none and the fortress has none: the lip over the room is their only one.
bool has_outer_line(int kind);
// Whether the top of a wall is one plain field like that of its drawing. Those of the others lie in slabs.
bool has_plain_tops(int kind);
// Those lumps where the rock slopes down over all of its ledge
const WallStyle& bank_style();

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

// The tone in which a stone is built that is drawn in this one. What the drawing has paler is light on an edge, and what it has darker lies in the shade: here lamps
// do both. Only joints and hollows stay as dark as they are drawn, and in basement and prison the lower courses over bricks: so high up in a tall room all courses have
// the same light, and the drawing has the upper one lighter.
int own_tone(int kind, int tone, bool over_bricks = false);

// How much the stones of a wall differ, although all are from the same quarry.
struct StoneVariety {
    float one[3] = {}, other[3] = {};  // so much more red, green and blue does one of them have at most, or less, in two ways of which each goes its part. All are equally light
    float loose = 0;                   // so many pixels wider than the narrowest is a joint,
    float leans = 0;                   // so many degrees does a stone that a hand has laid lean to a side, and forward or back,
    float wedges = 0;                  // and in so many of the joints between such ones a small stone sits.
    bool is_cut = false;               // A mason has cut them all to one measure: none of them stands out, as if somebody had moved it.
    float whole[3] = {1, 1, 1};        // so much of the red, the green and the blue of the drawing do all of them have,
    float timber[3] = {1, 1, 1};       // and what is of wood in such a wall
    bool is_even() const { return one[0] == 0 && other[0] == 0; }
};
StoneVariety stone_variety(int kind);

// How rough the stones are: 1 as they came from the quarry, 0 without a trace of the chisel.
float wall_roughness(int kind);
// So much of the dust has somebody swept off them that makes stones pale where they look up (from_above, stone_shaders.h). 0: nobody lives there.
float wall_swept(int kind);

// The rock itself instead of stones (StoneCut::kCrag)
bool is_crag(int kind);

}  // namespace beyond
