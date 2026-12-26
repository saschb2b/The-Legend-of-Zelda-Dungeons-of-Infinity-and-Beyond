#include "view/wall_styles.h"

#include <cstddef>

#include "view/carvings.h"

namespace beyond {

namespace {

using Course = WallCourse;

// Shape, edges, corners, joints, bulge, uneven, broken, varied, stands
constexpr StoneCut kWorn{StoneCut::kHewn, 1.6, 0.8, 1.1, 0.4, 0.5, 0.08, 0.06, 0.4, 0.14}, kSwollen{StoneCut::kHewn, 3.0, 1.2, 1.3, 1.9, 0.8, 0, 0.14, 0.7, 0.16, false, 0.85},
    kLump{StoneCut::kHewn, 2.8, 2.0, 1.6, 1.8, 1.5, 0, 0.42, 1.2, 0.26, false, 0.45, true}, kCrag{StoneCut::kHewn, 2.2, 1.8, 1.2, 0.9, 1.5, 0.12, 0.48, 1.0, 0.26};
// Those that the game has drawn smooth, and what hangs
constexpr StoneCut kSleek{StoneCut::kHewn, 0.8, 0, 0.12, 0, 0.04, 0, 0.02, 0, 0.08}, kBand{StoneCut::kHewn, 0.7, 0, 0, 0, 0, 0, 0, 0, 0, true}, kRow{StoneCut::kBrick, 0, 0, 0, 0, 0, 0, 0.05, 0.3, 0.22}, kWave{StoneCut::kScale, 0, 0, 0, 1.4, 0, 0, 0, 0, 0, true},
    kChipped{StoneCut::kHewn, 1.2, 0.5, 0.9, 0, 0.35, 0.18, 0.10, 0.6}, kNotched{StoneCut::kHewn, 0.8, 0.5, 0.8, 0, 0.16, 0.08, 0, 0.2, 0.12}, kEye{StoneCut::kEyed, 0, 0, 0, 0, 0, 0.10, 0, 0, 0.12},
    kDrape{StoneCut::kFold, 0, 0, 0, 2.2, 0, 0, 0.10, 0, 0, true}, kSpine{StoneCut::kThorn, 0, 0, 0, 2.2, 0, 0, 0.55, 0, 0, true}, kPeak{StoneCut::kPeaked, 0, 0, 0, 0, 0, 0, 0.10},
    kWhole{StoneCut::kCrag, 0, 0, 0, 0, 0};

// --- Walls that rise from a floor ------------------------------------------------------------------------------------

// Two rows of large round stones between a plain foot and a pale ledge
constexpr Course kBoulders[] = {
    {0.000, 0.125, 16, kWorn, 2, 3, 1.8, 0.70},
    {0.125, 0.415, 16, kSwollen, 3, 4, 1.0, 0.55, true},
    {0.415, 0.800, 16, kSwollen, 3, 4, 0.5, 0.45},
    {0.800, 1.000, 16, kWorn, 3, 4, 2.2, 0.60, false, 0, 0.60},
    {1.000, 1.000, 16, kWorn, 3, 3, 0.2, 0.85, false, 0, 0.60},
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
// Two rows of chipped blocks below a crown of blocks with an eye each, and a pale edge on that
constexpr Course kEyes[] = {
    {0.000, 0.145, 16, kChipped, 1, 2, 1.4, 0.70},
    {0.145, 0.355, 16, kChipped, 1, 3, 0.7, 0.60, true},
    {0.355, 0.600, 16, kChipped, 2, 1, 0.0, 0.30},
    {0.600, 0.915, 16, kEye, 1, 2, 0.6, 0.00},
    {0.915, 1.000, 16, kNotched, 4, 4, 2.0, 0.60, false, 0, 0.7575},
    {1.000, 1.000, 16, kNotched, 3, 3, 0.2, 0.85, false, 0, 0.7575},
};
// Two rows of small rocks, and over them large ones that get narrow towards their lower ends. The light lies on their upper faces.
constexpr Course kPeaks[] = {
    {0.000, 0.210, 8, kLump, 2, 3, 1.2, 0.30},
    {0.210, 0.430, 8, kLump, 3, 4, 0.8, 0.30, true},
    {0.430, 1.000, 16, kBand, 0, 0, -0.4, 0.00},
    {0.430, 1.000, 16, kPeak, 1, 1, 0.0, 0.00},
    {1.000, 1.000, 16, kWorn, 3, 3, 0.2, 0.85},
};
// Upright lumps of rock between small ones and a band of pale stone
constexpr Course kLumps[] = {
    {0.000, 0.200, 7, kLump, 1, 2, 1.2, 0.30},
    {0.200, 0.660, 5.4, kLump, 2, 3, 0.8, 0.22, true},
    {0.660, 0.800, 16, kBand, 0, 0, -0.8, 0.00},
    {0.800, 1.000, 11, kCrag, 4, 4, 1.0, 0.60},
    {1.000, 1.000, 13, kCrag, 4, 4, 0.2, 0.85},
};
// The rock itself, around caves and as a cliff. Such a course is all of the wall.
constexpr Course kCliff[] = {{0.00, 1.00, 15, kWhole, 2, 3, 1.0, 0.10}};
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

// Many rows of small bricks
constexpr Course kRows[] = {
    {0.00, 0.17, 8, kRow, 1, 1, 0.3, 0.35}, {0.17, 0.33, 8, kRow, 1, 1, 0.1, 0.35, true}, {0.33, 0.50, 8, kRow, 1, 1, 0.0, 0.35},
    {0.50, 0.67, 8, kRow, 1, 1, 0.0, 0.35, true}, {0.67, 0.83, 8, kRow, 1, 1, 0.0, 0.35}, {0.83, 1.00, 8, kRow, 1, 1, 0.0, 0.35, true},
};
// Pebbles that get smaller and darker towards its foot
constexpr Course kPebbles[] = {
    {0.00, 0.20, 7, kLump, 1, 1, 0.9, 0.20},
    {0.20, 0.42, 8, kLump, 1, 2, 0.5, 0.20, true},
    {0.42, 0.68, 8, kLump, 2, 3, 0.2, 0.20},
    {0.68, 1.00, 9, kLump, 3, 4, 0.0, 0.25, true},
};

// --- And those south of a floor, like steps --------------------------------------------------------------------------

// The crown has more of them than of a high wall, because one looks down on it.
constexpr Course kEyedSteps[] = {
    {0.00, 0.16, 16, kChipped, 1, 1, 0.8, 0.70},
    {0.16, 0.44, 16, kChipped, 2, 2, 0.2, 0.60, true},
    {0.44, 1.00, 16, kEye, 1, 2, 0.4, 0.00},
    {1.00, 1.00, 16, kNotched, 3, 3, 0.2, 0.85, false, 0, 0.72},
};

template <size_t kCount>
constexpr WallStyle all_of(const Course (&courses)[kCount]) { return {courses, static_cast<int>(kCount)}; }

struct Styles { WallStyle lower, upper, low; };
constexpr Styles kEyedWalls{all_of(kRows), all_of(kEyes), all_of(kEyedSteps)};
constexpr Styles kLedgedWalls{all_of(kRows), all_of(kLedges), all_of(kLedges)};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress and the way to the last enemy
constexpr Styles kStyles[kWallKinds] = {
    kLedgedWalls, kLedgedWalls, kLedgedWalls,
    {all_of(kPebbles), all_of(kBoulders), all_of(kBoulders)},
    kEyedWalls,
    {all_of(kCliff), all_of(kCliff), all_of(kCliff)},
    {all_of(kRows), all_of(kBoulders), all_of(kBoulders)},
    kEyedWalls,
    {all_of(kRows), all_of(kDrapes), all_of(kDrapes)},
    {all_of(kPebbles), all_of(kLumps), all_of(kLumps)},
    {all_of(kPebbles), all_of(kPeaks), all_of(kPeaks)},
    {all_of(kRows), all_of(kThorns), all_of(kThorns)},
    kLedgedWalls,
};
static_assert(kLastWalls == kFloorKinds, "it comes after all of theirs");

// --- Tones -----------------------------------------------------------------------------------------------------------

using Tones = TonePlace[kTones];
constexpr Tones kOfLedges = {{8, 3}, {8, 4}, {8, 6}, {8, 2}, {8, 0}}, kOfBoulders = {{8, 4}, {8, 3}, {8, 3}, {8, 21}, {8, 0}}, kOfSandstone = {{10, 12}, {10, 12}, {8, 3}, {8, 21}, {8, 0}},
    kOfEyes = {{8, 9}, {4, 18}, {1, 8}, {6, 4}, {2, 0}}, kOfDrapes = {{8, 20}, {3, 22}, {8, 10}, {4, 0}, {0, 0}},
    kOfRock = {{0, 14}, {1, 12}, {5, 10}, {0, 18}, {7, 1}}, kOfThorns = {{8, 20}, {3, 18}, {3, 15}, {8, 0}, {0, 1}},
    kOfLumps = {{8, 6}, {1, 15}, {12, 15}, {12, 13}, {7, 2}}, kOfBricks = {{8, 3}, {3, 4}, {3, 4}, {3, 4}, {3, 4}}, kOfPebbles = {{8, 22}, {0, 8}, {1, 12}, {6, 3}, {3, 4}},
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
    {0x171717, 0x423021, 0x524131, 0xAD8A6B, 0x9C9A9C}, {0x171717, 0x292829, 0x525152, 0x636163, 0x9C9A9C}, {0x171717, 0x292829, 0x525152, 0x636163, 0x9C9A9C},
    {0x171717, 0x292829, 0x525152, 0x636163, 0x9C9A9C},
};

// Castle, basement, prison, catacombs, sewers, Lanmola, ruins, temple: dirt, moss, rust, dust, slime, plum shade, moss, algae
constexpr WallGrowth kGrowths[kWallKinds] = {
    {0.95f, 0.85f, 0.62f, 0.35f}, {0.62f, 0.88f, 0.66f, 0.32f}, {1.32f, 0.91f, 0.57f, 0.40f}, {1.38f, 1.32f, 1.14f, 0.45f}, {0.64f, 0.92f, 0.62f, 0.36f}, {},
    {0.68f, 0.45f, 0.48f, 0.75f, true}, {1.02f, 1.21f, 0.66f, 1.00f}, {0.50f, 1.10f, 1.00f, 0.35f}, {}, {}, {},
};

constexpr float kRoughness[kWallKinds] = {0.32f, 0.45f, 0.42f, 0.75f, 0.60f, 1, 0.65f, 0.60f, 0.35f, 1, 1, 0.40f, 0.35f};

}  // namespace

WallStyle wall_style(int kind, WallPart part) {
    if (kind < 0 || kind >= kWallKinds) return {};
    const Styles& styles = kStyles[kind];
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

TonePlace tone_place(int kind, bool lower, int tone) { return tones_of(kind, lower)[tone]; }

uint32_t wall_colour(int kind, int tone) { return kColours[kind][tone]; }

bool has_pebbles(int kind) {
    const WallStyle lower = wall_style(kind, WallPart::kLower);
    return lower.count > 0 && lower.courses[0].cut.loose;
}

WallGrowth wall_growth(int kind) { return kind >= 0 && kind < kWallKinds ? kGrowths[kind] : WallGrowth{}; }

float wall_roughness(int kind) { return kind >= 0 && kind < kWallKinds ? kRoughness[kind] : 1; }

bool is_crag(int kind) {
    const WallStyle style = wall_style(kind, WallPart::kUpper);
    return style.count > 0 && style.courses[0].cut.shape == StoneCut::kCrag;
}

}  // namespace beyond
