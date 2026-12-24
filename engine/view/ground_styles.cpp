#include "view/ground_styles.h"

#include <array>
#include <cstddef>

namespace beyond {

namespace {

using Style = GroundStyle;

// Moss in different places: in a cellar it needs the water along the walls, outdoors it grows wherever nobody walks.
constexpr Style::Cover kCellarMoss{0x323c2b, 0x505936, -0.66f, 0.80f, 1.00f, 0.20f, 0}, kFreshMoss{0x4c5534, 0x707645, -0.20f, 0.85f, 0.55f, 0.20f, 0};
constexpr Style::Cover kDryMoss{0x474f35, 0x676c45, -0.34f, 0.90f, 0.60f, 0.22f, 0}, kCellMoss{0x3b4632, 0x59664a, -0.10f, 0.75f, 0.45f, 0.16f, 0};
constexpr Style::Cover kSlime{0x35432e, 0x5a6a40, -0.06f, 0.85f, 0.75f, 0.12f, 0.72f, 0.40f}, kAlgae{0x35504a, 0x55726a, -0.55f, 0.70f, 0.75f, 0.06f, 0.75f, 0.40f};
constexpr Style::Cover kDust{0x675e51, 0x877c6a, -0.42f, 0.55f, 0.95f, 0.09f, 0, 0.08f, 1.0f}, kSoot{0x2b2421, 0x41362f, -0.55f, 0.55f, 0.90f, 0.08f, 0, 0.15f, 1.3f};

constexpr Style stones(uint32_t colour, float own) {
    Style to;
    to.sort = Style::kStones;
    to.tint.colour = colour;
    to.tint.own = own;
    to.tint.tones = 0.13f;
    to.tint.hues = 0.045f;
    to.shape.cracked = 0.015f;
    return to;
}

// Slabs that masters have laid
constexpr Style slabs(uint32_t colour, float own) {
    Style to = stones(colour, own);
    to.laying.aside = 0.12f, to.laying.chipped = 0.06f, to.laying.lift = 0.12f, to.laying.tilt = 0.016f;
    to.shape.bevel = 1.0f, to.shape.deep = 0.40f, to.shape.cracked = 0.05f;
    to.tint.rim = 0.06f, to.tint.shade = 0.16f;
    return to;
}

// Round ones, set in earth
constexpr Style cobbles(uint32_t colour, float own) {
    Style to = stones(colour, own);
    Style::Laying& laying = to.laying;
    laying.way = Style::kDrawn, laying.gap = -0.70f, laying.uneven = 0.35f, laying.far = 20, laying.aside = 1.8f, laying.sizes = 0.25f, laying.fewer = 0.07f;
    laying.round = 2.2f, laying.lift = 0.16f, laying.tilt = 0.035f;
    Style::Shape& shape = to.shape;
    shape.bevel = 1.9f, shape.deep = 0.62f, shape.dome = 0.34f, shape.rough = 0.12f, shape.wobble = 0.30f, shape.cracked = 0.02f;
    to.tint.hues = 0.05f, to.tint.rim = 0.07f, to.tint.shade = 0.24f;
    to.gloss = 0.34f, to.polish = 0.10f;
    to.joint = {0x302f33, 0x4e4a45, -0.5f, 0.12f, 0.30f, false, 0};
    return to;
}

// Flat ones of no shape, as they came out of the quarry
constexpr Style flags(uint32_t colour, float own) {
    Style to = stones(colour, own);
    Style::Laying& laying = to.laying;
    laying.gap = 0.42f, laying.uneven = 0.60f, laying.far = 13, laying.aside = 1.3f, laying.fewer = 0.36f, laying.round = 1.5f, laying.lift = 0.28f, laying.tilt = 0.034f;
    Style::Shape& shape = to.shape;
    shape.bevel = 1.3f, shape.deep = 0.50f, shape.dome = 0.05f, shape.rough = 0.15f, shape.wobble = 0.30f, shape.cracked = 0.05f;
    to.tint.rim = 0.07f, to.tint.shade = 0.20f;
    to.gloss = 0.16f, to.polish = 0.18f;
    to.joint = {0x34322d, 0x57544a, -0.60f, 0.12f, 0.45f, true, 0};
    return to;
}

constexpr Style bricks(uint32_t colour, float own) {
    Style to = stones(colour, own);
    Style::Laying& laying = to.laying;
    laying.way = Style::kCourses, laying.gap = 0.36f, laying.uneven = 0.60f, laying.round = 1.4f, laying.lift = 0.20f, laying.tilt = 0.030f;
    Style::Shape& shape = to.shape;
    shape.bevel = 1.4f, shape.deep = 0.50f, shape.dome = 0.12f, shape.rough = 0.14f, shape.wobble = 0.22f, shape.cracked = 0.03f;
    to.tint.rim = 0.06f, to.tint.shade = 0.24f;
    to.gloss = 0.40f, to.polish = 0.10f;
    to.joint = {0x262a29, 0x3f453b, -0.60f, 0.12f, 0.36f, false, 0};
    to.cover = kSlime;
    to.damp = 0.9f, to.pools = 0.8f;
    return to;
}

constexpr Style glazed(uint32_t colour, float own) {
    Style to = stones(colour, own);
    Style::Laying& laying = to.laying;
    laying.way = Style::kDrawn, laying.gap = -0.35f, laying.uneven = 0.20f, laying.far = 20, laying.round = 1.0f, laying.broken = 0.5f, laying.lift = 0.06f, laying.tilt = 0.008f, laying.slant = 0.030f;
    Style::Shape& shape = to.shape;
    shape.bevel = 1.1f, shape.deep = 0.34f, shape.dome = 0.10f, shape.rough = 0.03f, shape.wobble = 0.05f, shape.cracked = 0.02f, shape.carved = 0.14f;
    to.tint.tones = 0.12f, to.tint.hues = 0.07f, to.tint.rim = 0.10f, to.tint.shade = 0.22f;
    to.gloss = 0.86f, to.polish = 0;
    to.joint = {0x2f3b40, 0x54646a, -0.45f, 0.06f, 0.20f, false, 0};
    to.cover = kAlgae;
    to.damp = 0.8f, to.pools = 0.8f;
    return to;
}

// Each lies a little on the next one.
constexpr Style scales(uint32_t colour, float own) {
    Style to = glazed(colour, own);
    to.laying.way = Style::kScaly, to.laying.gap = 0.18f, to.laying.slant = 0.045f;
    to.shape.carved = 0;
    return to;
}

// Broken out of black or brown rock, with sharp edges
constexpr Style rocks(uint32_t colour, float own) {
    Style to = stones(colour, own);
    Style::Laying& laying = to.laying;
    laying.gap = 0.32f, laying.uneven = 0.70f, laying.far = 13, laying.aside = 1.5f, laying.fewer = 0.35f, laying.round = 0.30f, laying.lift = 0.36f, laying.tilt = 0.050f;
    Style::Shape& shape = to.shape;
    shape.bevel = 0.8f, shape.deep = 0.64f, shape.dome = 0, shape.rough = 0.12f, shape.wobble = 0.18f, shape.fold = 0.080f, shape.cracked = 0.07f;
    to.tint.rim = 0.11f, to.tint.shade = 0.24f;
    to.gloss = 0.40f, to.polish = 0.15f;
    to.joint = {0x1f1e24, 0x36343d, -0.80f, 0.14f, 0.30f, false, 0};
    return to;
}

// Cut without a flaw, with silver between the slabs
constexpr Style marble(uint32_t colour, float own) {
    Style to = stones(colour, own);
    Style::Laying& laying = to.laying;
    laying.gap = 0.50f, laying.uneven = 0, laying.round = 0.35f, laying.broken = 0.3f, laying.lift = 0.02f, laying.tilt = 0.003f;
    Style::Shape& shape = to.shape;
    shape.bevel = 0.5f, shape.deep = 0.10f, shape.dome = 0, shape.rough = 0.012f, shape.wobble = 0.03f, shape.cracked = 0.01f;
    to.tint.tones = 0.08f, to.tint.hues = 0.03f, to.tint.rim = 0.04f, to.tint.veins = 0.5f;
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
constexpr Style::Weave kRed{0x6d3038, 0x4c1f25, 0x94624a, 0xb78c3a, 0.6f};
constexpr Style::Weave kDusk{0x45435f, 0x553a62, 0xc58c44, 0xc8944a, 0.6f, false, true};
constexpr Style::Weave kWeaves[Style::kAreas] = {
    kRed, kRed, kRed, {0x645c40, 0x453e2a, 0x857a58, 0x8a7d60, 0}, kRed, kRed,
    {0x693133, 0x4b2526, 0x8d5f4c, 0x9b7848, 0.5f}, {0x55534f, 0x3d3c3a, 0x6f7560, 0x68745a, 0}, {0x41588c, 0x2f406c, 0x6f8bab, 0x8f949c, 0.6f},
    {0x365f3c, 0x29472e, 0x6b8a60, 0x9a6b4a, 0.6f}, {0x4b4c5e, 0x38394a, 0x6b6a72, 0x63646c, 0.7f}, {0x6a2b36, 0x471c26, 0x865058, 0x8f8f9e, 0.8f},
};

constexpr Style make(int kind) {
    Style to;
    switch (kind) {
        case Style::kCastle: return slabs(0x6b7277, 0.30f);
        case Style::kRose:
            to = slabs(0x736b69, 0.18f);
            to.shape.frame = 2.0f, to.tint.band = 0.10f;
            return to;
        case Style::kCellar:
            to = cobbles(0x424e5b, 0.30f);
            to.cover = kCellarMoss, to.damp = 1, to.pools = 0.58f, to.trickle = 1;
            return to;
        case Style::kPrison:
            to = flags(0x6b6b60, 0.15f);
            to.laying.fewer = 0.20f, to.laying.patchy = 0.22f, to.laying.aside = 1.1f, to.laying.lift = 0.36f, to.laying.tilt = 0.052f;
            to.litter[0] = to.litter[1] = {Style::kStraw, 0.9f, 7};
            return to;
        case Style::kDungeon:
            to = flags(0x5f675e, 0.08f);
            to.laying.fewer = 0.20f, to.laying.patchy = 0.22f, to.laying.aside = 1.1f, to.laying.lift = 0.36f, to.laying.tilt = 0.052f;
            to.cover = kCellMoss, to.damp = 0.8f, to.pools = 0.40f;
            to.litter[0] = {Style::kStraw, 0.9f, 7};
            return to;
        case Style::kWoven:
            to = stones(0x6b6356, 0.12f);
            to.laying.way = Style::kCourses, to.laying.gap = 0.24f, to.laying.uneven = 0.60f, to.laying.round = 0.8f, to.laying.lift = 0.16f, to.laying.tilt = 0.014f;
            to.laying.high = 16, to.laying.least = 16, to.laying.most = 32;
            to.shape.bevel = 1.0f, to.shape.deep = 0.36f, to.shape.dome = 0, to.shape.rough = 0.10f, to.shape.wobble = 0.14f, to.shape.cracked = 0.22f, to.shape.carved = 0.46f;
            to.tint.tones = 0.11f, to.tint.rim = 0.06f, to.tint.shade = 0.16f, to.tint.line = 0.20f;
            to.gloss = 0.12f, to.polish = 0.22f;
            to.joint = {0x39342e, 0x5e574b, -0.50f, 0.12f, 0.24f, true, 0};
            to.cover = kDust;
            to.litter[0] = {Style::kBone, 0.35f, 2}, to.litter[1] = {Style::kChip, 0.5f, 3};
            to.keeps = 0.5f;
            return to;
        case Style::kSewers: return bricks(0x4d5864, 0.20f);
        case Style::kDrains: return bricks(0x625848, 0.20f);
        case Style::kTiles:
            to = stones(0x857c6c, 0.12f);
            to.laying.way = Style::kDrawn, to.laying.gap = -0.30f, to.laying.uneven = 0.30f, to.laying.round = 0.8f, to.laying.lift = 0.12f, to.laying.tilt = 0.014f;
            to.shape.deep = 0.34f, to.shape.dome = 0.04f, to.shape.rough = 0.06f, to.shape.cracked = 0.03f;
            to.tint.small = 0x4f7c78, to.tint.has_small = true;
            to.gloss = 0.34f, to.polish = 0.20f;
            to.joint = {0x4b4238, 0x6f6351, -0.50f, 0.10f, 0.24f, true, 0};
            to.sandy = true, to.keeps = 1;
            return to;
        case Style::kRuins: case Style::kGreyRuins:
            to = flags(kind == Style::kRuins ? 0x676072 : 0x6c6b69, 0.20f);
            to.laying.fewer = 0.70f, to.laying.patchy = 0.55f, to.laying.far = 20, to.laying.lift = 0.40f, to.laying.tilt = 0.046f, to.laying.uneven = 0.8f, to.laying.gap = 0.50f;
            to.shape.cracked = 0.16f, to.shape.wobble = 0.46f, to.shape.rough = 0.26f, to.shape.bevel = 1.5f;
            to.tint.tones = 0.16f, to.tint.hues = 0.07f;
            to.joint = {0x3b352c, 0x5c5342, -0.62f, 0.14f, 0.50f, false, 0};
            to.cover = kDryMoss;
            to.litter[0] = {Style::kLeaf, 0.8f, 4}, to.litter[1] = {Style::kChip, 0.8f, 4};
            to.roots = 0.5f;
            return to;
        case Style::kChevrons:
            to = scales(0x5a737d, 0.25f);
            to.tint.small = 0x657e86, to.tint.has_small = true;
            return to;
        case Style::kShells:
            to = glazed(0x74908e, 0.30f);
            to.litter[0] = {Style::kShell, 0.3f, 2};
            return to;
        case Style::kRock:
            to = rocks(0x625449, 0.10f);
            to.laying.round = 0.9f, to.laying.lift = 0.40f;
            to.shape.bevel = 1.2f, to.shape.rough = 0.30f, to.shape.wobble = 0.42f, to.shape.fold = 0.055f, to.shape.dome = 0.05f;
            to.tint.rim = 0.06f, to.tint.shade = 0.24f;
            to.gloss = 0.10f, to.polish = 0.26f;
            to.joint = {0x2a231e, 0x4b3f35, -0.80f, 0.30f, 0.45f, false, 0};
            to.cover = kSoot;
            to.litter[0] = {Style::kOre, 0.35f, 3}, to.litter[1] = {Style::kChip, 0.6f, 4};
            return to;
        case Style::kBasalt:
            to = rocks(0x46474f, 0.12f);
            to.joint.ember = 1;
            return to;
        case Style::kVeined:
            to = rocks(0x504347, 0.10f);
            to.laying.fewer = 0, to.laying.far = 15;
            to.tint.veins = 0.3f;
            to.joint.ember = 0.8f;
            return to;
        case Style::kMarble: return marble(0x55363c, 0.08f);
        case Style::kInlaid:
            to = marble(0x3a3239, 0.06f);
            to.shape.eight = 11.2f;
            to.tint.small = 0x6c2b39;  // that of the corners
            return to;
        case Style::kScales:
            to = scales(0x57545e, 0.10f);
            to.gloss = 0.30f;
            to.shape.rough = 0.08f, to.shape.wobble = 0.12f;
            to.laying.lift = 0.12f, to.laying.loose = 1;
            to.cover = {}, to.damp = 0, to.pools = 0;
            to.joint = {0x17141c, 0x2c2734, -0.80f, 0.08f, 0.22f, false, 0};
            return to;
        case Style::kPlates:
            to = slabs(0x4e4e52, 0.15f);
            to.laying.way = Style::kDrawn, to.laying.gap = 0.1f, to.laying.aside = 0, to.laying.chipped = 0, to.laying.whole = true;
            to.shape.frame = 2.0f, to.tint.band = 0.14f;
            to.gloss = 0.42f;
            return to;
        case Style::kPavement:
            to = stones(0x97948a, 0);
            to.laying.gap = 0.62f, to.laying.uneven = 0.40f, to.laying.far = 8.5f, to.laying.aside = 1.7f, to.laying.fewer = 0.24f, to.laying.round = 2.2f, to.laying.lift = 0.17f, to.laying.tilt = 0.030f;
            to.shape.bevel = 1.3f, to.shape.deep = 0.46f, to.shape.dome = 0.10f, to.shape.rough = 0.13f, to.shape.wobble = 0.42f, to.shape.cracked = 0.03f;
            to.tint.hues = 0.06f, to.tint.rim = 0.07f, to.tint.shade = 0.24f;
            to.gloss = 0.12f, to.polish = 0.10f;
            to.joint = {0x5d5042, 0x83715b, -0.5f, 0.12f, 0.60f, false, 0};
            to.cover = kFreshMoss;
            to.outdoors = true;
            return to;
        case Style::kCobbled:
            to = cobbles(0x90897b, 0);
            to.joint = {0x5d5042, 0x83715b, -0.5f, 0.12f, 0.30f, false, 0};
            to.cover = kFreshMoss;
            to.outdoors = true;
            return to;
        case Style::kSteps:
            // They lie alone in the earth.
            to = make(Style::kPavement);
            to.tint.colour = 0x8c8474, to.tint.shade = 0.36f, to.tint.rim = 0.10f;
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
            to = slabs(0x7b7e82, 0.15f);
            to.laying.way = Style::kDrawn, to.laying.gap = 0.1f, to.laying.aside = 0, to.laying.whole = true;
            to.shape.bevel = 1.2f, to.shape.deep = 0.55f, to.shape.disc = 4.4f;
            to.gloss = 0.22f;
            return to;
        case Style::kButton:
            to = make(Style::kPotPlate);
            to.shape.disc = 0, to.shape.carved = 0.40f, to.tint.line = 0.25f;
            to.gloss = 0.60f;
            return to;
        case Style::kBoards:
            to = stones(0x75614b, 0);
            to.sort = Style::kWood;
            to.laying.way = Style::kCourses, to.laying.gap = 0.20f, to.laying.uneven = 0.60f, to.laying.round = 0.5f, to.laying.lift = 0.10f, to.laying.tilt = 0.004f, to.laying.least = 34, to.laying.most = 78;
            to.shape.bevel = 0.7f, to.shape.deep = 0.34f, to.shape.dome = 0, to.shape.rough = 0.03f, to.shape.wobble = 0.03f, to.shape.cracked = 0;
            to.tint.hues = 0.05f, to.tint.rim = 0.04f, to.tint.shade = 0.30f;
            to.gloss = 0.16f, to.polish = 0.30f;
            to.joint = {0x15110d, 0x292019, -1.0f, 0.05f, 0.20f, false, 0};
            return to;
        case Style::kDunes:
            to = earth(Style::kSand, {0x8e7d62, 0xab9a7b});
            to.keeps = 1;
            return to;
        case Style::kGarden:
            to = earth(Style::kSoil, {0x473c33, 0x76685a});
            to.outdoors = true;
            return to;
        case Style::kTrodden:
            to = earth(Style::kPath, {0x6e5f4d, 0x978672, 0, 1});
            to.outdoors = true;
            return to;
        case Style::kClay: return earth(Style::kPath, {0x5a4e43, 0x7e6f60, 0.004f, 0, 0.8f});
        case Style::kGravel:
            to = earth(Style::kPath, {0x3f3732, 0x645950, 0, 0, 1.6f, 1});
            to.cover = kSoot;
            return to;
        case Style::kSpikes: return soft(Style::kTeeth);
        case Style::kUpward: case Style::kDownward: case Style::kLeftward: case Style::kRightward:
            to = soft(Style::kPiece);
            to.moves = static_cast<uint8_t>(1 + kind - Style::kPieces);
            return to;
        case Style::kSwitch: case Style::kSwitchDown: case Style::kWarp: return soft(Style::kPiece);
        case Style::kRug: return cloth(Style::kCloth, {0x7a5f42, 0x4a3a2f, 0x927249, 0x5d4836, 0, true});
        case Style::kArcade: return cloth(Style::kCloth, kDusk);
        case Style::kArcadeHem: return cloth(Style::kHem, kDusk);
        case Style::kWaxed:
            // Somebody polishes them every evening.
            to = marble(0x3a3a50, 0);
            to.tint.veins = 0.15f, to.tint.rim = 0.10f;
            to.shape.bevel = 0.8f, to.shape.deep = 0.16f;
            to.gloss = 0.96f;
            to.joint = {0x1b1a26, 0x272634, -0.30f, 0.05f, 0.35f, false, 0};
            return to;
        case Style::kRugHem: return cloth(Style::kHem, {0x7a5f42, 0x4a3a2f, 0x927249, 0x5d4836, 0, true});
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
