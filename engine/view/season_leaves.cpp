#include "view/season_leaves.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/cells.h"
#include "view/chance.h"
#include "view/hedge_form.h"
#include "view/leaves.h"

namespace beyond {

namespace {

struct Autumn {
    PlantColours first, second, third;
    float of_first, of_second, bare;
};
// Trees and bushes with leaves, gold, red, orange, still half green, and two that lose most of them
constexpr Autumn kOfLeaves[] = {
    {kGoldLeaves, kOrangeLeaves, kLateLeaves, 0.74f, 0.14f, 0.10f}, {kRedLeaves, kOrangeLeaves, kGoldLeaves, 0.68f, 0.24f, 0.14f},   {kOrangeLeaves, kGoldLeaves, kRedLeaves, 0.64f, 0.28f, 0.20f},
    {kLateLeaves, kGoldLeaves, kOrangeLeaves, 0.50f, 0.42f, 0.0f},  {kCopperLeaves, kOrangeLeaves, kGoldLeaves, 0.58f, 0.30f, 0.80f}, {kRedLeaves, kCopperLeaves, kOrangeLeaves, 0.66f, 0.24f, 0.70f},
};
// Those that blossom have leaves of the same hue, so that one still knows a pink one from a red one.
constexpr Autumn kOfPink[] = {
    {kPinkColours, kRedLeaves, kOrangeLeaves, 0.62f, 0.30f, 0.06f},    {kPinkColours, kOrangeLeaves, kGoldLeaves, 0.46f, 0.38f, 0.22f}, {kPinkColours, kGoldLeaves, kOrangeLeaves, 0.50f, 0.36f, 0.10f},
    {kPinkColours, kCopperLeaves, kRedLeaves, 0.48f, 0.36f, 0.72f},    {kRedLeaves, kPinkColours, kCopperLeaves, 0.50f, 0.42f, 0.16f},  {kPinkColours, kLateLeaves, kGoldLeaves, 0.62f, 0.22f, 0.0f},
};
constexpr Autumn kOfRed[] = {{kRedColours, kRedLeaves, kCopperLeaves, 0.66f, 0.26f, 0.12f}, {kRedColours, kCopperLeaves, kOrangeLeaves, 0.72f, 0.18f, 0.34f}};
constexpr Autumn kOfYellow[] = {{kYellowColours, kGoldLeaves, kOrangeLeaves, 0.60f, 0.32f, 0.10f}, {kYellowColours, kOrangeLeaves, kLateLeaves, 0.66f, 0.20f, 0.30f}};

struct Spring {
    float blossoms, white;
};
// Full of white or of rose blossoms, both on one tree, only a few of them, and hardly any
constexpr Spring kOfGreenTrees[] = {{0.80f, 1}, {0.74f, 0.08f}, {0.48f, 1}, {0.66f, 0.52f}, {0.14f, 1}, {0.42f, 0.12f}};
constexpr Spring kOfBushes[] = {{0.42f, 1}, {0.34f, 0.1f}, {0.06f, 1}, {0.50f, 0.8f}, {0.26f, 0.2f}, {0.16f, 1}};
constexpr float kOfBlooming = 0.90f;  // Those that always blossom show some young leaves between.

// Rows of the palette: in the shade, in the light, at the tips, and of undersides or hearts
struct Row {
    PlantColours colours;
    float shades[kColoursOfPlant][3];
    float width;  // half that of a leaf
};
constexpr Row kAutumn[] = {
    {kGoldLeaves, {{0.470f, 0.300f, 0.060f}, {0.960f, 0.680f, 0.170f}, {1.140f, 0.940f, 0.420f}, {1.000f, 0.820f, 0.460f}}, 1.9f},
    {kOrangeLeaves, {{0.440f, 0.175f, 0.050f}, {0.960f, 0.440f, 0.130f}, {1.120f, 0.690f, 0.300f}, {1.000f, 0.680f, 0.380f}}, 1.9f},
    {kRedLeaves, {{0.350f, 0.070f, 0.070f}, {0.830f, 0.225f, 0.160f}, {1.050f, 0.490f, 0.300f}, {0.940f, 0.550f, 0.400f}}, 2.0f},
    {kCopperLeaves, {{0.260f, 0.150f, 0.070f}, {0.600f, 0.375f, 0.165f}, {0.860f, 0.610f, 0.310f}, {0.820f, 0.630f, 0.400f}}, 1.9f},
    {kLateLeaves, {{0.120f, 0.230f, 0.090f}, {0.370f, 0.510f, 0.180f}, {0.670f, 0.760f, 0.340f}, {0.700f, 0.760f, 0.440f}}, 1.9f},
    {kBushColours, {{0.150f, 0.240f, 0.080f}, {0.430f, 0.500f, 0.170f}, {0.730f, 0.740f, 0.330f}, {0.740f, 0.740f, 0.420f}}, 2.1f},
    // Blossoms fade first, and what they leave keeps their hue.
    {kPinkColours, {{0.500f, 0.200f, 0.230f}, {0.900f, 0.500f, 0.500f}, {1.040f, 0.760f, 0.700f}, {0.820f, 0.560f, 0.320f}}, 1.9f},
    {kRedColours, {{0.300f, 0.055f, 0.090f}, {0.640f, 0.160f, 0.190f}, {0.870f, 0.400f, 0.360f}, {0.780f, 0.560f, 0.360f}}, 1.9f},
    {kYellowColours, {{0.500f, 0.290f, 0.080f}, {0.900f, 0.650f, 0.240f}, {1.040f, 0.850f, 0.480f}, {0.660f, 0.360f, 0.130f}}, 1.7f},
    {kVioletColours, {{0.250f, 0.160f, 0.320f}, {0.480f, 0.350f, 0.560f}, {0.640f, 0.570f, 0.760f}, {0.820f, 0.560f, 0.160f}}, 1.8f},
    {kSilverColours, {{0.210f, 0.200f, 0.090f}, {0.470f, 0.430f, 0.200f}, {0.700f, 0.630f, 0.350f}, {0.720f, 0.650f, 0.400f}}, 1.2f},
    // Boughs without leaves are of the last one, as fine as they are.
    {kDryColours, {{0.250f, 0.175f, 0.115f}, {0.480f, 0.360f, 0.240f}, {0.640f, 0.510f, 0.360f}, {0.300f, 0.240f, 0.160f}}, 1.1f},
};
constexpr Row kSpring[] = {
    {kTreeColours, {{0.110f, 0.350f, 0.100f}, {0.390f, 0.760f, 0.230f}, {0.740f, 1.020f, 0.430f}, {0.830f, 1.050f, 0.580f}}, 3.3f},
    {kNeedleColours, {{0.190f, 0.450f, 0.170f}, {0.440f, 0.830f, 0.340f}, {0.780f, 1.070f, 0.560f}, {0.850f, 1.090f, 0.700f}}, 1.9f},
    {kHedgeColours, {{0.160f, 0.450f, 0.140f}, {0.410f, 0.830f, 0.310f}, {0.730f, 1.030f, 0.500f}, {0.800f, 1.050f, 0.620f}}, 1.9f},
    {kVineColours, {{0.180f, 0.470f, 0.150f}, {0.430f, 0.900f, 0.320f}, {0.800f, 1.110f, 0.520f}, {0.900f, 1.120f, 0.700f}}, 2.4f},
    {kBushColours, {{0.150f, 0.430f, 0.130f}, {0.350f, 0.750f, 0.260f}, {0.670f, 0.990f, 0.460f}, {0.740f, 1.010f, 0.580f}}, 2.1f},
    // White ones are a little rosy in the shade, like those of an apple tree.
    {kWhiteColours, {{0.700f, 0.600f, 0.640f}, {0.960f, 0.910f, 0.910f}, {1.060f, 1.050f, 1.020f}, {0.980f, 0.800f, 0.340f}}, 1.9f},
    {kPinkColours, {{0.740f, 0.300f, 0.420f}, {1.110f, 0.590f, 0.730f}, {1.190f, 0.870f, 0.960f}, {1.000f, 0.800f, 0.520f}}, 2.1f},
    {kRedColours, {{0.840f, 0.260f, 0.270f}, {1.210f, 0.550f, 0.580f}, {1.240f, 0.830f, 0.860f}, {1.000f, 0.820f, 0.580f}}, 2.1f},
    {kYellowColours, {{0.980f, 0.520f, 0.120f}, {1.260f, 0.830f, 0.290f}, {1.260f, 1.010f, 0.600f}, {0.880f, 0.450f, 0.120f}}, 1.8f},
};

template <size_t kCount>
const Autumn& one_of(const Autumn (&all)[kCount], int variant) { return all[static_cast<size_t>(variant) % kCount]; }

const Autumn& autumn_of(const Tree& tree, int variant) {
    if (!tree.blooms) return one_of(kOfLeaves, variant);
    return tree.blossoms == kRedColours ? one_of(kOfRed, variant) : tree.blossoms == kYellowColours ? one_of(kOfYellow, variant) : one_of(kOfPink, variant);
}

}  // namespace

double turned_by(const Season& season) { return season.is(Season::kAutumn) ? softly(-0.10, 0.34, static_cast<double>(season.far)) : 0; }
double open_by(const Season& season) {
    const double far = static_cast<double>(season.far);
    return season.is(Season::kSpring) ? softly(-0.15, 0.25, far) * (1 - 0.6 * softly(0.72, 1, far)) : 0;
}

int season_variant(double x, double y) {
    const int column = static_cast<int>(std::floor(x)) / kTile, row = static_cast<int>(std::floor(y)) / kTile;
    return (std::abs(column * 5 + row * 7) + static_cast<int>(1.4 * chance(column, row, 141))) % kTreeVariants;
}

// The two kinds of clipped trees that are green begin with others.
SeasonCrown::SeasonCrown(const Tree& tree, int variant) : tree_(tree), first_(tree.colours), second_(tree.colours), third_(tree.colours) {
    const int which = variant + tree.left % 5;
    if (tree.season.is(Season::kSpring)) {
        const Spring& spring = tree.kind == Tree::kLobed ? kOfBushes[static_cast<size_t>(which) % std::size(kOfBushes)] : kOfGreenTrees[static_cast<size_t>(which) % std::size(kOfGreenTrees)];
        blossoms_ = tree.blooms ? static_cast<double>(kOfBlooming) : static_cast<double>(spring.blossoms) * open_by(tree.season);
        white_ = tree.blooms ? 0 : static_cast<double>(spring.white);
        first_ = second_ = third_ = tree.blooms ? kNeedleColours : tree.colours;
        return;
    }
    if (!tree.season.is(Season::kAutumn)) return;
    const Autumn& autumn = autumn_of(tree, which);
    first_ = autumn.first, second_ = autumn.second, third_ = autumn.third;
    of_first_ = static_cast<double>(autumn.of_first), of_second_ = static_cast<double>(autumn.of_second);
    const double far = static_cast<double>(tree.season.far);
    green_ = 1 - turned_by(tree.season);
    bare_ = std::min(static_cast<double>(autumn.bare) * softly(-0.35, 0.45, far) + 0.22 * softly(0.55, 1, far), 0.86);
    // Somebody lifts the small ones and has to find them, and nobody sees through a large one.
    if (tree.kind == Tree::kLobed || tree.kind == Tree::kCrown) bare_ *= 0.4;
    if (tree.blooms) blossoms_ = 0.36 * (1 - softly(0.40, 1, far));
}

SeasonLeaf SeasonCrown::leaf(double early, double chance) const {
    // One number says all of it: the parts of it that are left over are as even as it was.
    const auto next = [&](double part) {
        const bool is_below = chance < part;
        chance = is_below ? chance / std::max(part, 1e-6) : (chance - part) / std::max(1 - part, 1e-6);
        return is_below;
    };
    if (next(bare_)) return {SeasonLeaf::kGone, first_};
    if (next(blossoms_)) return {SeasonLeaf::kBlossom, tree_.blooms ? tree_.blossoms : next(white_) ? kWhiteColours : kPinkColours};
    if (next(std::clamp(green_ * (1.5 - early), 0.0, 1.0))) return {SeasonLeaf::kGreen, tree_.kind == Tree::kLobed ? tree_.colours : kLateLeaves};
    if (next(of_first_)) return {SeasonLeaf::kGreen, first_};
    return {SeasonLeaf::kGreen, next(of_second_ / std::max(1 - of_first_, 1e-6)) ? second_ : third_};
}

double season_patch_at(double x, double y) {
    constexpr double kWide = 0.42;  // of the patches in which a hedge is lighter or darker
    return std::clamp(1.5 * hedge_tone_at(x * kWide + 700, y * kWide + 300) - 0.25, 0.0, 1.0);
}

// Hedges go from green over gold to copper, and a vine from green to a deep red.
SeasonLeaf leaf_of_hedge(const Season& season, bool roof, double patch, double chance) {
    if (!season.is(Season::kAutumn)) return {SeasonLeaf::kGreen, roof ? kVineColours : kHedgeColours};
    const double far = static_cast<double>(season.far), all = 0.10 + 0.55 * softly(-0.15, 0.55, far) + 0.30 * far;
    const double turned = all + (roof ? 0.80 : 0.62) * (patch - 0.5) + (roof ? 0.42 : 0.40) * (chance - 0.5);
    if (turned < 0.44) return {SeasonLeaf::kGreen, kLateLeaves};
    if (roof) return {SeasonLeaf::kGreen, turned < 0.56 ? kGoldLeaves : turned < 0.72 ? kOrangeLeaves : kRedLeaves};
    return {SeasonLeaf::kGreen, turned < 0.62 ? kGoldLeaves : turned < 0.90 ? kCopperLeaves : kOrangeLeaves};
}

int count_hedge_blossoms(const Season& season, double patch, double chance) {
    constexpr double kMost = 7;
    return static_cast<int>(kMost * open_by(season) * softly(0.25, 0.85, patch) * (0.55 + 0.45 * chance) + chance);
}

Colour fallen_tone(PlantColours colours, const Season& season, double own, bool fresh) {
    const bool autumn = season.is(Season::kAutumn);
    const Row *const first = autumn ? std::begin(kAutumn) : std::begin(kSpring), *const last = autumn ? std::end(kAutumn) : std::end(kSpring);
    const Row* const row = std::find_if(first, last, [&](const Row& one) { return one.colours == colours; });
    const float(&shades)[kColoursOfPlant][3] = (row == last ? first : row)->shades;
    // Petals only get a little darker.
    constexpr float kBrown[3] = {0.40f, 0.26f, 0.13f};
    const auto part = static_cast<float>(own), old = autumn && !fresh ? 0.12f + 0.40f * (part * 7 - std::floor(part * 7)) : 0.0f, light = fresh ? 1.0f : autumn ? 0.80f : 0.86f;
    const auto tone = [&](int k) { return std::min((shades[0][k] + (shades[1][k] - shades[0][k]) * (0.55f + 0.45f * part) + (shades[2][k] - shades[1][k]) * 0.35f * part * part) * light * (1 - old) + kBrown[k] * old, 0.96f); };
    return {tone(0), tone(1), tone(2)};
}

float turf_in(const Season& season) {
    constexpr float kMost = 0.96f;
    return season.is(Season::kAutumn) ? 3 + kMost * static_cast<float>(turned_by(season)) : season.is(Season::kSpring) ? 4 + kMost * static_cast<float>(open_by(season)) : 0;
}

void colour_season(const Season& season, float* colours) {
    const bool spring = season.is(Season::kSpring), autumn = season.is(Season::kAutumn);
    if (!spring && !autumn) return;
    // Rows that are other things in autumn have their own colours from the first day, and what is there on every day changes to them.
    const auto part = static_cast<float>(spring ? 1 - 0.5 * softly(0.75, 1, static_cast<double>(season.far)) : 0.35 + 0.65 * turned_by(season));
    const auto is_other = [&](PlantColours row) { return autumn && (row == kGoldLeaves || row == kOrangeLeaves || row == kRedLeaves || row == kCopperLeaves); };
    const auto put = [&](const Row& row) {
        for (int i = 0; i < kColoursOfPlant; i++) {
            float* const to = colours + (row.colours * kColoursOfPlant + i) * 4;
            for (int k = 0; k < 3; k++) to[k] += (row.shades[i][k] - to[k]) * (is_other(row.colours) ? 1 : part);
            to[3] = row.width;
        }
    };
    if (spring) std::for_each(std::begin(kSpring), std::end(kSpring), put);
    else std::for_each(std::begin(kAutumn), std::end(kAutumn), put);
}

}  // namespace beyond
