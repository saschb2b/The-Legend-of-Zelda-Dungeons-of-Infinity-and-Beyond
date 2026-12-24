#include "view/wall_styles.h"

#include <cstddef>

#include "view/carvings.h"

namespace beyond {

namespace {

using Course = WallCourse;

// Shape, edges, corners, joints, bulge, uneven, broken, varied, stands
constexpr StoneCut kFine{StoneCut::kHewn, 1.2, 0.3, 0.7, 0, 0.30, 0.06, 0.45, 0.5}, kSquare{StoneCut::kHewn, 1.3, 0.5, 1.0, 0, 0.55, 0.14, 0.55, 1.5},
    kWorn{StoneCut::kHewn, 1.6, 0.9, 1.2, 0, 0.80, 0.20, 0.55, 1.5}, kFlat{StoneCut::kHewn, 1.8, 0.8, 1.2, 0.3, 0.8, 0.08, 0.5, 0.8}, kRound{StoneCut::kHewn, 2.6, 2.0, 1.9, 1.0, 1.2, 0, 0.55, 1.8},
    kGlazed{StoneCut::kHewn, 1.3, 0.4, 0.6, 0, 0, 0.02, 0, 0.3}, kPolished{StoneCut::kHewn, 1.0, 0.2, 0.7, 0, 0.1, 0.05, 0.25, 0.5}, kRough{StoneCut::kSplit, 2.0, 1.5, 2.0, 1.3, 1.9, 0, 0.55, 1.6},
    kSmall{StoneCut::kHewn, 1.2, 0.5, 0.9, 0, 0.6, 0.12, 0.5, 1.2}, kShell{StoneCut::kHanging, 1.2, 0, 0.9, 0.8, 0, 0, 0, 0}, kDrop{StoneCut::kHanging, 1.5, 0, 1.0, 1.2, 0.8, 0, 0, 0};

// --- Walls that rise from a floor ------------------------------------------------------------------------------------

// Hewn blocks of three heights below a moulding
constexpr Course kAshlar[] = {
    {0.00, 0.17, 24, kFine, 1, 1, 0.9, 0.70},
    {0.17, 0.46, 16, kSquare, 2, 2, 0.0, 0.62, true},
    {0.46, 0.84, 18, kSquare, 2, 2, 0.0, 0.62},
    {0.84, 1.00, 22, kFine, 3, 3, 1.5, 0.85, true},
};
// Round stones, large ones over small ones
constexpr Course kBoulders[] = {
    {0.00, 0.14, 20, kFlat, 2, 2, 0.8, 0.70},
    {0.14, 0.44, 15, kRound, 2, 2, 0.2, 0.60, true},
    {0.44, 0.86, 17, kRound, 2, 2, 0.2, 0.60},
    {0.86, 1.00, 19, kFlat, 3, 3, 1.2, 0.85, true},
};
// Large worn blocks below a row of square ones, which have rings on them
constexpr Course kRings[] = {
    {0.00, 0.13, 22, kWorn, 1, 2, 0.8, 0.70},
    {0.13, 0.50, 18, kWorn, 2, 3, 0.0, 0.62, true},
    {0.50, 0.90, 16, kSquare, 2, 3, 0.4, 0.55},
    {0.90, 1.00, 22, kWorn, 3, 3, 1.2, 0.85, true},
};
// Glaze: a smooth wall with two rows of shells that hang from its top
constexpr Course kShells[] = {
    {0.00, 0.17, 16, kGlazed, 1, 3, 0.8, 0.70},
    {0.17, 0.90, 32, kGlazed, 2, 2, 0.0, 0.00},
    {0.50, 0.86, 8, kShell, 1, 3, 1.0, 0.10, true},
    {0.66, 0.96, 8, kShell, 3, 4, 2.0, 0.10},
    {0.90, 1.00, 16, kGlazed, 3, 3, 2.4, 0.85},
};
// Rock that was split and never hewn
constexpr Course kRock[] = {
    {0.00, 0.30, 13, kRough, 1, 2, 0.6, 0.55},
    {0.30, 0.64, 15, kRough, 2, 3, 0.2, 0.55, true},
    {0.64, 1.00, 16, kRough, 2, 3, 0.4, 0.60},
};
// Polished blocks, and stone that has run down over them
constexpr Course kDrips[] = {
    {0.00, 0.18, 24, kPolished, 1, 3, 0.9, 0.70},
    {0.18, 0.44, 16, kPolished, 1, 2, 0.0, 0.62, true},
    {0.44, 0.92, 16, kPolished, 2, 2, 0.0, 0.20},
    {0.42, 0.94, 5, kDrop, 2, 3, 1.0, 0.10, false, 9},
    {0.60, 1.00, 6.5, kDrop, 4, 4, 2.0, 0.10, true, 6},
    {1.00, 1.00, 16, kPolished, 3, 3, 1.2, 0.85},
};

// --- Those around a lower floor --------------------------------------------------------------------------------------

constexpr Course kBricks[] = {
    {0.00, 0.34, 15, kSmall, 1, 1, 0.4, 0.55},
    {0.34, 0.67, 13, kSmall, 1, 1, 0.0, 0.55, true},
    {0.67, 1.00, 16, kSmall, 1, 1, 0.2, 0.55},
};
constexpr Course kRubble[] = {
    {0.00, 0.36, 12, kRough, 1, 2, 0.4, 0.5},
    {0.36, 0.68, 14, kRough, 1, 2, 0.0, 0.5, true},
    {0.68, 1.00, 13, kRough, 2, 3, 0.2, 0.5},
};

// --- And those south of a floor, like steps --------------------------------------------------------------------------

constexpr Course kSteps[] = {
    {0.00, 0.34, 18, kSquare, 2, 2, 0.4, 0.80},
    {0.34, 0.67, 16, kSquare, 2, 2, 0.0, 0.80, true},
    {0.67, 1.00, 20, kSquare, 3, 3, 0.0, 0.80},
};
constexpr Course kWornSteps[] = {
    {0.00, 0.34, 17, kFlat, 2, 2, 0.4, 0.80},
    {0.34, 0.67, 15, kFlat, 2, 2, 0.0, 0.80, true},
    {0.67, 1.00, 19, kFlat, 3, 3, 0.0, 0.80},
};
constexpr Course kPolishedSteps[] = {
    {0.00, 0.34, 24, kPolished, 2, 3, 0.4, 0.80},
    {0.34, 0.67, 16, kPolished, 2, 3, 0.0, 0.80, true},
    {0.67, 1.00, 24, kPolished, 3, 3, 0.0, 0.80},
};
constexpr Course kRockSteps[] = {
    {0.00, 0.34, 13, kRough, 1, 2, 0.4, 0.75},
    {0.34, 0.67, 15, kRough, 2, 2, 0.0, 0.75, true},
    {0.67, 1.00, 16, kRough, 2, 3, 0.0, 0.75},
};

template <size_t kCount>
constexpr WallStyle all_of(const Course (&courses)[kCount]) { return {courses, static_cast<int>(kCount)}; }

struct Styles { WallStyle lower, upper, low; };
constexpr Styles kHewnWalls{all_of(kBricks), all_of(kAshlar), all_of(kSteps)};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress
constexpr Styles kStyles[kFloorKinds] = {
    kHewnWalls, kHewnWalls, kHewnWalls,
    {all_of(kRubble), all_of(kBoulders), all_of(kWornSteps)},
    {all_of(kBricks), all_of(kRings), all_of(kWornSteps)},
    {},
    {all_of(kBricks), all_of(kBoulders), all_of(kWornSteps)},
    {all_of(kBricks), all_of(kRings), all_of(kWornSteps)},
    {all_of(kBricks), all_of(kShells), all_of(kPolishedSteps)},
    {},
    {all_of(kRubble), all_of(kRock), all_of(kRockSteps)},
    {all_of(kBricks), all_of(kDrips), all_of(kPolishedSteps)},
};

// --- Tones -----------------------------------------------------------------------------------------------------------

using Tones = TonePlace[kTones];
constexpr Tones kOfAshlar = {{8, 3}, {8, 4}, {8, 6}, {8, 2}, {8, 0}}, kOfBoulders = {{8, 4}, {8, 3}, {8, 3}, {8, 21}, {8, 0}},
    kOfRings = {{8, 9}, {3, 10}, {1, 8}, {1, 1}, {3, 0}}, kOfShells = {{8, 20}, {3, 22}, {8, 10}, {4, 0}, {0, 0}},
    kOfRock = {{0, 14}, {1, 12}, {5, 10}, {0, 18}, {7, 1}}, kOfDrips = {{8, 20}, {3, 18}, {3, 15}, {8, 0}, {0, 1}},
    kOfBricks = {{8, 3}, {3, 4}, {3, 4}, {3, 4}, {3, 4}}, kOfRubble = {{8, 22}, {0, 8}, {1, 12}, {6, 3}, {6, 3}};

const Tones& tones_of(int kind, bool lower) {
    switch (kind) {
        case 3: case 6: return lower && kind == 3 ? kOfRubble : lower ? kOfBricks : kOfBoulders;
        case 4: case 7: return lower ? kOfBricks : kOfRings;
        case 5: case 10: return lower ? kOfRubble : kOfRock;
        case 8: return lower ? kOfBricks : kOfShells;
        case 11: return lower ? kOfBricks : kOfDrips;
        default: return lower ? kOfBricks : kOfAshlar;
    }
}

// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress: dirt, moss, rust, dust, slime, sand,
// moss, algae, and the glow in the cracks of the last rock
constexpr WallGrowth kGrowths[kFloorKinds] = {
    {0.95f, 0.85f, 0.62f, 0.35f}, {0.80f, 1.14f, 0.59f, 0.80f}, {1.32f, 0.91f, 0.57f, 0.40f}, {1.38f, 1.32f, 1.14f, 0.45f}, {0.78f, 1.19f, 0.52f, 0.80f}, {},
    {1.90f, 1.45f, 0.73f, 0.90f}, {1.02f, 1.21f, 0.66f, 1.00f}, {0.50f, 1.10f, 1.00f, 0.35f}, {}, {3.00f, 0.90f, 0.50f, -0.60f}, {},
};

}  // namespace

WallStyle wall_style(int kind, WallPart part) {
    if (kind < 0 || kind >= kFloorKinds) return {};
    const Styles& styles = kStyles[kind];
    return part == WallPart::kLower ? styles.lower : part == WallPart::kLow ? styles.low : styles.upper;
}

TonePlace tone_place(int kind, bool lower, int tone) { return tones_of(kind, lower)[tone]; }

WallGrowth wall_growth(int kind) { return kind >= 0 && kind < kFloorKinds ? kGrowths[kind] : WallGrowth{}; }

}  // namespace beyond
