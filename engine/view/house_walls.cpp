#include "view/house_walls.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "view/wall_stones.h"

namespace beyond {

namespace {

using Course = WallCourse;
constexpr Matter::Kind kWood = Matter::kWood, kPlaster = Matter::kPlaster;
enum House { kOfPlaster, kOfBlueStone, kOfRedStone };

// Shape, edges, corners, joints, bulge, uneven, broken, varied, stands, mottled
constexpr StoneCut kSill{StoneCut::kHewn, 1.0, 0, 0, 0, 0.22, 0, 0, 0, 0, true}, kBar{StoneCut::kHewn, 1.8, 0, 0, 0, 0.30, 0, 0, 0, 0, true}, kRail{StoneCut::kHewn, 0.8, 0, 0, 0, 0.10, 0, 0, 0, 0, true},
    kGap{StoneCut::kHewn, 0.7, 0, 0, 0, 0, 0, 0, 0, 0, true}, kLevel{StoneCut::kHewn, 1.2, 0, 0, 0, 0, 0, 0, 0, 0, true}, kCoat{StoneCut::kHewn, 0.3, 0, 0, 0, 0.35, 0, 0, 0, 0, true};
// Boards of a panel, and a beam that is one straight piece: its faces are flat, and somebody has taken the sharp edge off it
constexpr StoneCut kBoards{StoneCut::kHewn, 0.7, 0.1, 0.55, 0, 0.08, 0, 0.05, 0.25, 0.24}, kBeam{StoneCut::kHewn, 1.2, 0, 0, 0, 0, 0, 0, 0, 0, true, 0.45, true};
// Rough stones, each another one: broken along their edges, with a broad face that is nearly flat, and some of them have sunk a little. South of a floor they lie closer together.
constexpr StoneCut kField{StoneCut::kHewn, 1.7, 0.9, 1.3, 0.55, 0.9, 0.24, 0.20, 0.55, 0.30, false, 0.8}, kFieldBelow{StoneCut::kHewn, 1.7, 0.5, 0.9, 0.55, 0.9, 0.16, 0.20, 0.4, 0.30, false, 0.8};
constexpr StoneCut kBlocks{StoneCut::kHewn, 1.3, 0.5, 0.9, 0.2, 0.35, 0.12, 0.10, 0.6}, kNotched{StoneCut::kHewn, 0.8, 0.5, 0.8, 0, 0.16, 0, 0, 0.2, 0.12}, kRing{StoneCut::kRinged, 0, 0, 0, 0, 0, 0, 0, 0, 0.12};

// Two rows of boards, each below its rail, then the plaster, and over that the beam, which is pale where light falls on it. In its shade there is one dark line.
constexpr Course kPlastered[] = {
    {0.000, 0.130, 16, kBoards, 1, 1, 2.0, 0.30, false, 0, -1, 0, -1, kWood},
    {0.130, 0.185, 16, kRail, 3, 3, 2.5, 0.60, false, 0, -1, 0, -1, kWood},
    {0.185, 0.330, 8, kBoards, 1, 1, 1.0, 0.20, false, 0, -1, 0, -1, kWood},
    {0.330, 0.385, 16, kRail, 3, 3, 1.7, 0.60, false, 0, -1, 0, -1, kWood},
    {0.385, 0.712, 16, kCoat, 2, 2, 0.2, 0.00, false, 0, -1, 0.10, 0, kPlaster},
    {0.712, 0.745, 16, kGap, 0, 0, 0.2, 0.00, false, 0, -1, 0, -1, kWood},
    {0.745, 1.000, 16, kBeam, 3, 4, 1.6, 0.33, false, 0, -1, 0, -1, kWood, true},
    {1.000, 1.000, 16, kLevel, 3, 3, 0.2, 0.85, false, 0, -1, 0, -1, kWood},
};
// South of a floor one sees nothing but ledges. There that edge is one of its own.
constexpr Course kPlasteredSteps[] = {
    {0.000, 0.130, 16, kBoards, 1, 1, 2.0, 0.30, false, 0, -1, 0, -1, kWood},
    {0.130, 0.185, 16, kRail, 3, 3, 2.5, 0.60, false, 0, -1, 0, -1, kWood},
    {0.185, 0.330, 8, kBoards, 1, 1, 1.0, 0.20, false, 0, -1, 0, -1, kWood},
    {0.330, 0.385, 16, kRail, 3, 3, 1.7, 0.60, false, 0, -1, 0, -1, kWood},
    {0.385, 0.690, 16, kCoat, 2, 2, 0.2, 0.20, false, 0, -1, 0.10, 0, kPlaster},
    {0.690, 0.725, 16, kGap, 0, 0, -0.6, 0.00, false, 0, -1, 0, -1, kWood},
    {0.725, 0.915, 16, kBeam, 3, 3, 1.5, 0.25, false, 0, -1, 0, -1, kWood, true},
    {0.915, 1.000, 16, kRail, 4, 4, 2.4, 0.60, false, 0, -1, 0, -1, kWood},
    {1.000, 1.000, 16, kLevel, 3, 3, 0.2, 0.85, false, 0, -1, 0, -1, kWood},
};
// Two rows of blocks below a crown of blocks with a ring on each, and a pale edge on that
constexpr Course kBlue[] = {
    {0.000, 0.110, 16, kSill, 0, 1, 1.9, 0.60, false, 0, -1, 0, -1, kWood},
    {0.095, 0.355, 16, kBlocks, 2, 2, 0.7, 0.50, true},
    {0.355, 0.600, 16, kBlocks, 2, 2, 0.0, 0.30},
    {0.600, 0.915, 16, kRing, 2, 3, 0.4, 0.00},
    {0.915, 1.000, 16, kNotched, 4, 4, 2.0, 0.60, false, 0, 0.7575},
    {1.000, 1.000, 16, kNotched, 3, 3, 0.2, 0.85, false, 0, 0.7575},
};
// A sill, a row of smaller stones and one of large ones, a dark gap, and the bar
constexpr Course kRed[] = {
    {0.000, 0.100, 16, kSill, 2, 2, 1.9, 0.60, false, 0, -1, 0, -1, kWood},
    {0.080, 0.375, 11.5, kField, 3, 3, 0.7, 0.35, true},
    {0.375, 0.775, 15, kField, 3, 3, 0.3, 0.32},
    {0.775, 0.835, 16, kGap, 0, 0, -0.7, 0.00},
    {0.835, 1.000, 16, kBar, 3, 3, 1.9, 0.55, false, 0, -1, 0, -1, kWood},
    {1.000, 1.000, 16, kLevel, 3, 3, 0.2, 0.85, false, 0, -1, 0, -1, kWood},
};
// The same south of a floor, where one looks down on them. The sill is a broader board there: no joint above it is as low as the floor, or that would be one for the shadows.
constexpr Course kRedSteps[] = {
    {0.00, 0.21, 16, kSill, 2, 2, 1.4, 0.60, false, 0, -1, 0, -1, kWood},
    {0.19, 0.46, 11.5, kFieldBelow, 3, 3, 0.9, 0.35, true},
    {0.46, 0.79, 15, kField, 3, 3, 0.3, 0.32},
    {0.79, 0.84, 16, kGap, 0, 0, -0.7, 0.00},
    {0.84, 1.00, 16, kBar, 3, 3, 1.9, 0.55, false, 0, -1, 0, -1, kWood},
    {1.00, 1.00, 16, kLevel, 3, 3, 0.2, 0.85, false, 0, -1, 0, -1, kWood},
};
constexpr Course kBlueSteps[] = {
    {0.00, 0.16, 16, kSill, 0, 1, 0.8, 0.70, false, 0, -1, 0, -1, kWood},
    {0.16, 0.44, 16, kBlocks, 2, 2, 0.2, 0.60, true},
    {0.44, 1.00, 16, kRing, 2, 3, 0.3, 0.00},
    {1.00, 1.00, 16, kNotched, 3, 3, 0.2, 0.85, false, 0, 0.72},
};

template <size_t kCount>
constexpr WallStyle all_of(const Course (&courses)[kCount]) { return {courses, static_cast<int>(kCount)}; }
constexpr WallStyle kUpper[kHouseKinds] = {all_of(kPlastered), all_of(kBlue), all_of(kRed)}, kLow[kHouseKinds] = {all_of(kPlasteredSteps), all_of(kBlueSteps), all_of(kRedSteps)};

// The dark of a joint, the darker one of two stones or the paint of the panels, the stone or the plaster itself, the beam, and the edge of all. No dark one lies on a black
// line of the drawing, which has the colour of what is beside it here (outlines.h): the shade below the beam is as dark as the panels, and is one.
constexpr TonePlace kTonePlaces[kHouseKinds][kTones] = {{{8, 18}, {8, 18}, {8, 12}, {8, 15}, {8, 0}}, {{8, 9}, {4, 18}, {1, 8}, {6, 4}, {2, 0}}, {{8, 4}, {8, 3}, {2, 10}, {2, 7}, {8, 0}}};
// What of those is wood
constexpr bool kTimbers[kHouseKinds][kTones] = {{false, true, false, true, true}, {}, {false, false, false, true, true}};
constexpr uint32_t kColours[kHouseKinds][kTones] = {{0x303830, 0x303830, 0xDDD3BD, 0x907850, 0xC0B088}, {0x202020, 0x404048, 0x505060, 0x787888, 0xB8B8C8}, {0x141414, 0x283028, 0x683838, 0x905050, 0x905050}};

}  // namespace

// None of them has a lower floor.
WallStyle house_style(int house, WallPart part) { return part == WallPart::kLower ? WallStyle{} : (part == WallPart::kLow ? kLow : kUpper)[house]; }

TonePlace house_tone(int house, int tone) { return kTonePlaces[house][tone]; }

uint32_t house_colour(int house, int tone) {
    const StoneVariety variety = house_variety(house);
    uint32_t colour = 0;
    for (int i = 0; i < 3; i++) {
        const float own = static_cast<float>(kColours[house][tone] >> (16 - 8 * i) & 255) * (kTimbers[house][tone] ? variety.timber[i] : variety.whole[i]);
        colour = colour << 8 | static_cast<uint32_t>(std::min(std::lround(own), 255L));
    }
    return colour;
}

bool has_house_line(int house) { return house != kOfRedStone; }  // whose bar goes up to there

StoneVariety house_variety(int house) {
    switch (house) {
        // Its boards, from green to umber
        case kOfPlaster: return {{0.040f, -0.004f, -0.030f}, {-0.020f, 0.012f, -0.020f}, 0.05f, 0, 0, true, {1.00f, 1.005f, 0.90f}, {1.02f, 0.97f, 0.86f}};
        // From the blue of slate to violet, as cool as it is drawn: what makes it warm is the light of the house
        case kOfBlueStone: return {{0.020f, -0.006f, -0.008f}, {-0.008f, 0.005f, -0.012f}, 0.25f, 3, 0, false, {1.01f, 1.00f, 0.98f}, {1.25f, 0.98f, 0.76f}};
        // From wine to brick. It is the only red that is drawn, for the stones and for the bar over them, so none of them is brown or pale.
        default: return {{0.050f, -0.016f, -0.020f}, {-0.016f, 0.004f, 0.006f}, 0.6f, 4, 0, false, {1.05f, 1.00f, 0.92f}, {0.93f, 0.92f, 0.87f}};
    }
}

float house_roughness(int house) { return house == kOfRedStone ? 0.70f : house == kOfBlueStone ? 0.45f : 0.40f; }

// With all of that dust red stones that lean a little would be beige, and the pale slabs over the blue ones white. Nobody has drawn either.
float house_swept(int house) { return house == kOfPlaster ? 0 : 0.6f; }

void colour_house_tops(int house, Pixels& stones) {
    if (stones.width <= 0) return;
    const auto set = [&](WallStones::Colour which, uint32_t colour) {
        const WallStones::Spot at = WallStones::colour(which);
        uint8_t* const pixel = &stones.rgba[static_cast<size_t>(((at.y + WallStones::kMargin) * stones.width + at.x + WallStones::kMargin) * 4)];
        for (int i = 0; i < 3; i++) pixel[i] = static_cast<uint8_t>(colour >> (16 - 8 * i));
    };
    set(WallStones::kOfTops, house_colour(house, 3));
    set(WallStones::kOfSides, house_colour(house, 1));
    set(WallStones::kOfEdges, house_colour(house, 4));
    set(WallStones::kOfLedges, house_colour(house, 4));
}

}  // namespace beyond
