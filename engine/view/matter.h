// What the game's drawings show: stone, wood, metal, leaves. Every tile of the sheet has a matter (sheet.h) and so has everything that
// stands. This is how each of them catches the light.
#pragma once

#include <cstdint>

namespace beyond {

struct Matter {
    enum Kind : uint8_t {
        kStone,    // cut and worn
        kRough,    // rock and gravel
        kMarble,   // polished
        kGlaze,    // glazed tiles and lacquer
        kWet,      // stone in a damp place
        kPlaster,  // painted walls
        kWood,
        kVarnish,  // wood of furniture
        kCloth,
        kEarth,
        kSand,
        kGrass,
        kLeaves,
        kRoof,     // rows of tiles
        kIron,
        kSteel,
        kGold,
        kClay,
        kGlass,
        kCrystal,
        kBone,
        kFigure,   // skin, hair and clothes
        kArmour,
        kSlime,
        kFire,     // shines by itself
        kLamp,     // iron with a flame: what is drawn as fire shines
        kShade,    // nothing but the soft shade of something on the wall behind it. Red and green run from its middle to its ends, and
                   //   blue is how dark it is
        kKinds,
        kNone = kKinds,  // shows what is below it
    };
};

struct Surface {
    float gloss;     // how strongly a light is seen in it
    float sharp;     // 0 for a wide dull shine, 1 for a mirror
    float metal;     // how much the shine has the colour of the surface. Below 0 for what burns
    float bump;      // how high its drawn structure stands out
    float grain[4];  // how much of each of the four fine structures it shows: stone, wood, earth and cloth
};

constexpr Surface kSurfaces[Matter::kKinds] = {
    {0.20f, 0.40f, 0, 1.00f, {0.34f, 0, 0, 0}},          // stone
    {0.07f, 0.22f, 0, 1.35f, {0.46f, 0, 0.22f, 0}},      // rock
    {0.70f, 0.86f, 0, 0.50f, {0.05f, 0, 0, 0}},          // marble
    {0.80f, 0.80f, 0, 0.70f, {0.03f, 0, 0, 0}},          // glaze
    {0.62f, 0.66f, 0, 1.05f, {0.22f, 0, 0, 0}},          // wet stone
    {0.09f, 0.26f, 0, 0.95f, {0.24f, 0, 0, 0}},          // plaster
    {0.14f, 0.34f, 0, 1.05f, {0, 0.52f, 0, 0}},          // wood
    {0.46f, 0.62f, 0, 0.85f, {0, 0.32f, 0, 0}},          // varnish
    {0.03f, 0.10f, 0, 0.60f, {0, 0, 0, 0.50f}},          // cloth
    {0.03f, 0.12f, 0, 1.20f, {0.10f, 0, 0.48f, 0}},      // earth
    {0.05f, 0.14f, 0, 0.90f, {0.14f, 0, 0.26f, 0}},      // sand
    {0.06f, 0.24f, 0, 0.90f, {0, 0, 0.10f, 0}},          // grass
    {0.24f, 0.38f, 0, 0.80f, {0, 0, 0, 0}},              // leaves
    {0.16f, 0.40f, 0, 0.60f, {0.22f, 0, 0, 0}},          // roofs
    {0.62f, 0.52f, 0.55f, 0.95f, {0.16f, 0, 0, 0}},      // iron
    {1.00f, 0.72f, 0.80f, 0.75f, {0.03f, 0, 0, 0}},      // steel
    {1.10f, 0.66f, 1.00f, 0.80f, {0.02f, 0, 0, 0}},      // gold
    {0.42f, 0.55f, 0, 0.75f, {0.14f, 0, 0, 0}},          // clay
    {1.00f, 0.88f, 0, 0.50f, {0, 0, 0, 0}},              // glass
    {1.00f, 0.84f, 0.25f, 1.10f, {0.03f, 0, 0, 0}},      // crystal
    {0.26f, 0.42f, 0, 0.85f, {0.12f, 0, 0, 0}},          // bone
    {0.10f, 0.30f, 0, 0.80f, {0, 0, 0, 0}},              // figures
    {0.42f, 0.55f, 0.30f, 0.85f, {0, 0, 0, 0}},          // armour
    {0.85f, 0.70f, 0, 0.60f, {0, 0, 0, 0}},              // slime
    {0, 0, -2, 0, {0, 0, 0, 0}},                         // fire
    {0.62f, 0.52f, -1, 0.95f, {0.10f, 0, 0, 0}},         // lamps
    {0, 0, 0, 0, {0, 0, 0, 0}},                          // shade
};

}  // namespace beyond
