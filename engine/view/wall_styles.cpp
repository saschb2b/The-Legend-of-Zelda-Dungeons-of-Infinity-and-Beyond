#include "view/wall_styles.h"

#include <algorithm>
#include <cstddef>
#include <iterator>

#include "view/carvings.h"
#include "view/house_walls.h"

namespace beyond {

namespace {

using Course = WallCourse;

// Shape, edges, corners, joints, bulge, uneven, broken, varied, stands
constexpr StoneCut kWorn{StoneCut::kHewn, 1.6, 0.8, 1.1, 0.4, 0.5, 0.08, 0.06, 0.4, 0.14}, kSwollen{StoneCut::kHewn, 3.0, 1.2, 1.3, 1.9, 0.8, 0, 0.14, 0.7, 0.16, false, 0.85},
    kRoll{StoneCut::kHewn, 2.6, 0, 0, 0.7, 0.8, 0, 0, 0, 0, true, 1}, kFlat{StoneCut::kHewn, 1.2, 0, 0, 0, 0, 0, 0, 0, 0, true}, kTorn{StoneCut::kHewn, 1.0, 0, 0, 0, 1.1, 0, 0, 0, 0, true},
    kBrokenLip{StoneCut::kSplit, 0.9, 0, 0, 0.5, 1.2, 0, 0.40, 0, 0, true};
// Lumps of rock that have grown together: how far their heads stand out, and how much they differ, in how long they are, in how far they stand out and in tone
constexpr StoneCut kHead{StoneCut::kGrown, 0, 0, 0, 3.8, 0.7, 0, 0.30, 0.8, 0.20}, kKnob{StoneCut::kGrown, 0, 0, 0, 2.6, 0.9, 0, 0.32, 0.9, 0.26}, kChunk{StoneCut::kGrown, 0, 0, 0, 1.8, 1.1, 0, 0.36, 1.0, 0.24}, kBits{StoneCut::kGrown, 0, 0, 0, 2.0, 2.4, 0, 0.44, 1.4, 0.26},
    kUpright{StoneCut::kLoaf, 0, 0, 0, 3.4, 0.5, 0, 0.18, 0.7, 0.22}, kPlinth{StoneCut::kHewn, 0.5, 0, 0, 0, 0.4, 0, 0, 0, 0, true},
    kSharp{StoneCut::kTooth, 0, 0, 0, 3.2, 1.0, 0, 0.26, 0.8, 0.24};
// Those that the game has drawn smooth, and what hangs
constexpr StoneCut kSleek{StoneCut::kHewn, 0.8, 0, 0.12, 0, 0.04, 0, 0.02, 0, 0.08}, kBand{StoneCut::kHewn, 0.7, 0, 0, 0, 0, 0, 0, 0, 0, true}, kLip{StoneCut::kHewn, 1.3, 0, 0, 0, 0, 0, 0, 0, 0, true}, kRow{StoneCut::kBrick, 0, 0, 0, 0, 0, 0, 0.05, 0.3, 0.22}, kWave{StoneCut::kScale, 0, 0, 0, 1.4, 0, 0, 0, 0, 0, true},
    kChipped{StoneCut::kHewn, 1.2, 0.5, 0.9, 0, 0.35, 0.18, 0.10, 0.6}, kNotched{StoneCut::kHewn, 0.8, 0.5, 0.8, 0, 0.16, 0.08, 0, 0.2, 0.12}, kEye{StoneCut::kEyed, 0, 0, 0, 0, 0, 0.10, 0, 0, 0.12},
    kDrape{StoneCut::kFold, 0, 0, 0, 2.2, 0, 0, 0.10, 0, 0, true}, kSpine{StoneCut::kThorn, 0, 0, 0, 1.4, 0, 0, 0.16, 0, 0, true}, kLobe{StoneCut::kScale, 0, 0, 0, 1.9, 0, 0, 0.12, 0, 0, true}, kPeak{StoneCut::kPeaked, 0, 0, 0, 0, 0, 0, 0.10},
    kWhole{StoneCut::kCrag, 0, 0, 0, 0, 0};
// Long cut blocks, all alike and in straight rows: flat faces, and of their edges only a line is worn. And a ledge that many hands have made round
constexpr StoneCut kBevelled{StoneCut::kHewn, 1.0, 0, 0.7, 0, 0, 0, 0, 0, 0.10, false, 0, true, 0.45}, kWornLedge{StoneCut::kHewn, 1.7, 0, 0, 0, 0, 0, 0, 0, 0, true};
// Rough blocks, no two of them alike, with chipped edges and corners
constexpr StoneCut kQuarried{StoneCut::kHewn, 1.4, 0.2, 0.9, 0, 0.8, 0, 0.08, 0.6, 0.20, false, 0, true, 0.8};

// --- Walls that rise from a floor ------------------------------------------------------------------------------------

// Two rows of large round stones between a plain foot and a thick roll of one piece, whose lower edge the wind has worn into waves
constexpr Course kBoulders[] = {
    {0.000, 0.125, 16, kWorn, 2, 3, 1.8, 0.70},
    {0.125, 0.415, 16, kSwollen, 3, 4, 1.0, 0.55, true},
    {0.415, 0.760, 16, kSwollen, 3, 4, 0.5, 0.45},
    {0.760, 0.825, 16, kTorn, 0, 0, -0.6, 0.00},
    {0.825, 1.000, 16, kRoll, 3, 4, 2.2, 0.60},
    {1.000, 1.000, 16, kFlat, 3, 3, 0.2, 0.85},
};
// Two rows of rough blocks between a plain foot and a flat ledge of one piece. Their fronts stand nearly upright, or they would lie on each other like tiles.
constexpr Course kQuarry[] = {
    {0.000, 0.085, 16, kPlinth, 2, 3, 0.4, 0.00},
    {0.060, 0.425, 16, kQuarried, 3, 4, 0.6, 0.30, true},
    {0.425, 0.785, 16, kQuarried, 3, 4, 0.3, 0.30},
    {0.785, 0.830, 16, kBand, 0, 0, -0.6, 0.00},
    {0.830, 1.000, 16, kFlat, 3, 4, 1.6, 0.50},
    {1.000, 1.000, 16, kFlat, 3, 3, 0.2, 0.85},
};
// Long smooth blocks in three steps, a groove, and a pale ledge on top
constexpr Course kLedges[] = {
    {0.000, 0.125, 16, kSleek, 1, 2, 1.8, 0.70},
    {0.125, 0.350, 16, kSleek, 1, 3, 0.9, 0.70, true},
    {0.350, 0.680, 16, kSleek, 2, 3, 0.0, 0.50},
    {0.680, 0.810, 16, kBand, 2, 1, -0.4, 0.30},
    {0.810, 0.895, 16, kBand, 1, 1, -1.2, 0.00},
    {0.895, 1.000, 16, kLip, 4, 4, 1.4, 0.60},
    {1.000, 1.000, 16, kSleek, 3, 3, 0.2, 0.85},
};
// The same steps in one stone: what is light on them is what looks up, and dark is what lies below the ledge. The two lower ones have a tone of their own only over
// bricks (own_tone).
constexpr Course kSteps[] = {
    {0.000, 0.125, 16, kBevelled, 1, 1, 1.8, 0.70},
    {0.125, 0.350, 16, kBevelled, 1, 1, 0.9, 0.70, true},
    {0.350, 0.680, 16, kBevelled, 2, 2, 0.0, 0.50},
    {0.680, 0.810, 16, kBand, 2, 2, -0.4, 0.30},
    {0.810, 0.895, 16, kBand, 1, 1, -1.2, 0.00},
    {0.895, 1.000, 16, kWornLedge, 3, 3, 1.4, 0.60},
    {1.000, 1.000, 16, kSleek, 3, 3, 0.2, 0.85},
};
// Stone that hangs down in folds and points, and over it a wavy crown
constexpr Course kDrapes[] = {
    {0.000, 0.125, 16, kSleek, 1, 2, 1.2, 0.70},
    {0.125, 1.000, 16, kBand, 1, 1, 0.0, 0.00},
    {0.190, 0.800, 16, kDrape, 2, 2, 0.5, 0, false, 0.23},
    {0.590, 0.980, 8, kWave, 2, 3, 0.7, 0, false, 0.07},
    {0.720, 1.000, 8, kWave, 3, 4, 1.6, 0, false, 0.07},
    {1.000, 1.000, 16, kBand, 3, 3, 0.2, 0.85},
};
// Two rows of chipped blocks below a crown of blocks with an eye each, and a pale edge on that
constexpr Course kEyes[] = {
    {0.000, 0.145, 16, kChipped, 1, 2, 1.4, 0.70},
    {0.145, 0.355, 16, kChipped, 1, 3, 0.7, 0.60, true},
    {0.355, 0.600, 16, kChipped, 2, 1, 0.0, 0.30},
    {0.600, 0.915, 16, kEye, 1, 2, 0.6, 0.00},
    {0.915, 1.000, 16, kNotched, 4, 4, 2.0, 0.60, false, 0, 0.7575},
    {1.000, 1.000, 16, kNotched, 3, 3, 0.2, 0.85, false, 0, 0.7575},
};
// A row of rocks, by turns tall and round, and over them large ones that get narrow towards their lower ends. The light lies on their upper faces.
constexpr Course kPeaks[] = {
    {0.000, 0.390, 8, kSharp, 2, 3, 0.0, 0, false, 0.20},
    {0.330, 1.000, 16, kBand, 0, 0, -0.4, 0.00},
    {0.380, 1.000, 16, kPeak, 3, 3, 0.0, 0.00},
    {1.000, 1.000, 16, kTorn, 3, 3, 0.2, 0.85},
};
// Upright lumps of rock like loaves on end, between broken ones and a ledge of another rock. That is broken below, and there it is dark. On its top a street of planks
// has to lie level, so it is flat there.
constexpr Course kLumps[] = {
    {0.000, 0.170, 6, kBits, 1, 2, 1.6},
    {0.000, 0.700, 8, kUpright, 2, 3, 0.3},
    {0.640, 0.800, 16, kTorn, 0, 0, -1.0, 0.00},
    {0.800, 1.000, 11, kBrokenLip, 4, 4, 1.4, 0.60, false, 0, -1, 0.30},
    {1.000, 1.000, 16, kFlat, 4, 4, 0.2, 0.85},
};
// The rock itself, around caves and as a cliff. Such a course is all of the wall.
constexpr Course kCliff[] = {{0.00, 1.00, 15, kWhole, 2, 3, 1.0, 0.10}};
// Smooth blocks below a thick lip that breaks up into lobes, and out of each grows a thorn
constexpr Course kThorns[] = {
    {0.000, 0.125, 16, kSleek, 1, 2, 1.4, 0.70},
    {0.125, 0.330, 16, kSleek, 1, 3, 0.5, 0.60, true},
    {0.330, 0.540, 16, kBand, 2, 2, 0.0, 0.00, false, 0, -1, 0.30, 0},
    {0.540, 0.700, 16, kBand, 2, 2, 0.0, 0.00, false, 0, -1, 0.90, 0.30},
    {0.700, 1.000, 16, kBand, 0, 0, 0.0, 0.00, false, 0, -1, 0.92},
    {0.330, 0.960, 8, kSpine, 4, 4, 2.4, 0, false, 0.05, 0.90},
    {0.870, 1.000, 8, kLobe, 4, 4, 3.0, 0, false, 0.075, 0.90},
    {1.000, 1.000, 16, kBand, 3, 3, 0.2, 0.85},
};

// --- Those around a lower floor --------------------------------------------------------------------------------------

// Ten rows of small bricks. The drawing has the upper ones high and the others low, because those lie deeper. They are alike, but nobody has laid them with a ruler.
constexpr double kBeds[] = {0, 0.096, 0.204, 0.300, 0.394, 0.502, 0.604, 0.697, 0.803, 0.898, 1};
constexpr Course row_of(int number) { return {kBeds[number], kBeds[number + 1], 8, kRow, 2, 2, 0.0, 0.0, number % 2 == 1}; }
constexpr Course kRows[] = {row_of(0), row_of(1), row_of(2), row_of(3), row_of(4), row_of(5), row_of(6), row_of(7), row_of(8), row_of(9)};
// Lumps of rock that have grown together, in three rows. Each is lower, smaller and darker than the one above it.
constexpr Course kRubble[] = {
    {0.00, 0.22, 7.2, kChunk, 1, 2, 0.6},
    {0.22, 0.50, 7.6, kKnob, 2, 3, 0.4, 0, true},
    {0.50, 1.00, 8, kHead, 3, 3},
};

// And where it slopes down: broad heads along its upper edge, and below them smaller and darker ones, row by row
constexpr Course kBank[] = {
    {0.00, 0.20, 5.6, kBits, 1, 2, 0.2},
    {0.14, 0.42, 6.8, kChunk, 1, 2, 0.2, 0, true},
    {0.36, 0.66, 7.4, kKnob, 2, 3, 0.2},
    {0.60, 1.00, 8, kHead, 3, 3, 0.2, 0, true},
};

// --- And those south of a floor, like steps --------------------------------------------------------------------------

// The crown has more of them than of a high wall, because one looks down on it.
constexpr Course kEyedSteps[] = {
    {0.00, 0.16, 16, kChipped, 1, 1, 0.8, 0.70},
    {0.16, 0.44, 16, kChipped, 2, 2, 0.2, 0.60, true},
    {0.44, 1.00, 16, kEye, 1, 2, 0.4, 0.00},
    {1.00, 1.00, 16, kNotched, 3, 3, 0.2, 0.85, false, 0, 0.72},
};

// --- What goes on over high walls ------------------------------------------------------------------------------------

// Rows of plain stones, and halfway up a narrow band
constexpr Course kHewnAbove[] = {
    {0.00, 0.17, 20, kSleek, 1, 2, 0.0, 0.50, true},  {0.17, 0.34, 20, kSleek, 1, 2, 0.0, 0.50}, {0.34, 0.50, 20, kSleek, 1, 2, 0.0, 0.50, true},
    {0.50, 0.55, 16, kBand, 3, 3, 1.4, 0.60},         {0.55, 0.70, 20, kSleek, 1, 2, 0.0, 0.50}, {0.70, 0.85, 20, kSleek, 1, 2, 0.0, 0.50, true},
    {0.85, 1.00, 20, kSleek, 1, 2, 0.0, 0.50},
};
constexpr Course kRoundAbove[] = {
    {0.00, 0.18, 18, kSwollen, 2, 3, 0.2, 0.45, true}, {0.18, 0.36, 18, kSwollen, 2, 3, 0.1, 0.45}, {0.36, 0.52, 18, kSwollen, 2, 3, 0.0, 0.45, true},
    {0.52, 0.68, 18, kSwollen, 1, 2, 0.0, 0.45},       {0.68, 0.84, 18, kSwollen, 1, 2, 0.0, 0.45, true}, {0.84, 1.00, 18, kSwollen, 1, 2, 0.0, 0.45},
};
constexpr Course kChippedAbove[] = {
    {0.00, 0.16, 18, kChipped, 1, 2, 0.0, 0.40, true}, {0.16, 0.32, 18, kChipped, 1, 2, 0.0, 0.40}, {0.32, 0.48, 18, kChipped, 1, 2, 0.0, 0.40, true},
    {0.48, 0.65, 18, kChipped, 1, 2, 0.0, 0.40},       {0.65, 0.82, 18, kChipped, 1, 2, 0.0, 0.40, true}, {0.82, 1.00, 18, kChipped, 1, 2, 0.0, 0.40},
};
// As the walls below them: cut blocks in straight rows, rough ones, and rock that has grown together in lumps
constexpr Course kCutAbove[] = {
    {0.00, 0.17, 16, kBevelled, 1, 2, 0.0, 0.50, true}, {0.17, 0.34, 16, kBevelled, 1, 2, 0.0, 0.50}, {0.34, 0.50, 16, kBevelled, 1, 2, 0.0, 0.50, true},
    {0.50, 0.55, 16, kBand, 3, 3, 1.4, 0.60},           {0.55, 0.70, 16, kBevelled, 1, 2, 0.0, 0.50}, {0.70, 0.85, 16, kBevelled, 1, 2, 0.0, 0.50, true},
    {0.85, 1.00, 16, kBevelled, 1, 2, 0.0, 0.50},
};
constexpr Course kRoughAbove[] = {
    {0.00, 0.18, 16, kQuarried, 2, 3, 0.2, 0.30, true}, {0.18, 0.36, 16, kQuarried, 2, 3, 0.1, 0.30}, {0.36, 0.52, 16, kQuarried, 2, 3, 0.0, 0.30, true},
    {0.52, 0.68, 16, kQuarried, 1, 2, 0.0, 0.30},       {0.68, 0.84, 16, kQuarried, 1, 2, 0.0, 0.30, true}, {0.84, 1.00, 16, kQuarried, 1, 2, 0.0, 0.30},
};
constexpr Course kLumpsAbove[] = {
    {0.00, 0.14, 9, kKnob, 2, 3, 0.2}, {0.14, 0.28, 10, kHead, 2, 3, 0.0, 0, true}, {0.28, 0.43, 11, kHead, 2, 3, 0.0}, {0.43, 0.58, 10, kKnob, 1, 2, 0.0, 0, true},
    {0.58, 0.72, 11, kHead, 1, 2, 0.0}, {0.72, 0.86, 10, kKnob, 1, 2, 0.0, 0, true}, {0.86, 1.00, 11, kHead, 1, 2, 0.0},
};

// Of a wall south of a lower floor the lumps around that are nearly all there is, with a ledge above them like that of the other sides.
constexpr Course kQuarryBelow[] = {
    {0.00, 0.24, 7.2, kChunk, 1, 2, 0.4},
    {0.24, 0.50, 7.6, kKnob, 2, 3, 0.3, 0, true},
    {0.50, 0.84, 8, kHead, 3, 3, 0.2},
    {0.84, 1.00, 16, kFlat, 3, 4, 1.6, 0.50},
    {1.00, 1.00, 16, kFlat, 3, 3, 0.2, 0.85},
};
constexpr Course kLumpsBelow[] = {
    {0.00, 0.24, 7.2, kChunk, 1, 2, 0.4},
    {0.24, 0.50, 7.6, kKnob, 2, 3, 0.3, 0, true},
    {0.50, 0.82, 8, kHead, 3, 3, 0.2},
    {0.82, 1.00, 11, kBrokenLip, 4, 4, 1.4, 0.60, false, 0, -1, 0.30},
    {1.00, 1.00, 16, kFlat, 4, 4, 0.2, 0.85},
};
constexpr Course kPeaksBelow[] = {
    {0.00, 0.22, 7.6, kKnob, 1, 2, 0.4},
    {0.22, 0.50, 8, kHead, 2, 3, 0.2, 0, true},
    {0.42, 1.00, 16, kBand, 0, 0, -0.4, 0.00},
    {0.50, 1.00, 16, kPeak, 3, 3, 0.0, 0.00},
    {1.00, 1.00, 16, kTorn, 3, 3, 0.2, 0.85},
};

template <size_t kCount>
constexpr WallStyle all_of(const Course (&courses)[kCount]) { return {courses, static_cast<int>(kCount)}; }

struct Styles { WallStyle lower, upper, low, below = {}; };  // the last: of low walls south of a lower floor, if those are others
constexpr Styles kEyedWalls{all_of(kRows), all_of(kEyes), all_of(kEyedSteps)};
constexpr Styles kLedgedWalls{all_of(kRows), all_of(kLedges), all_of(kLedges)}, kSteppedWalls{all_of(kRows), all_of(kSteps), all_of(kSteps)};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress and the way to the last enemy
constexpr Styles kStyles[kWallKinds] = {
    kLedgedWalls, kSteppedWalls, kSteppedWalls,
    {all_of(kRubble), all_of(kQuarry), all_of(kQuarry), all_of(kQuarryBelow)},
    kEyedWalls,
    {all_of(kCliff), all_of(kCliff), all_of(kCliff)},
    {all_of(kRows), all_of(kBoulders), all_of(kBoulders)},
    kEyedWalls,
    {all_of(kRows), all_of(kDrapes), all_of(kDrapes)},
    {all_of(kRubble), all_of(kLumps), all_of(kLumps), all_of(kLumpsBelow)},
    {all_of(kRubble), all_of(kPeaks), all_of(kPeaks), all_of(kPeaksBelow)},
    {all_of(kRows), all_of(kThorns), all_of(kThorns)},
    kLedgedWalls,
};
static_assert(kLastWalls == kFloorKinds, "it comes after all of theirs");
constexpr WallStyle kAbove[kWallKinds] = {
    all_of(kHewnAbove), all_of(kCutAbove), all_of(kCutAbove), all_of(kRoughAbove), all_of(kChippedAbove), all_of(kCliff), all_of(kRoundAbove),
    all_of(kChippedAbove), all_of(kHewnAbove), all_of(kLumpsAbove), all_of(kLumpsAbove), all_of(kHewnAbove), all_of(kHewnAbove),
};

// --- Tones -----------------------------------------------------------------------------------------------------------

using Tones = TonePlace[kTones];
constexpr Tones kOfLedges = {{8, 3}, {8, 4}, {8, 6}, {8, 2}, {8, 0}}, kOfBoulders = {{8, 4}, {8, 3}, {8, 3}, {8, 21}, {8, 0}}, kOfSandstone = {{10, 12}, {10, 12}, {8, 3}, {8, 21}, {8, 0}},
    kOfEyes = {{8, 9}, {4, 18}, {1, 8}, {6, 4}, {2, 0}}, kOfDrapes = {{8, 20}, {3, 22}, {8, 10}, {4, 0}, {0, 0}},
    kOfRock = {{0, 14}, {1, 12}, {5, 10}, {0, 18}, {7, 1}}, kOfThorns = {{8, 20}, {3, 18}, {3, 15}, {8, 0}, {0, 1}},
    kOfLumps = {{8, 6}, {1, 15}, {12, 15}, {12, 13}, {8, 3}}, kOfBricks = {{8, 3}, {3, 4}, {3, 4}, {3, 4}, {3, 4}}, kOfPebbles = {{8, 22}, {0, 8}, {1, 12}, {6, 3}, {3, 4}},
    kOfCliff = {{0, 14}, {2, 7}, {8, 8}, {4, 3}, {8, 1}}, kBelowThose = {{8, 16}, {8, 9}, {0, 1}, {3, 2}, {4, 3}};

const Tones& tones_of(int kind, bool lower) {
    switch (kind) {
        case 3: return lower ? kOfPebbles : kOfBoulders;
        case 6: return lower ? kOfBricks : kOfSandstone;
        case 4: case 7: return lower ? kOfBricks : kOfEyes;
        case 5: return lower ? kBelowThose : kOfCliff;
        case 10: return lower ? kOfPebbles : kOfRock;
        case 8: return lower ? kOfBricks : kOfDrapes;
        case 9: return lower ? kOfPebbles : kOfLumps;
        case 11: return lower ? kOfBricks : kOfThorns;
        default: return lower ? kOfBricks : kOfLedges;
    }
}

constexpr uint32_t kColours[kWallKinds][kTones] = {
    {0x292910, 0x524A21, 0x847329, 0xAD9C6B, 0xEFD6A5}, {0x181828, 0x383058, 0x504878, 0x706890, 0xA098C0}, {0x202020, 0x404048, 0x505060, 0x787888, 0xB8B8C8},
    {0x181818, 0x303830, 0x686868, 0x909090, 0xC8C8C8}, {0x181828, 0x383058, 0x504878, 0x706890, 0xA098C0}, {0x202020, 0x303830, 0x605030, 0x907850, 0xC0B088},
    {0x5A314A, 0x5A314A, 0x7B5A52, 0xA58C6B, 0xCEBD94}, {0x181818, 0x305030, 0x407048, 0x80A870, 0xC8D0A0}, {0x1C2260, 0x2F37A5, 0x4850D0, 0x6F79DB, 0x9098E4},
    {0x171717, 0x423021, 0x524131, 0xAD8A6B, 0x636163}, {0x171717, 0x292829, 0x525152, 0x636163, 0x9C9A9C}, {0x171717, 0x292829, 0x525152, 0x636163, 0x9C9A9C},
    {0x171717, 0x292829, 0x525152, 0x636163, 0x9C9A9C},
};

// The middle one of each stone, and in the caves all of them (wall_crags.cpp). The lip of the mines is another rock.
constexpr int8_t kOwnTones[kWallKinds] = {2, 2, 2, 3, 2, -1, 3, 2, 2, 2, 3, 3, 3};

// Castle, basement, prison, catacombs, sewers, Lanmola, ruins, temple: dirt, moss, rust, moss, slime, plum shade, moss, algae
constexpr WallGrowth kGrowths[kWallKinds] = {
    {0.95f, 0.85f, 0.62f, 0.35f}, {0.62f, 0.88f, 0.66f, 0.32f}, {1.12f, 0.96f, 0.84f, 0.10f}, {0.62f, 0.82f, 0.60f, 0.40f}, {0.64f, 0.92f, 0.62f, 0.36f}, {},
    {0.68f, 0.45f, 0.48f, 0.75f, true}, {1.02f, 1.21f, 0.66f, 1.00f}, {0.50f, 1.10f, 1.00f, 0.35f}, {}, {}, {},
};

constexpr StoneVariety variety_of(int kind) {
    switch (kind) {
        case 0: return {{0.037f, -0.014f, 0.002f}, {0.041f, -0.010f, -0.130f}, 0.10f, 2, 0, true};  // from olive to a trace of red, and from grey to ochre. A green one would look like moss.
        case 1: return {{0.018f, -0.006f, -0.005f}, {-0.006f, 0.005f, -0.009f}, 0.30f, 4};         // from the blue of slate to violet. A plum one among them would look like a place to bomb.
        case 2: return {{0.064f, -0.010f, -0.060f}, {-0.048f, 0.018f, -0.024f}, 0.30f, 4};         // from blue to ochre, and from mauve to a grey green
        case 3: return {{0.030f, -0.004f, -0.052f}, {-0.030f, 0.016f, -0.022f}, 0.6f, 4, 0.14f};   // from a cold grey to dust, and from the grey of lead to olive
        case 6: return {{0.046f, -0.018f, -0.044f}, {0.008f, 0.003f, -0.066f}, 0.4f, 3};           // from sand to burnt clay, which is brown
        case 9: return {{0.095f, -0.040f, -0.120f}, {0.010f, 0.012f, -0.130f}, 0.5f};            // from umber to rust, and from grey to ochre. This has grown, and no hand has laid it.
        case 10: return {{0.038f, -0.012f, -0.023f}, {-0.002f, 0.003f, -0.016f}, 0.5f};           // from basalt to a trace of rust
        case 11: return {{0.048f, -0.017f, -0.034f}, {-0.020f, 0.011f, -0.046f}, 0.15f, 2, 0, true};  // from slate to a red grey, and from lead to umber
        default: return {};
    }
}

constexpr float kRoughness[kWallKinds] = {0.32f, 0.45f, 0.42f, 0.75f, 0.60f, 1, 0.65f, 0.60f, 0.35f, 1, 1, 0.40f, 0.35f};

}  // namespace

WallStyle wall_style(int kind, WallPart part, bool deep) {
    if (is_house_kind(kind)) return house_style(kind - kHouseWalls, part);
    if (kind < 0 || kind >= kWallKinds) return {};
    if (part == WallPart::kAbove) return kAbove[kind];
    const Styles& styles = kStyles[kind];
    if (part == WallPart::kLow && deep && styles.below.count) return styles.below;
    return part == WallPart::kLower ? styles.lower : part == WallPart::kLow ? styles.low : styles.upper;
}

WallLedge wall_ledge(int kind, double lean) {
    const WallStyle style = wall_style(kind, WallPart::kUpper);
    if (style.count < 2) return {};
    const WallCourse &ledge = style.courses[style.count - 2], &top = style.courses[style.count - 1];
    const double begins = lean - top.out;
    if (ledge.cut.shape != StoneCut::kHewn) return {nullptr, begins, begins};
    return {&ledge, lean - ledge.ledge * (ledge.high - ledge.low) * lean - ledge.out, begins};
}

TonePlace tone_place(int kind, bool lower, int tone) { return is_house_kind(kind) ? house_tone(kind - kHouseWalls, tone) : tones_of(kind, lower)[tone]; }

uint32_t wall_colour(int kind, int tone) { return is_house_kind(kind) ? house_colour(kind - kHouseWalls, tone) : kColours[kind][tone]; }

int own_tone(int kind, int tone, bool over_bricks) {
    constexpr int kBasement = 1, kPrison = 2, kMines = 9;
    if (over_bricks && tone == 1 && (kind == kBasement || kind == kPrison)) return tone;
    const bool stays = tone <= 0 || kind < 0 || kind >= kWallKinds || kOwnTones[kind] < 0 || (kind == kMines && tone == kTones - 1);
    return stays ? tone : kOwnTones[kind];
}

const WallStyle& bank_style() {
    static constexpr WallStyle kStyle = all_of(kBank);
    return kStyle;
}

bool has_lumps(int kind) {
    const WallStyle lower = wall_style(kind, WallPart::kLower);
    return lower.count > 0 && grows(lower.courses[0].cut.shape);
}

bool has_outer_line(int kind) {
    if (is_house_kind(kind)) return has_house_line(kind - kHouseWalls);
    constexpr int kWithout[] = {3, 6, 9, 10, 11};  // the catacombs, Lanmola's lair, the mines, Moldorm's tower and the fortress
    return std::find(std::begin(kWithout), std::end(kWithout), kind) == std::end(kWithout);
}

bool has_plain_tops(int kind) { return kind == 1 || kind == 2 || is_house_kind(kind); }  // the basement and the prison, and the timbers on a wall of a house

WallGrowth wall_growth(int kind) { return kind >= 0 && kind < kWallKinds ? kGrowths[kind] : WallGrowth{}; }

StoneVariety stone_variety(int kind) { return is_house_kind(kind) ? house_variety(kind - kHouseWalls) : variety_of(kind); }

float wall_swept(int kind) { return is_house_kind(kind) ? house_swept(kind - kHouseWalls) : 0; }

float wall_roughness(int kind) { return is_house_kind(kind) ? house_roughness(kind - kHouseWalls) : kind >= 0 && kind < kWallKinds ? kRoughness[kind] : 1; }

bool is_crag(int kind) {
    const WallStyle style = wall_style(kind, WallPart::kUpper);
    return style.count > 0 && style.courses[0].cut.shape == StoneCut::kCrag;
}

}  // namespace beyond
