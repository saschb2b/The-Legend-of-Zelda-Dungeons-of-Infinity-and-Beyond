#include "view/wall_styles.h"

#include <cstddef>

#include "view/carvings.h"

namespace beyond {

namespace {

using Course = WallCourse;

// Shape, edges, corners, joints, bulge, uneven, broken, varied, stands
constexpr StoneCut kFlat{StoneCut::kHewn, 1.8, 0.8, 1.2, 0.3, 0.8, 0.08, 0.5, 0.8}, kRound{StoneCut::kHewn, 2.6, 2.0, 1.9, 1.0, 1.2, 0, 0.55, 1.8},
    kRough{StoneCut::kSplit, 2.0, 1.5, 2.0, 1.3, 1.9, 0, 0.55, 1.6},
    kSmall{StoneCut::kHewn, 1.2, 0.5, 0.9, 0, 0.6, 0.12, 0.5, 1.2};
// Those that the game has drawn smooth, and what hangs
constexpr StoneCut kSleek{StoneCut::kHewn, 0.8, 0, 0.12, 0, 0.04, 0, 0.02, 0, 0.08}, kBand{StoneCut::kHewn, 0.7, 0, 0, 0, 0, 0, 0, 0, 0, true}, kRow{StoneCut::kBrick, 0, 0, 0, 0, 0, 0, 0.05, 0.3, 0.22}, kWave{StoneCut::kScale, 0, 0, 0, 1.4, 0, 0, 0, 0, 0, true},
    kCracked{StoneCut::kHewn, 1.2, 0.5, 0.9, 0, 0.35, 0.18, 0.10, 0.6}, kNotched{StoneCut::kHewn, 0.8, 0.5, 0.8, 0, 0.16, 0.08, 0, 0.2, 0.12}, kEye{StoneCut::kEyed, 0, 0, 0, 0, 0, 0.10, 0, 0, 0.12},
    kDrape{StoneCut::kFold, 0, 0, 0, 2.2, 0, 0, 0.10, 0, 0, true}, kSpine{StoneCut::kThorn, 0, 0, 0, 2.2, 0, 0, 0.55, 0, 0, true};

// --- Walls that rise from a floor ------------------------------------------------------------------------------------

// Round stones, large ones over small ones
constexpr Course kBoulders[] = {
    {0.00, 0.14, 20, kFlat, 2, 2, 0.8, 0.70},
    {0.14, 0.44, 15, kRound, 2, 2, 0.2, 0.60, true},
    {0.44, 0.86, 17, kRound, 2, 2, 0.2, 0.60},
    {0.86, 1.00, 19, kFlat, 3, 3, 1.2, 0.85, true},
};
// Long smooth blocks in three steps, a groove, and a pale ledge on top
constexpr Course kLedges[] = {
    {0.000, 0.125, 16, kSleek, 1, 2, 1.8, 0.70},
    {0.125, 0.350, 16, kSleek, 1, 3, 0.9, 0.70, true},
    {0.350, 0.680, 16, kSleek, 2, 3, 0.0, 0.50},
    {0.680, 0.810, 16, kBand, 2, 1, -0.4, 0.30},
    {0.810, 0.895, 16, kBand, 0, 1, -1.2, 0.00},
    {0.895, 1.000, 16, kBand, 4, 4, 1.4, 0.60},
    {1.000, 1.000, 16, kSleek, 3, 3, -0.2, 0.85},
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
// Two rows of cracked blocks below a crown of blocks with an eye each, and a pale edge on that
constexpr Course kEyes[] = {
    {0.000, 0.145, 16, kCracked, 1, 2, 1.4, 0.70},
    {0.145, 0.355, 16, kCracked, 1, 3, 0.7, 0.60, true},
    {0.355, 0.600, 16, kCracked, 2, 1, 0.0, 0.30},
    {0.600, 0.915, 16, kEye, 1, 2, 0.6, 0.00},
    {0.915, 1.000, 16, kNotched, 4, 4, 2.0, 0.60, false, 0, 0.7575},
    {1.000, 1.000, 16, kNotched, 3, 3, 0.2, 0.85, false, 0, 0.7575},
};
// Rock that was split and never hewn
constexpr Course kRock[] = {
    {0.00, 0.30, 13, kRough, 1, 2, 0.6, 0.55},
    {0.30, 0.64, 15, kRough, 2, 3, 0.2, 0.55, true},
    {0.64, 1.00, 16, kRough, 2, 3, 0.4, 0.60},
};
// Smooth blocks below a crown that breaks up into thorns
constexpr Course kThorns[] = {
    {0.000, 0.125, 16, kSleek, 1, 2, 1.4, 0.70},
    {0.125, 0.330, 16, kSleek, 1, 3, 0.5, 0.60, true},
    {0.330, 0.600, 16, kBand, 2, 2, 0.0, 0.00},
    {0.600, 1.000, 16, kBand, 0, 0, 0.0, 0.00},
    {0.330, 1.000, 5.4, kSpine, 4, 4, 0.9, 0, false, 0.13},
    {1.000, 1.000, 16, kBand, 3, 3, 0.2, 0.85},
};

// --- Those around a lower floor --------------------------------------------------------------------------------------

constexpr Course kBricks[] = {
    {0.00, 0.34, 15, kSmall, 1, 1, 0.4, 0.55},
    {0.34, 0.67, 13, kSmall, 1, 1, 0.0, 0.55, true},
    {0.67, 1.00, 16, kSmall, 1, 1, 0.2, 0.55},
};
// Many rows of small ones
constexpr Course kRows[] = {
    {0.00, 0.17, 8, kRow, 1, 1, 0.3, 0.35}, {0.17, 0.33, 8, kRow, 1, 1, 0.1, 0.35, true}, {0.33, 0.50, 8, kRow, 1, 1, 0.0, 0.35},
    {0.50, 0.67, 8, kRow, 1, 1, 0.0, 0.35, true}, {0.67, 0.83, 8, kRow, 1, 1, 0.0, 0.35}, {0.83, 1.00, 8, kRow, 1, 1, 0.0, 0.35, true},
};
constexpr Course kRubble[] = {
    {0.00, 0.36, 12, kRough, 1, 2, 0.4, 0.5},
    {0.36, 0.68, 14, kRough, 1, 2, 0.0, 0.5, true},
    {0.68, 1.00, 13, kRough, 2, 3, 0.2, 0.5},
};

// --- And those south of a floor, like steps --------------------------------------------------------------------------

constexpr Course kWornSteps[] = {
    {0.00, 0.34, 17, kFlat, 2, 2, 0.4, 0.80},
    {0.34, 0.67, 15, kFlat, 2, 2, 0.0, 0.80, true},
    {0.67, 1.00, 19, kFlat, 3, 3, 0.0, 0.80},
};
// The crown has more of them than of a high wall, because one looks down on it.
constexpr Course kEyedSteps[] = {
    {0.00, 0.16, 16, kCracked, 1, 1, 0.8, 0.70},
    {0.16, 0.44, 16, kCracked, 2, 2, 0.2, 0.60, true},
    {0.44, 1.00, 16, kEye, 1, 2, 0.4, 0.00},
    {1.00, 1.00, 16, kNotched, 3, 3, 0.2, 0.85, false, 0, 0.72},
};
constexpr Course kRockSteps[] = {
    {0.00, 0.34, 13, kRough, 1, 2, 0.4, 0.75},
    {0.34, 0.67, 15, kRough, 2, 2, 0.0, 0.75, true},
    {0.67, 1.00, 16, kRough, 2, 3, 0.0, 0.75},
};

template <size_t kCount>
constexpr WallStyle all_of(const Course (&courses)[kCount]) { return {courses, static_cast<int>(kCount)}; }

struct Styles { WallStyle lower, upper, low; };
constexpr Styles kEyedWalls{all_of(kRows), all_of(kEyes), all_of(kEyedSteps)};
constexpr Styles kLedgedWalls{all_of(kRows), all_of(kLedges), all_of(kLedges)};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress
constexpr Styles kStyles[kFloorKinds] = {
    kLedgedWalls, kLedgedWalls, kLedgedWalls,
    {all_of(kRubble), all_of(kBoulders), all_of(kWornSteps)},
    kEyedWalls,
    {},
    {all_of(kBricks), all_of(kBoulders), all_of(kWornSteps)},
    kEyedWalls,
    {all_of(kRows), all_of(kDrapes), all_of(kDrapes)},
    {},
    {all_of(kRubble), all_of(kRock), all_of(kRockSteps)},
    {all_of(kRows), all_of(kThorns), all_of(kThorns)},
};

// --- Tones -----------------------------------------------------------------------------------------------------------

using Tones = TonePlace[kTones];
constexpr Tones kOfLedges = {{8, 3}, {8, 4}, {8, 6}, {8, 2}, {8, 0}}, kOfBoulders = {{8, 4}, {8, 3}, {8, 3}, {8, 21}, {8, 0}},
    kOfEyes = {{8, 9}, {4, 18}, {1, 8}, {6, 4}, {2, 0}}, kOfDrapes = {{8, 20}, {3, 22}, {8, 10}, {4, 0}, {0, 0}},
    kOfRock = {{0, 14}, {1, 12}, {5, 10}, {0, 18}, {7, 1}}, kOfThorns = {{8, 20}, {3, 18}, {3, 15}, {8, 0}, {0, 1}},
    kOfBricks = {{8, 3}, {3, 4}, {3, 4}, {3, 4}, {3, 4}}, kOfRubble = {{8, 22}, {0, 8}, {1, 12}, {6, 3}, {6, 3}};

const Tones& tones_of(int kind, bool lower) {
    switch (kind) {
        case 3: case 6: return lower && kind == 3 ? kOfRubble : lower ? kOfBricks : kOfBoulders;
        case 4: case 7: return lower ? kOfBricks : kOfEyes;
        case 5: case 10: return lower ? kOfRubble : kOfRock;
        case 8: return lower ? kOfBricks : kOfDrapes;
        case 11: return lower ? kOfBricks : kOfThorns;
        default: return lower ? kOfBricks : kOfLedges;
    }
}

constexpr uint32_t kColours[kFloorKinds][kTones] = {
    {0x292910, 0x524A21, 0x847329, 0xAD9C6B, 0xEFD6A5}, {0x181828, 0x383058, 0x504878, 0x706890, 0xA098C0}, {0x202020, 0x404048, 0x505060, 0x787888, 0xB8B8C8},
    {0x181818, 0x303830, 0x686868, 0x909090, 0xC8C8C8}, {0x181828, 0x383058, 0x504878, 0x706890, 0xA098C0}, {0x202020, 0x303830, 0x605030, 0x907850, 0xC0B088},
    {0x181818, 0x5A314A, 0x7B5A52, 0xA58C6B, 0xCEBD94}, {0x181818, 0x305030, 0x407048, 0x80A870, 0xC8D0A0}, {0x1C2260, 0x2F37A5, 0x4850D0, 0x6F79DB, 0x9098E4},
    {0x171717, 0x423021, 0x635142, 0xAD8A6B, 0x9C9A9C}, {0x171717, 0x292829, 0x525152, 0x636163, 0x9C9A9C}, {0x171717, 0x292829, 0x525152, 0x636163, 0x9C9A9C},
};

// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress: dirt, moss, rust, dust, slime, sand,
// moss, algae, and the glow in the cracks of the last rock
constexpr WallGrowth kGrowths[kFloorKinds] = {
    {0.95f, 0.85f, 0.62f, 0.35f}, {0.80f, 1.14f, 0.59f, 0.80f}, {1.32f, 0.91f, 0.57f, 0.40f}, {1.38f, 1.32f, 1.14f, 0.45f}, {0.78f, 1.19f, 0.52f, 0.80f}, {},
    {1.90f, 1.45f, 0.73f, 0.90f}, {1.02f, 1.21f, 0.66f, 1.00f}, {0.50f, 1.10f, 1.00f, 0.35f}, {}, {3.00f, 0.90f, 0.50f, -0.60f}, {},
};

constexpr float kRoughness[kFloorKinds] = {0.32f, 0.45f, 0.42f, 1, 0.60f, 1, 1, 0.60f, 0.35f, 1, 1, 0.40f};

}  // namespace

WallStyle wall_style(int kind, WallPart part) {
    if (kind < 0 || kind >= kFloorKinds) return {};
    const Styles& styles = kStyles[kind];
    return part == WallPart::kLower ? styles.lower : part == WallPart::kLow ? styles.low : styles.upper;
}

TonePlace tone_place(int kind, bool lower, int tone) { return tones_of(kind, lower)[tone]; }

uint32_t wall_colour(int kind, int tone) { return kColours[kind][tone]; }

WallGrowth wall_growth(int kind) { return kind >= 0 && kind < kFloorKinds ? kGrowths[kind] : WallGrowth{}; }

float wall_roughness(int kind) { return kind >= 0 && kind < kFloorKinds ? kRoughness[kind] : 1; }

}  // namespace beyond
