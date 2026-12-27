#include "view/ground_styles.h"

#include <array>
#include <cstddef>

namespace beyond {

namespace {

using Style = GroundStyle;

// Moss in different places: in a cellar it needs the water along the walls, outdoors it grows wherever nobody walks.
constexpr Style::Cover kCellarMoss{0x323c2b, 0x505936, -1.05f, 0.80f, 1.00f, 0.20f, 0}, kFreshMoss{0x44582f, 0x66803f, -0.35f, 0.85f, 0.55f, 0.20f, 0};
constexpr Style::Cover kDryMoss{0x414a32, 0x5f6642, -0.95f, 0.90f, 0.75f, 0.22f, 0}, kCellMoss{0x33472f, 0x4f6a44, -0.70f, 0.75f, 0.70f, 0.16f, 0};
constexpr Style::Cover kSlime{0x2e3c2a, 0x4c5b38, -0.90f, 0.85f, 1.00f, 0.12f, 0.72f, 0.40f}, kAlgae{0x35504a, 0x55726a, -0.95f, 0.70f, 0.85f, 0.06f, 0.75f, 0.40f};
constexpr Style::Cover kDust{0x5c5f50, 0x7c7f6b, -0.42f, 0.55f, 0.95f, 0.09f, 0, 0.08f, 1.0f}, kSoot{0x2b2421, 0x41362f, -0.55f, 0.55f, 0.90f, 0.08f, 0, 0.15f, 1.3f};

constexpr Style stones(uint32_t colour) {
    Style to;
    to.sort = Style::kStones;
    to.tint.colour = colour;
    to.tint.tones = 0.10f;
    to.tint.hues = 0.045f;
    return to;
}

constexpr float kPale = 1;  // `full` where the drawing itself has little colour

// Slabs that masters have laid
constexpr Style slabs(uint32_t colour) {
    Style to = stones(colour);
    to.laying.aside = 0.12f, to.laying.chipped = 0.06f, to.laying.lift = 0.12f, to.laying.tilt = 0.016f;
    to.shape.bevel = 1.0f, to.shape.deep = 0.40f;
    to.tint.rim = 0.06f, to.tint.shade = 0.16f;
    return to;
}

// Slabs that lie flush and are polished: light belongs to them, so all that is their own is quiet. Their joints are hairlines, and what one sees from
// afar are the fields of those that came together.
constexpr Style polished(uint32_t colour) {
    Style to = slabs(colour);
    Style::Laying& laying = to.laying;
    laying.gap = 0.03f, laying.uneven = 0.25f, laying.aside = 0.05f, laying.chipped = 0, laying.round = 0.30f, laying.broken = 0.4f, laying.lift = 0, laying.tilt = 0;
    Style::Shape& shape = to.shape;
    shape.bevel = 0.45f, shape.deep = 0.02f, shape.dome = 0, shape.rough = 0, shape.wobble = 0.05f, shape.cracked = 0.03f;
    Style::Tint& tint = to.tint;
    tint.rim = 0, tint.shade = 0.09f, tint.tones = 0.012f, tint.hues = 0.006f, tint.grain = 0.35f, tint.trodden = 0.10f, tint.edges = 0.17f, tint.reach = 48;
    tint.fields = 0.09f, tint.field = 72, tint.swapped = 0.02f;
    to.gloss = 0.60f, to.polish = 0.32f, to.open = 0.8f;
    to.carries = {0.34f, 0.34f, 0.44f, 1};
    return to;
}

// The red tiles of two halls, with an ornament laid into each as a thin line
constexpr Style tiles(uint32_t colour, uint32_t joint_dark, uint32_t joint_light) {
    Style to = polished(colour);
    to.shape.frame = 1.35f, to.shape.notched = true, to.shape.thin = 0.45f, to.tint.band = 0.38f;
    to.joint = {joint_dark, joint_light, -0.03f, 0.01f, 0.22f, true, 0, 0.42f};  // broad, and polished with the tiles
    to.laying.way = Style::kDrawn, to.laying.gap = -0.30f;  // they stand two pixels apart
    return to;
}

// Round ones, set in earth
constexpr Style cobbles(uint32_t colour) {
    Style to = stones(colour);
    Style::Laying& laying = to.laying;
    laying.way = Style::kDrawn, laying.gap = -0.70f, laying.uneven = 0.35f, laying.far = 20, laying.aside = 1.8f, laying.sizes = 0.25f, laying.fewer = 0.07f;
    laying.round = 2.2f, laying.lift = 0.16f, laying.tilt = 0.035f;
    Style::Shape& shape = to.shape;
    shape.bevel = 1.9f, shape.deep = 0.62f, shape.dome = 0.34f, shape.rough = 0.12f, shape.wobble = 0.30f;
    to.tint.hues = 0.05f, to.tint.rim = 0.07f, to.tint.shade = 0.24f;
    to.gloss = 0.34f, to.polish = 0.10f;
    to.joint = {0x302f33, 0x4e4a45, -0.5f, 0.12f, 0.30f, false, 0};
    return to;
}

constexpr Style glazed(uint32_t colour) {
    Style to = stones(colour);
    Style::Laying& laying = to.laying;
    laying.way = Style::kDrawn, laying.gap = -0.35f, laying.uneven = 0.20f, laying.far = 20, laying.round = 1.0f, laying.broken = 0.5f, laying.lift = 0.06f, laying.tilt = 0.008f, laying.slant = 0.030f;
    Style::Shape& shape = to.shape;
    shape.bevel = 1.1f, shape.deep = 0.34f, shape.dome = 0.10f, shape.rough = 0.03f, shape.wobble = 0.05f, shape.carved = 0.14f;
    to.tint.tones = 0.12f, to.tint.hues = 0.07f, to.tint.rim = 0.10f, to.tint.shade = 0.22f;
    to.gloss = 0.86f, to.polish = 0;
    to.joint = {0x2f3b40, 0x54646a, -0.45f, 0.06f, 0.20f, false, 0};
    to.cover = kAlgae;
    to.damp = 0.8f, to.pools = 0.8f;
    return to;
}

// Each lies a little on the next one.
constexpr Style scales(uint32_t colour) {
    Style to = glazed(colour);
    to.laying.way = Style::kScaly, to.laying.gap = 0.18f, to.laying.slant = 0.045f;
    to.shape.carved = 0;
    return to;
}

// Broken out of black, brown or red rock, with sharp edges, each with the faces of its drawing
constexpr Style rocks(uint32_t colour) {
    Style to = stones(colour);
    Style::Laying& laying = to.laying;
    laying.way = Style::kDrawn, laying.gap = -0.10f, laying.uneven = 0.60f, laying.far = 20, laying.aside = 0.45f, laying.sizes = 0.05f, laying.round = 0.30f, laying.lift = 0.36f, laying.tilt = 0.050f;
    Style::Shape& shape = to.shape;
    shape.bevel = 0.8f, shape.deep = 0.64f, shape.dome = 0, shape.rough = 0.12f, shape.wobble = 0.18f, shape.fold = 0.050f, shape.carved = 0.70f;
    to.tint.tones = 0.13f, to.tint.rim = 0.11f, to.tint.shade = 0.24f, to.tint.line = 0.55f;
    to.gloss = 0.40f, to.polish = 0.15f;
    to.joint = {0x1f1e24, 0x36343d, -0.80f, 0.14f, 0.30f, false, 0};
    return to;
}

// Cut without a flaw, with silver between the slabs
constexpr Style marble(uint32_t colour) {
    Style to = stones(colour);
    Style::Laying& laying = to.laying;
    laying.gap = 0.50f, laying.uneven = 0, laying.round = 0.35f, laying.broken = 0.3f, laying.lift = 0.02f, laying.tilt = 0.003f;
    Style::Shape& shape = to.shape;
    shape.bevel = 0.5f, shape.deep = 0.10f, shape.dome = 0, shape.rough = 0.012f, shape.wobble = 0.03f;
    to.tint.tones = 0.08f, to.tint.hues = 0.03f, to.tint.rim = 0.04f, to.tint.clouds = 0.5f;
    to.gloss = 0.92f, to.polish = 0;
    to.joint = {0x56565f, 0x787884, -0.07f, 0.02f, 0.45f, false, 0.9f};
    return to;
}

constexpr Style soft(Style::Sort sort) {
    Style to;
    to.sort = sort;
    return to;
}

constexpr Style earth(Style::Sort sort, const Style::Earth& earth) {
    Style to = soft(sort);
    to.earth = earth;
    return to;
}

constexpr Style cloth(Style::Sort sort, const Style::Weave& weave) {
    Style to = soft(sort);
    to.weave = weave;
    to.keeps = 0.38f;
    return to;
}

// The carpets of all areas
constexpr Style::Weave kRed{0x70343a, 0x4a1c20, 0x8a4840, 0x8c6334, 0.6f};
constexpr Style::Weave kWine{0x944843, 0x612422, 0x8f443c, 0x74322e, 0, false, false, 1};  // brick red in the cold light of a storm, and all of it tone in tone
constexpr Style::Weave kDusk{0x45435f, 0x553a62, 0xc58c44, 0xc8944a, 0.6f, false, true};
constexpr Style::Weave kWeaves[Style::kAreas] = {
    kWine, kRed, kRed, {0x6a613e, 0x483f28, 0x8a7d58, 0x8f8160, 0}, kRed, kRed,
    {0x6b3233, 0x4a2425, 0x84473f, 0x85623c, 0.5f}, {0x504f4e, 0x3c3b3b, 0x6f7560, 0x68745a, 0}, {0x44598f, 0x34466f, 0x6f8bab, 0x8f949c, 0.6f},
    {0x35603a, 0x29492d, 0x6b8a60, 0x9a6b4a, 0.6f}, {0x4b4c60, 0x393a4b, 0x6b6a75, 0x63646e, 0.7f}, {0x71343a, 0x4c2428, 0x8d5355, 0x8f8f96, 0.8f},
};

constexpr Style make(int kind) {
    Style to;
    switch (kind) {
        // The game's floors, area by area. Slate slabs, small light ones between large dark ones with a light ring
        case Style::kCastle:
            // Slate in two sorts, with a strip of the light one in each slab of the dark one
            to = polished(0x637c83);
            to.laying.inlaid = 1.1f;
            to.tint.full = kPale, to.tint.own = 0.8f;
            to.shape.ring = 2.5f;
            to.joint = {0x546a72, 0x5c737a, -0.02f, 0, 0.10f, true, 0};
            return to;
        case Style::kRose: return tiles(0x905e5e, 0x6b4545, 0x7a5150);
        case Style::kCellar:
            to = cobbles(0x566d7b);
            to.tint.full = 1.15f;  // what grows in its joints takes some of it
            to.laying.fewer = 0, to.laying.aside = 0.7f, to.laying.sizes = 0.12f;
            to.joint.dark = 0x20313a, to.joint.light = 0x3c4f5a;
            to.cover = kCellarMoss, to.damp = 1, to.pools = 0.34f, to.trickle = 1;
            return to;
        case Style::kPrison:
            to = cobbles(0x6c6448);
            to.laying.fewer = 0, to.laying.aside = 0.8f, to.laying.sizes = 0.15f, to.laying.gap = -0.30f;
            to.joint.dark = 0x37301f, to.joint.light = 0x5a4f38;
            to.litter[0] = {Style::kStraw, 0.7f, 5};
            return to;
        case Style::kDungeon:
            to = make(Style::kPrison);
            to.tint.colour = 0x44684a;
            to.joint.dark = 0x1c2f20, to.joint.light = 0x3a5040;
            to.cover = kCellMoss, to.damp = 0.8f, to.pools = 0.30f;
            to.litter[0] = {Style::kStraw, 0.5f, 5}, to.litter[1] = {};
            return to;
        // Old stone, carved all over with a pattern like wickerwork
        case Style::kWoven:
            to = stones(0x5f6c5f);
            to.laying.way = Style::kCourses, to.laying.seamless = true, to.laying.gap = 0, to.laying.uneven = 0, to.laying.round = 0, to.laying.lift = 0, to.laying.tilt = 0;
            to.laying.high = 16, to.laying.least = 16, to.laying.most = 32;
            to.shape.deep = 0, to.shape.dome = 0, to.shape.rough = 0.10f, to.shape.wobble = 0, to.shape.carved = 0.56f;
            to.tint.tones = 0, to.tint.hues = 0, to.tint.line = 0.35f;
            to.gloss = 0.12f, to.polish = 0.22f;
            to.joint = {0x2b332b, 0x4d5749, -0.50f, 0.12f, 0.24f, true, 0};
            to.cover = kDust, to.cover.often = -0.75f;
            to.litter[0] = {Style::kBone, 0.35f, 2}, to.litter[1] = {Style::kChip, 0.4f, 3};
            to.keeps = 0.5f;
            to.tint.full = 0.95f;  // so little green would be lost beside a flame
            return to;
        // Snakes in clay that water has worn. They run on over all of the floor.
        case Style::kSewers: case Style::kDrains:
            to = make(Style::kWoven);
            to.tint.colour = kind == Style::kSewers ? 0x43606f : 0x64503b;
            to.shape.carved = 0.74f, to.tint.line = 0.36f;
            to.gloss = 0.40f, to.polish = 0.10f, to.keeps = 0;
            to.tint.full = 0.80f;
            to.joint = {0x1b262c, 0x34424a, -0.55f, 0.12f, 0.24f, false, 0};
            if (kind == Style::kDrains) to.joint.dark = 0x281f17, to.joint.light = 0x4a3b2b;
            to.cover = kSlime, to.damp = 0.9f, to.pools = 0.45f;
            to.litter[0] = to.litter[1] = {};
            return to;
        // Eight sides, and small squares between them
        case Style::kTiles:
            to = stones(0x6b6b72);
            to.laying.way = Style::kDrawn, to.laying.gap = -0.30f, to.laying.uneven = 0.30f, to.laying.round = 0.8f, to.laying.lift = 0.12f, to.laying.tilt = 0.014f;
            to.shape.deep = 0.34f, to.shape.dome = 0.04f, to.shape.rough = 0.06f;
            to.gloss = 0.34f, to.polish = 0.20f;
            to.joint = {0x34333a, 0x5c5650, -0.50f, 0.10f, 0.24f, true, 0};
            to.sandy = true, to.keeps = 1;
            return to;
        // Round cobbles, all of about one size
        case Style::kRuins: case Style::kGreyRuins:
            to = cobbles(kind == Style::kRuins ? 0x64668a : 0x646464);
            to.laying.fewer = 0, to.laying.aside = 0.45f, to.laying.sizes = 0.08f, to.laying.lift = 0.22f, to.laying.gap = -0.45f;
            to.tint.tones = 0.12f, to.tint.full = kPale;
            to.gloss = 0.24f;
            to.joint = {0x2d2d3e, 0x4c4a52, -0.55f, 0.12f, 0.30f, false, 0};
            if (kind == Style::kGreyRuins) to.joint.dark = 0x2b2b2a;
            to.cover = kDryMoss;
            to.litter[0] = {Style::kLeaf, 0.6f, 3}, to.litter[1] = {Style::kChip, 0.5f, 3};
            to.roots = 0.5f;
            return to;
        // Ribbons
        case Style::kChevrons:
            to = scales(0x4c5f97);
            to.tint.full = kPale;
            to.joint.dark = 0x1f2a4c, to.joint.light = 0x3a4a72;
            return to;
        // Shells with flutes, sage above and blue below
        case Style::kShells:
            to = glazed(0x7f957d);
            to.tint.hues = 0.03f, to.tint.full = kPale;
            to.shape.carved = 0.42f, to.tint.line = 0.26f;
            to.joint.dark = 0x33463c, to.joint.light = 0x576a5c;
            to.litter[0] = {Style::kShell, 0.3f, 2};
            return to;
        case Style::kRock:
            to = rocks(0x64503e);
            to.laying.round = 0.6f;
            to.shape.bevel = 1.0f, to.shape.rough = 0.22f, to.shape.wobble = 0.30f;
            to.tint.rim = 0.08f, to.tint.hues = 0.03f, to.tint.line = 0.50f;
            to.gloss = 0.10f, to.polish = 0.26f;
            to.joint = {0x2a1e15, 0x4c3b2b, -0.80f, 0.30f, 0.45f, false, 0};
            to.cover = kSoot, to.cover.often = -0.85f;
            to.litter[0] = {Style::kOre, 0.35f, 3}, to.litter[1] = {Style::kChip, 0.6f, 4};
            return to;
        case Style::kBasalt:
            to = rocks(0x4a4c5c);
            to.tint.full = kPale;
            to.joint.dark = 0x17171d, to.joint.light = 0x282830;
            return to;
        // Red rock in lumps like clouds
        case Style::kVeined:
            to = rocks(0x743b3b);
            to.laying.gap = -1.0f, to.laying.round = 2.2f, to.laying.uneven = 0, to.laying.aside = 0, to.laying.sizes = 0, to.laying.traced = true;
            to.laying.lift = 0.12f, to.laying.tilt = 0.016f;
            to.shape.fold = 0, to.shape.carved = 0.45f, to.shape.wobble = 0;
            to.tint.line = 0.30f, to.tint.tones = 0.06f, to.tint.hues = 0.015f;
            to.joint = {0x2c1213, 0x4a2322, -0.80f, 0.14f, 0.30f, false, 0};
            return to;
        // The castle's in a darker red. They do not carry light yet. In others a line lies across each corner.
        case Style::kMarble:
            to = tiles(0x643030, 0x462223, 0x572c2d);
            to.tint.band = 0.46f;
            to.carries = {};
            return to;
        case Style::kInlaid:
            to = make(Style::kMarble);
            to.tint.colour = 0x482424;
            to.shape.frame = 1.1f, to.shape.notched = false, to.shape.cornered = true, to.tint.band = 0.70f;
            return to;
        // Slate, laid like the scales of a fish
        case Style::kScales:
            to = scales(0x5e5e64);
            to.verge = 3.0f;
            to.gloss = 0.30f;
            to.shape.rough = 0.08f, to.shape.wobble = 0.12f;
            to.laying.lift = 0.12f, to.laying.loose = 1;
            to.cover = {}, to.damp = 0, to.pools = 0;
            to.joint = {0x17171a, 0x2c2c30, -0.80f, 0.08f, 0.22f, false, 0};
            return to;
        case Style::kPlates:
            to = slabs(0x5c5c60);
            to.laying.way = Style::kDrawn, to.laying.gap = 0.1f, to.laying.aside = 0, to.laying.chipped = 0, to.laying.whole = true;
            to.shape.frame = 1.4f, to.shape.notched = true, to.tint.band = 0.42f;
            to.gloss = 0.42f;
            return to;
        // The plaza of the village, of a mint green stone. Moss and sand fill its joints.
        case Style::kPavement:
            to = stones(0x93ad98);
            to.tint.full = 0.72f;
            to.laying.gap = 0.34f, to.laying.uneven = 0.40f, to.laying.far = 8.5f, to.laying.aside = 1.1f, to.laying.fewer = 0.10f, to.laying.round = 2.0f, to.laying.lift = 0.17f, to.laying.tilt = 0.030f;
            to.shape.bevel = 1.3f, to.shape.deep = 0.46f, to.shape.dome = 0.10f, to.shape.rough = 0.13f, to.shape.wobble = 0.42f;
            to.tint.hues = 0.05f, to.tint.rim = 0.07f, to.tint.shade = 0.24f;
            to.gloss = 0.12f, to.polish = 0.10f;
            to.joint = {0x47573f, 0x6c8163, -0.5f, 0.12f, 0.60f, false, 0};
            to.cover = kFreshMoss;
            to.outdoors = true;
            return to;
        case Style::kCobbled:
            to = cobbles(0x8ca892);
            to.tint.full = 0.72f;
            to.laying.fewer = 0, to.laying.aside = 0.9f;
            to.joint = {0x47573f, 0x6c8163, -0.5f, 0.12f, 0.30f, false, 0};
            to.cover = kFreshMoss;
            to.outdoors = true;
            return to;
        case Style::kSteps:
            // They lie alone in the earth.
            to = make(Style::kPavement);
            to.tint.colour = 0x8c9484, to.tint.shade = 0.36f, to.tint.rim = 0.10f;
            to.laying.way = Style::kDrawn, to.laying.gap = -0.45f, to.laying.aside = 0.7f, to.laying.sizes = 0.10f, to.laying.fewer = 0, to.laying.round = 2.6f;
            to.shape.wobble = 0.50f;
            to.cover.often = -0.45f;
            return to;
        case Style::kDoorstep:
            to = make(Style::kSteps);
            to.laying.aside = 0, to.laying.sizes = 0, to.laying.lift = 0.05f, to.laying.tilt = 0.006f, to.laying.round = 1.8f;
            to.shape.wobble = 0.24f, to.shape.dome = -0.30f;  // hollow from many feet
            return to;
        case Style::kPotPlate:
            to = slabs(0x8f9092);
            to.laying.way = Style::kDrawn, to.laying.gap = 0.1f, to.laying.aside = 0, to.laying.whole = true;
            to.shape.bevel = 1.2f, to.shape.deep = 0.55f, to.shape.disc = 4.4f;
            to.tint.tones = 0.04f, to.tint.hues = 0.01f;
            to.joint.dark = 0x2c2c2f, to.joint.light = 0x48484c;
            to.gloss = 0.22f;
            return to;
        case Style::kButton:
            to = make(Style::kPotPlate);
            to.tint.colour = 0x7b7e82;
            to.shape.disc = 0, to.shape.carved = 0.40f, to.tint.line = 0.25f;
            to.gloss = 0.60f;
            return to;
        // Golden wood, as long as it is drawn or twice as long
        case Style::kBoards:
            to = stones(0x94693c);
            to.sort = Style::kWood;
            to.laying.way = Style::kCourses, to.laying.gap = 0.20f, to.laying.uneven = 0.60f, to.laying.round = 0.5f, to.laying.lift = 0.10f, to.laying.tilt = 0.004f, to.laying.least = 20, to.laying.most = 44;
            to.shape.bevel = 0.7f, to.shape.deep = 0.34f, to.shape.dome = 0, to.shape.rough = 0.03f, to.shape.wobble = 0.03f;
            to.tint.hues = 0.05f, to.tint.rim = 0.04f, to.tint.shade = 0.30f;
            to.gloss = 0.16f, to.polish = 0.30f;
            to.joint = {0x1c1209, 0x342312, -1.0f, 0.05f, 0.20f, false, 0};
            return to;
        case Style::kDunes:
            to = earth(Style::kSand, {0x746a3e, 0x958850});
            to.keeps = 1;
            return to;
        case Style::kGarden:
            to = earth(Style::kSoil, {0x49342b, 0x7a5a4c});
            to.outdoors = true;
            return to;
        case Style::kTrodden:
            to = earth(Style::kPath, {0x6a5b3a, 0x968453, 0, 1});
            to.outdoors = true;
            return to;
        // Low stones look out of it, as the game has drawn them.
        case Style::kClay:
            to = earth(Style::kPath, {0x5c3e34, 0x875f51, 0.004f, 0, 0.8f});
            to.shape.carved = 0.60f, to.tint.line = 0.42f;
            return to;
        // Large flat stones and round ones, sunk into trodden earth
        case Style::kGravel:
            to = cobbles(0x6e5843);
            to.sort = Style::kPath;
            to.earth = {0x3f2f22, 0x68513c, 0, 0, 1.6f, 0.55f};
            to.laying.gap = -0.75f, to.laying.fewer = 0.03f, to.laying.aside = 0.8f, to.laying.sizes = 0.13f, to.laying.lift = 0.10f;
            to.shape.bevel = 1.7f, to.shape.deep = 0.50f, to.shape.dome = 0.26f;
            to.tint.hues = 0.03f, to.tint.rim = 0.12f, to.tint.shade = 0.42f;
            to.gloss = 0.10f, to.polish = 0.16f;
            to.cover = {0x46362a, 0x624d3a, -0.60f, 0.55f, 0.55f, 0.10f, 0, 0.45f, 0.6f};
            return to;
        case Style::kSpikes: return soft(Style::kTeeth);
        case Style::kUpward: case Style::kDownward: case Style::kLeftward: case Style::kRightward:
            to = soft(Style::kPiece);
            to.moves = static_cast<uint8_t>(1 + kind - Style::kPieces);
            return to;
        case Style::kSwitch: case Style::kSwitchDown: case Style::kSunk: case Style::kWarp: return soft(Style::kPiece);
        case Style::kRug: return cloth(Style::kCloth, {0x926d43, 0x614630, 0xab8654, 0x75583e, 0, true});
        case Style::kRugHem: return cloth(Style::kHem, {0x926d43, 0x614630, 0xab8654, 0x75583e, 0, true});
        case Style::kArcade: return cloth(Style::kCloth, kDusk);
        case Style::kArcadeHem: return cloth(Style::kHem, kDusk);
        case Style::kWaxed:
            // Somebody polishes them every evening.
            to = marble(0x3a3a50);
            to.tint.clouds = 0.15f, to.tint.rim = 0.10f;
            to.shape.bevel = 0.8f, to.shape.deep = 0.16f;
            to.gloss = 0.96f;
            to.joint = {0x1b1a26, 0x272634, -0.30f, 0.05f, 0.35f, false, 0};
            return to;
        default:
            if (kind < Style::kCloths) return to;
            to = kind >= Style::kKerbs ? soft(Style::kKerb) : cloth(kind >= Style::kHems ? Style::kHem : Style::kCloth, kWeaves[(kind - Style::kCloths) % Style::kAreas]);
            to.sandy = kind == Style::kKerbs + 6;
            return to;
    }
}

constexpr std::array<Style, Style::kKinds> make_all() {
    std::array<Style, Style::kKinds> all{};
    for (int kind = 0; kind < Style::kKinds; kind++) all[static_cast<size_t>(kind)] = make(kind);
    return all;
}
constexpr std::array<Style, Style::kKinds> kStyles = make_all();

}  // namespace

const GroundStyle& style_of(int kind) { return kStyles[static_cast<size_t>(kind)]; }

}  // namespace beyond
