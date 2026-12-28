#include "view/flora.h"

#include <algorithm>
#include <iterator>

namespace beyond {

namespace {

using Wayside = Flora::Wayside;
using Moss = MeadowCard;

// The bush of the forest, of which all others are relatives as large as it, and flowers that anybody may have planted
constexpr Tree kBush = {0, 0, 8, 7, 4.2, 0.5, kBushColours, 7.0, 5.4, 4.6, {5, 0, 1}};
constexpr Tree kFlowers = {0, 0, 8, 0, 5.4, 0.6, kSilverColours, 6.0, 9.5, 0, {}, 0, 7.5, 0, kFlowersPicture, kTubPicture, 0, false, kVioletColours, 0, Tree::kFlowers};
constexpr double kFlowerLeaf = 1.2, kFlowerPetal = 1.8;  // half the width of one
constexpr float kCalm = 0;

struct Shades {
    float of[kColoursOfPlant][3];
};

// The game draws the same bush everywhere: a leaf green ball of eight lobes, of which the middle one is the lightest. So does every area here,
// with leaves of its own.
constexpr Tree lobed(double leaf, LeafForm form, double radius = 7.6, double rise = 5.4) {
    Tree tree = kBush;
    tree.kind = Tree::kLobed;
    tree.leaf = leaf;
    tree.form = form;
    tree.radius = radius;
    tree.rise = rise;
    tree.boughs[0] = 8;
    return tree;
}

// Violet with pale tips and a yellow heart, as the game draws them on every floor
constexpr Shades kViolet = {{{0.300f, 0.200f, 0.440f}, {0.540f, 0.410f, 0.700f}, {0.700f, 0.680f, 0.930f}, {0.950f, 0.760f, 0.260f}}};

// What an area has of its own. `width` is half that of a leaf.
struct Own {
    Tree bush;
    Shades leaves;       // of the bush, and of the flowers there
    double width;
    Wayside wayside;
    PlantColours other = kPlantColours;  // something else that grows only there
    Shades others = {};
    double other_width = 0;
    Shades blossoms = kViolet;           // of the flowers
};

constexpr void put_tint(Flora::Tint& to, PlantColours colours, const Shades& shades, double width) {
    to.colours = colours;
    to.width = static_cast<float>(width);
    for (int i = 0; i < kColoursOfPlant * 3; i++) to.shades[i / 3][i % 3] = shades.of[i / 3][i % 3];
}

constexpr Flora area(const Own& own) {
    Flora flora;
    flora.bush = own.bush;
    flora.flowers = kFlowers;
    flora.wayside = own.wayside;
    flora.calm = kCalm;
    put_tint(flora.tints[0], kBushColours, own.leaves, own.width);
    put_tint(flora.tints[1], kSilverColours, own.leaves, kFlowerLeaf);
    put_tint(flora.tints[2], kVioletColours, own.blossoms, kFlowerPetal);
    if (own.other != kPlantColours) put_tint(flora.tints[3], own.other, own.others, own.other_width);
    return flora;
}

constexpr Flora forest() {
    Flora flora;
    flora.bush = kBush;
    flora.flowers = kFlowers;
    flora.is_wild = true;
    // Its other trees (forest_trees.h): an oak is olive, a lime lighter, a willow silvery, a fir nearly blue, and the oldest one pale. All of them are as dark as the game's
    // own tree and close to its green.
    put_tint(flora.tints[0], kOakColours, {{{0.096f, 0.288f, 0.115f}, {0.156f, 0.420f, 0.170f}, {0.360f, 0.605f, 0.232f}, {0.520f, 0.680f, 0.395f}}}, 2.6);
    put_tint(flora.tints[1], kLimeColours, {{{0.100f, 0.340f, 0.130f}, {0.185f, 0.525f, 0.205f}, {0.440f, 0.780f, 0.310f}, {0.600f, 0.840f, 0.500f}}}, 2.1);
    put_tint(flora.tints[2], kWillowColours, {{{0.100f, 0.270f, 0.170f}, {0.258f, 0.500f, 0.322f}, {0.640f, 0.840f, 0.560f}, {0.740f, 0.880f, 0.700f}}}, 2.2);
    put_tint(flora.tints[3], kFirColours, {{{0.048f, 0.215f, 0.150f}, {0.090f, 0.385f, 0.262f}, {0.240f, 0.560f, 0.390f}, {0.310f, 0.590f, 0.450f}}}, 3.0);
    put_tint(flora.tints[4], kAncientColours, {{{0.105f, 0.265f, 0.120f}, {0.180f, 0.400f, 0.180f}, {0.390f, 0.580f, 0.260f}, {0.520f, 0.660f, 0.420f}}}, 2.4);
    return flora;
}

// Leaves: in the shade, in the light, at the tips, and the undersides
constexpr Flora kFloras[] = {
    forest(),
    // 1: the castle. Gardeners keep its bushes close and cool.
    area({lobed(2.9, LeafForm::kSprig, 7.2, 6.0), {{{0.059f, 0.255f, 0.110f}, {0.140f, 0.440f, 0.220f}, {0.440f, 0.680f, 0.420f}, {0.500f, 0.710f, 0.510f}}}, 1.25, {}}),
    // 2: its basement. A cushion as soft as moss
    area({lobed(3.0, LeafForm::kSprig, 7.8, 4.4), {{{0.109f, 0.302f, 0.100f}, {0.260f, 0.520f, 0.200f}, {0.560f, 0.760f, 0.400f}, {0.620f, 0.790f, 0.490f}}}, 1.35, {0.9, 0, 0, 1, Moss::kDeep}}),
    // 3: its prison. The same without much light
    area({lobed(3.6, LeafForm::kPointed, 7.2, 4.6), {{{0.134f, 0.284f, 0.170f}, {0.320f, 0.490f, 0.340f}, {0.620f, 0.730f, 0.540f}, {0.680f, 0.760f, 0.630f}}}, 1.70, {0.6, 0, 0, 1, Moss::kDeep}}),
    // 4: the catacombs. Pale, and nobody has watered it for long
    area({lobed(4.0, LeafForm::kLobed, 6.8, 5.2), {{{0.168f, 0.319f, 0.160f}, {0.400f, 0.550f, 0.320f}, {0.700f, 0.790f, 0.520f}, {0.760f, 0.820f, 0.610f}}}, 2.0, {}}),
    // 5: the sewers. Smooth and wet
    area({lobed(4.4, LeafForm::kPointed, 7.0, 5.2), {{{0.042f, 0.290f, 0.155f}, {0.100f, 0.500f, 0.310f}, {0.400f, 0.740f, 0.510f}, {0.460f, 0.770f, 0.600f}}}, 2.1, {0.8, 0, 0.14, 0.86, Moss::kSlime, 0.2, true}}),
    // 6: the village, where all that grows gets sun and water
    area({lobed(4.2, LeafForm::kPointed, 7.8, 5.8), {{{0.101f, 0.360f, 0.130f}, {0.240f, 0.620f, 0.260f}, {0.540f, 0.860f, 0.460f}, {0.600f, 0.890f, 0.550f}}}, 2.1,
          {1, 0.32, 0.18, 0.18, Moss::kFresh, 0.6, false, true, true, true},
          kNeedleColours, {{{0.110f, 0.410f, 0.240f}, {0.270f, 0.730f, 0.420f}, {0.590f, 0.990f, 0.600f}, {0.700f, 1.040f, 0.720f}}}, 1.9,
          {{{0.290f, 0.190f, 0.360f}, {0.560f, 0.420f, 0.640f}, {0.680f, 0.740f, 0.900f}, {0.950f, 0.760f, 0.260f}}}}),
    // 7: the desert. Few thick leaves
    area({lobed(5.0, LeafForm::kPointed, 6.8, 5.0), {{{0.130f, 0.336f, 0.120f}, {0.310f, 0.580f, 0.240f}, {0.610f, 0.820f, 0.440f}, {0.670f, 0.850f, 0.530f}}}, 2.7, {0.35, 0.9, 0, 0, Moss::kDry}}),
    // 8: the ruins. Leaves with three points, like the ivy on their walls
    area({lobed(4.4, LeafForm::kLobed, 7.0, 5.4), {{{0.105f, 0.348f, 0.075f}, {0.250f, 0.600f, 0.150f}, {0.550f, 0.840f, 0.350f}, {0.610f, 0.870f, 0.440f}}}, 2.2, {0.8, 0.45, 0.10, 0.45, Moss::kDry, 0.9, true}}),
    // 9: the temple under water. Broad and cool
    area({lobed(4.8, LeafForm::kPointed, 7.0, 5.0), {{{0.059f, 0.336f, 0.200f}, {0.140f, 0.580f, 0.400f}, {0.440f, 0.820f, 0.600f}, {0.500f, 0.850f, 0.690f}}}, 2.8, {0.6, 0, 0, 1, Moss::kSea}}),
    // 10: the mines. Dust lies on it. Nothing grows along the ways, where the game has bare rock.
    area({lobed(3.2, LeafForm::kSprig, 6.8, 5.2), {{{0.126f, 0.255f, 0.125f}, {0.300f, 0.440f, 0.250f}, {0.600f, 0.680f, 0.450f}, {0.660f, 0.710f, 0.540f}}}, 1.5, {}}),
    // 11: high in the cold. Small hard leaves
    area({lobed(3.4, LeafForm::kPointed, 6.8, 5.4), {{{0.126f, 0.325f, 0.210f}, {0.300f, 0.560f, 0.420f}, {0.600f, 0.800f, 0.620f}, {0.660f, 0.830f, 0.710f}}}, 1.6, {}}),
    // 12 and 13: the fortress. Nobody has planted this.
    area({lobed(4.6, LeafForm::kLobed, 7.0, 5.6), {{{0.084f, 0.267f, 0.130f}, {0.200f, 0.460f, 0.260f}, {0.500f, 0.700f, 0.460f}, {0.560f, 0.730f, 0.550f}}}, 2.3, {}}),
};

}  // namespace

const Flora& flora_of(int floor) {
    constexpr int kLast = static_cast<int>(std::size(kFloras)) - 1;
    return kFloras[floor < 0 || floor > kLast + 1 ? 0 : std::min(floor, kLast)];
}

}  // namespace beyond
