#include "view/flora.h"

#include <algorithm>
#include <iterator>

namespace beyond {

namespace {

using Wayside = Flora::Wayside;
using Moss = MeadowCard;

// The bush of the forest, of which all others are relatives as large as it, and flowers that anybody may have planted
constexpr Tree kBush = {0, 0, 8, 7, 4.2, 0.5, kBushColours, 7.0, 5.4, 4.6, {5, 0, 1}};
constexpr Tree kFlowers = {0, 0, 8, 0, 5.4, 0.6, kSilverColours, 6.0, 9.5, 0, {}, 0, 7.5, 0, kFlowersPicture, kTubPicture, 0, 0, kVioletColours, 0, Tree::kFlowers};
constexpr double kFlowerLeaf = 1.2, kFlowerPetal = 1.8;  // half the width of one
constexpr float kCalm = 0;

struct Shades {
    float of[kColoursOfPlant][3];
};

constexpr Tree crown(double leaf, double radius, double rise, double bulge, int around, int above, LeafForm form, double turned = 0) {
    Tree tree = kBush;
    tree.leaf = leaf;
    tree.radius = radius;
    tree.rise = rise;
    tree.bulge = bulge;
    tree.boughs[0] = around;
    tree.boughs[1] = above;
    tree.form = form;
    tree.turned = turned;
    return tree;
}

constexpr Tree wild(Tree::Kind kind, double leaf, double wide, double rise, double radius, double bud = 0) {
    Tree tree = kFlowers;
    tree.kind = kind;
    tree.picture = kBushPicture;
    tree.colours = kBushColours;
    tree.leaf = leaf;
    tree.bulge = wide;
    tree.rise = rise;
    tree.radius = radius;
    tree.bloom = bud;
    tree.blossoms = kPinkColours;
    return tree;
}

constexpr Tree clipped(double leaf, double radius, double rise) {
    Tree tree = crown(leaf, radius, rise, 0, 7, 0, LeafForm::kNeedles);
    tree.kind = Tree::kClipped;
    return tree;
}

// What an area has of its own. `width` is half that of a leaf.
struct Own {
    Tree bush;
    Shades leaves;       // of the bush, and of the flowers there
    double width;
    Shades blossoms;     // of the flowers
    Wayside wayside;
    PlantColours other = kPlantColours;  // of the bush
    Shades others = {};
    double other_width = 0;
};

constexpr Flora area(const Own& own) {
    Flora flora;
    flora.bush = own.bush;
    flora.flowers = kFlowers;
    flora.wayside = own.wayside;
    flora.calm = kCalm;
    const auto tint = [&](int which, PlantColours colours, const Shades& shades, double width) {
        Flora::Tint& to = flora.tints[which];
        to.colours = colours;
        to.width = static_cast<float>(width);
        for (int i = 0; i < kColoursOfPlant * 3; i++) to.shades[i / 3][i % 3] = shades.of[i / 3][i % 3];
    };
    tint(0, kBushColours, own.leaves, own.width);
    tint(1, kSilverColours, own.leaves, kFlowerLeaf);
    tint(2, kVioletColours, own.blossoms, kFlowerPetal);
    if (own.other != kPlantColours) tint(3, own.other, own.others, own.other_width);
    return flora;
}

constexpr Flora forest() {
    Flora flora;
    flora.bush = kBush;
    flora.flowers = kFlowers;
    return flora;
}

// Leaves: in the shade, in the light, at the tips, and the undersides. Blossoms: in the shade, in the light, at the tips, and the heart
constexpr Flora kFloras[] = {
    forest(),
    // 1: the castle. Gardeners keep its bushes round, dark and cool.
    area({clipped(3.0, 7.4, 6.8), {{{0.035f, 0.150f, 0.125f}, {0.095f, 0.315f, 0.250f}, {0.290f, 0.520f, 0.420f}, {0.400f, 0.600f, 0.520f}}}, 1.25,
          {{{0.500f, 0.560f, 0.620f}, {0.800f, 0.840f, 0.860f}, {0.960f, 0.970f, 0.950f}, {0.930f, 0.760f, 0.300f}}}, {}}),
    // 2: its basement. A cushion of moss
    area({crown(2.9, 7.4, 4.0, 4.3, 6, 2, LeafForm::kSprig), {{{0.060f, 0.105f, 0.055f}, {0.205f, 0.300f, 0.150f}, {0.420f, 0.520f, 0.250f}, {0.500f, 0.580f, 0.360f}}}, 1.35,
          {{{0.260f, 0.240f, 0.440f}, {0.460f, 0.450f, 0.680f}, {0.680f, 0.700f, 0.900f}, {0.860f, 0.800f, 0.500f}}}, {0.9, 0, 0, 1, Moss::kDeep}}),
    // 3: its prison. The same without much light, and straw has got into it.
    area({crown(3.0, 7.3, 4.4, 4.3, 6, 2, LeafForm::kSprig, 0.16), {{{0.095f, 0.100f, 0.080f}, {0.270f, 0.285f, 0.210f}, {0.490f, 0.495f, 0.350f}, {0.570f, 0.580f, 0.440f}}}, 1.40,
          {{{0.400f, 0.280f, 0.320f}, {0.640f, 0.500f, 0.520f}, {0.840f, 0.740f, 0.720f}, {0.700f, 0.600f, 0.360f}}}, {0.6, 0, 0, 1, Moss::kDeep},
          kVineColours, {{{0.300f, 0.220f, 0.090f}, {0.560f, 0.450f, 0.200f}, {0.800f, 0.690f, 0.360f}, {0.840f, 0.760f, 0.500f}}}, 1.40}),
    // 4: the catacombs. It has died long ago.
    area({crown(4.7, 6.6, 5.6, 4.4, 5, 0, LeafForm::kNeedles), {{{0.125f, 0.090f, 0.065f}, {0.360f, 0.280f, 0.180f}, {0.600f, 0.500f, 0.330f}, {0.650f, 0.560f, 0.410f}}}, 2.1,
          {{{0.360f, 0.240f, 0.180f}, {0.600f, 0.460f, 0.340f}, {0.800f, 0.700f, 0.540f}, {0.400f, 0.260f, 0.160f}}}, {}}),
    // 5: the sewers
    area({wild(Tree::kReeds, 1, 0, 15.5, 6.0), {{{0.030f, 0.130f, 0.100f}, {0.130f, 0.350f, 0.200f}, {0.470f, 0.640f, 0.290f}, {0.500f, 0.680f, 0.420f}}}, 0.72,
          {{{0.500f, 0.340f, 0.050f}, {0.840f, 0.660f, 0.140f}, {0.970f, 0.880f, 0.400f}, {0.700f, 0.440f, 0.080f}}}, {0.8, 0, 0.14, 0.86, Moss::kSlime, 0.2, true}}),
    // 6: the village, where all that grows gets sun and water
    // Its soil is dark, so its bushes are lighter than others, and so are the balls in their tubs.
    area({crown(4.6, 6.9, 5.6, 4.7, 5, 0, LeafForm::kPointed), {{{0.180f, 0.430f, 0.100f}, {0.370f, 0.650f, 0.180f}, {0.680f, 0.840f, 0.340f}, {0.780f, 0.880f, 0.520f}}}, 2.2,
          {{{0.460f, 0.200f, 0.360f}, {0.760f, 0.440f, 0.620f}, {0.940f, 0.740f, 0.840f}, {0.950f, 0.760f, 0.260f}}}, {1, 0.32, 0.18, 0.18, Moss::kFresh, 0.6, false, true, true},
          kNeedleColours, {{{0.140f, 0.350f, 0.180f}, {0.290f, 0.590f, 0.290f}, {0.600f, 0.820f, 0.450f}, {0.660f, 0.850f, 0.550f}}}, 1.9}),
    // 7: the desert. Thick leaves that keep their water
    area({wild(Tree::kRosette, 8.6, 0.36, 0, 6.0), {{{0.100f, 0.200f, 0.170f}, {0.270f, 0.460f, 0.390f}, {0.640f, 0.740f, 0.560f}, {0.860f, 0.800f, 0.560f}}}, 1.95,
          {{{0.500f, 0.180f, 0.060f}, {0.860f, 0.400f, 0.140f}, {0.980f, 0.680f, 0.340f}, {0.500f, 0.220f, 0.080f}}}, {0.35, 0.9, 0, 0, Moss::kDry}}),
    // 8: the ruins. Dry and torn, and some of its leaves are yellow already
    area({crown(4.8, 6.5, 5.4, 4.5, 5, 0, LeafForm::kLobed, 0.20), {{{0.130f, 0.140f, 0.050f}, {0.340f, 0.370f, 0.130f}, {0.600f, 0.590f, 0.270f}, {0.660f, 0.660f, 0.440f}}}, 2.4,
          {{{0.420f, 0.160f, 0.120f}, {0.700f, 0.340f, 0.240f}, {0.880f, 0.600f, 0.440f}, {0.780f, 0.620f, 0.240f}}}, {0.8, 0.45, 0.10, 0.45, Moss::kDry, 0.9, true},
          kVineColours, {{{0.340f, 0.220f, 0.060f}, {0.640f, 0.470f, 0.150f}, {0.860f, 0.720f, 0.350f}, {0.900f, 0.780f, 0.500f}}}, 2.4}),
    // 9: the temple under water. Broad leaves, and buds like corals
    area({wild(Tree::kRosette, 7.8, 0.62, 0, 6.0, 1.3), {{{0.015f, 0.170f, 0.190f}, {0.060f, 0.400f, 0.400f}, {0.340f, 0.720f, 0.640f}, {0.500f, 0.800f, 0.760f}}}, 3.0,
          {{{0.140f, 0.400f, 0.460f}, {0.420f, 0.720f, 0.740f}, {0.780f, 0.940f, 0.900f}, {0.960f, 0.720f, 0.600f}}}, {0.6, 0, 0, 1, Moss::kSea},
          kPinkColours, {{{0.550f, 0.240f, 0.200f}, {0.850f, 0.520f, 0.420f}, {0.970f, 0.760f, 0.660f}, {0.980f, 0.860f, 0.600f}}}, 2.1}),
    // 10: the mines. Pale for want of light, and dust lies on it.
    area({crown(3.2, 5.6, 5.2, 4.2, 5, 1, LeafForm::kSprig), {{{0.170f, 0.150f, 0.120f}, {0.390f, 0.370f, 0.280f}, {0.680f, 0.660f, 0.510f}, {0.740f, 0.720f, 0.600f}}}, 1.8,
          {{{0.460f, 0.400f, 0.320f}, {0.720f, 0.660f, 0.540f}, {0.900f, 0.860f, 0.740f}, {0.800f, 0.560f, 0.240f}}}, {0.35, 0, 0, 1, Moss::kPale}}),
    // 11: high in the cold. Thorns, some of them red
    area({crown(4.6, 6.8, 5.4, 4.4, 5, 0, LeafForm::kNeedles, 0.12), {{{0.075f, 0.080f, 0.105f}, {0.230f, 0.250f, 0.290f}, {0.520f, 0.550f, 0.580f}, {0.600f, 0.620f, 0.660f}}}, 2.0,
          {{{0.340f, 0.420f, 0.560f}, {0.620f, 0.720f, 0.840f}, {0.880f, 0.940f, 0.980f}, {0.900f, 0.840f, 0.600f}}}, {},
          kVineColours, {{{0.250f, 0.050f, 0.040f}, {0.550f, 0.170f, 0.120f}, {0.780f, 0.250f, 0.180f}, {0.800f, 0.360f, 0.300f}}}, 2.0}),
    // 12 and 13: the fortress. Nobody has planted this.
    area({crown(4.8, 6.6, 5.6, 4.5, 5, 0, LeafForm::kLobed), {{{0.075f, 0.045f, 0.125f}, {0.230f, 0.150f, 0.330f}, {0.500f, 0.390f, 0.610f}, {0.710f, 0.710f, 0.800f}}}, 2.3,
          {{{0.300f, 0.040f, 0.100f}, {0.600f, 0.120f, 0.180f}, {0.860f, 0.340f, 0.320f}, {0.900f, 0.660f, 0.260f}}}, {}}),
};

}  // namespace

const Flora& flora_of(int floor) {
    constexpr int kLast = static_cast<int>(std::size(kFloras)) - 1;
    return kFloras[floor < 0 || floor > kLast + 1 ? 0 : std::min(floor, kLast)];
}

}  // namespace beyond
