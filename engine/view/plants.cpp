#include "view/plants.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/all_around.h"
#include "view/cactus.h"
#include "view/chance.h"
#include "view/clipped.h"
#include "view/crowns.h"
#include "view/flora.h"
#include "view/forest_crowns.h"
#include "view/forest_trees.h"
#include "view/garden.h"
#include "view/hedges.h"
#include "view/leaves.h"
#include "view/lobed.h"
#include "view/wood.h"
#include "view/wood_stock.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;

uint32_t whole(double part, int most) { return static_cast<uint32_t>(std::lround(std::clamp(part, 0.0, 1.0) * most)); }

}  // namespace

const float kPlantPalette[kPlantColours * kColoursOfPlant][3] = {
    // Trees
    {0.070f, 0.310f, 0.150f}, {0.110f, 0.460f, 0.220f}, {0.300f, 0.660f, 0.270f}, {0.500f, 0.740f, 0.460f},
    // Bark, and the moss on it
    {0.240f, 0.160f, 0.100f}, {0.500f, 0.360f, 0.210f}, {0.690f, 0.540f, 0.340f}, {0.200f, 0.440f, 0.170f},
    // Bushes
    {0.080f, 0.330f, 0.100f}, {0.180f, 0.560f, 0.180f}, {0.480f, 0.800f, 0.310f}, {0.640f, 0.840f, 0.500f},
    // Blossoms: of the pink trees and the red bushes, yellow ones, and the violet ones of a flower bed
    {0.660f, 0.280f, 0.380f}, {1.040f, 0.560f, 0.690f}, {1.140f, 0.830f, 0.920f}, {0.960f, 0.760f, 0.540f},
    {0.780f, 0.260f, 0.260f}, {1.160f, 0.540f, 0.560f}, {1.200f, 0.800f, 0.830f}, {0.990f, 0.800f, 0.580f},
    {0.940f, 0.480f, 0.120f}, {1.240f, 0.780f, 0.280f}, {1.250f, 0.980f, 0.580f}, {0.860f, 0.440f, 0.120f},
    {0.300f, 0.200f, 0.440f}, {0.540f, 0.410f, 0.700f}, {0.700f, 0.680f, 0.930f}, {0.850f, 0.690f, 0.110f},
    // Cactuses and their spines
    {0.050f, 0.250f, 0.120f}, {0.130f, 0.430f, 0.190f}, {0.420f, 0.630f, 0.300f}, {0.930f, 0.860f, 0.620f},
    // Tubs
    {0.300f, 0.180f, 0.090f}, {0.560f, 0.370f, 0.190f}, {0, 0, 0}, {0, 0, 0},
    // White blossoms on hedges and roofs of leaves
    {0.560f, 0.690f, 0.560f}, {0.800f, 0.880f, 0.760f}, {0.960f, 0.980f, 0.900f}, {0.950f, 0.760f, 0.260f},
    // No two greens beside each other are the same: hedges are fresh and light, clipped trees dark and cool, the vine on roofs is of a full green,
    // and the leaves below violet blossoms are silvery.
    {0.110f, 0.390f, 0.130f}, {0.330f, 0.720f, 0.290f}, {0.610f, 0.930f, 0.460f}, {0.690f, 0.950f, 0.570f},
    {0.050f, 0.220f, 0.150f}, {0.140f, 0.430f, 0.290f}, {0.400f, 0.680f, 0.470f}, {0.480f, 0.720f, 0.580f},
    {0.130f, 0.430f, 0.150f}, {0.330f, 0.800f, 0.300f}, {0.680f, 1.050f, 0.480f}, {0.800f, 1.080f, 0.680f},
    {0.130f, 0.270f, 0.210f}, {0.340f, 0.510f, 0.400f}, {0.620f, 0.760f, 0.620f}, {0.720f, 0.820f, 0.700f},
    // Thorns, and the dry star on a cactus
    {0.340f, 0.280f, 0.190f}, {0.620f, 0.550f, 0.400f}, {0.780f, 0.710f, 0.550f}, {0.300f, 0.240f, 0.160f},
};
const float kPlantWidths[kPlantColours] = {3.3f, 16, 2.0f, 2.1f, 2.1f, 1.8f, 2.6f, 2.0f, 1.9f, 1.6f, 1.9f, 1.5f, 2.4f, 1.2f, 1.6f};

// --- Corners ---------------------------------------------------------------------------------------------------------

// The shader takes them apart in the same order (kPlantCorner).
Corner PlantCorner::packed() const {
    const uint32_t first = whole((across + 1) / 2, 6) | whole(along, 15) << 3 | whole(own, 63) << 7 |
        static_cast<uint32_t>(std::clamp(high, 0, 127)) << 13;
    const uint32_t second = whole(flex, 31) | static_cast<uint32_t>(bough % kBoughs) << 5 | whole((beside + 1) / 2, 6) << 11 | whole(sway, 15) << 14 |
        static_cast<uint32_t>(form) << 18;
    const uint32_t colour = whole((turned_x * 127 + 128) / 255, 255) | whole((turned_y * 127 + 128) / 255, 255) << 8 | whole(light, 255) << 16 |
        (static_cast<uint32_t>(shape) | static_cast<uint32_t>(colours) << 3) << 24;
    return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), colour, static_cast<float>(first), static_cast<float>(second)};
}

int bough_of(const Corner& corner) { return is_wood(corner) ? 0 : static_cast<int>(corner.v) >> 5 & (PlantCorner::kBoughs - 1); }
int high_of(const Corner& corner) { return !is_wood(corner) ? static_cast<int>(corner.u) >> 13 : is_aloft(corner) ? WoodCorner::kAloft : 0; }

static PlantShape shape_of(const Corner& corner) { return static_cast<PlantShape>(corner.colour >> 24 & 7); }
static LeafForm form_of(const Corner& corner) { return static_cast<LeafForm>(static_cast<int>(corner.v) >> 18); }
static int colours_of(const Corner& corner) { return static_cast<int>(corner.colour >> 27); }  // or which picture
PlantPart part_of(const Corner& corner) {
    const int colours = colours_of(corner);
    switch (shape_of(corner)) {
        case PlantShape::kPicture:
            if (colours == kHedgePicture) return is_inside_hedge(corner) ? PlantPart::kCrown : PlantPart::kNothing;
            if (colours == kForestTrunk || colours == kTubPicture || colours >= kSmoothTrunk) return PlantPart::kNothing;
            return high_of(corner) > 0 ? PlantPart::kCrown : PlantPart::kWhole;
        // Of all that has leaves only those of hedges and of roofs stand on the ground themselves, and they have many colours in autumn.
        case PlantShape::kLeaf: return high_of(corner) == 0 && colours != kSilverColours && colours != kDryColours ? PlantPart::kNothing : PlantPart::kCrown;
        case PlantShape::kBlossom: return colours == kWhiteColours && (high_of(corner) == 0 || form_of(corner) == LeafForm::kClump) ? PlantPart::kNothing : PlantPart::kCrown;
        case PlantShape::kHollow:
        case PlantShape::kDaisy: return PlantPart::kCrown;
        case PlantShape::kBark: return is_aloft(corner) ? PlantPart::kCrown : kind_of_wood(corner) == WoodKind::kSoil || kind_of_wood(corner) == WoodKind::kBlade ? PlantPart::kNothing : PlantPart::kStem;
        default: return PlantPart::kStem;
    }
}
bool find_on_crown(const Corner& corner, float (&on)[2]) {
    const bool is_picture = shape_of(corner) == PlantShape::kPicture;
    if (is_picture ? part_of(corner) != PlantPart::kCrown || colours_of(corner) == kHedgePicture : shape_of(corner) != PlantShape::kHollow) return false;
    constexpr float kFilled = 0.8f;  // so much of its place on the canvas a crown takes
    const int code = static_cast<int>(corner.u);
    on[0] = static_cast<float>(code & 7) / 3 - 1;
    on[1] = static_cast<float>(code >> 3 & 15) / 7.5f - 1;
    if (is_picture) on[0] /= kFilled, on[1] /= kFilled;
    return true;
}

void tint_leaves(std::vector<Corner>& plant, double tone) {
    constexpr uint32_t kFirst = 7, kMost = 63;
    for (Corner& corner : plant) {
        if (is_wood(corner)) continue;
        const uint32_t numbers = static_cast<uint32_t>(corner.u);
        corner.u = static_cast<float>((numbers & ~(kMost << kFirst)) | whole((numbers >> kFirst & kMost) / static_cast<double>(kMost) + tone, kMost) << kFirst);
    }
}

void lean_plant(std::vector<Corner>& plant, double to_east) {
    for (Corner& corner : plant) corner.x += static_cast<float>(to_east * (static_cast<double>(corner.z) + high_of(corner)));
}

void turn_plant(std::vector<Corner>& plant, double middle, double to_west) {
    const double sine = std::sin(to_west * kPi / 180), cosine = std::cos(to_west * kPi / 180);
    const auto turn = [&](double& x, double& y) {
        const double before = x;
        x = before * cosine - y * sine;
        y = before * sine + y * cosine;
    };
    for (Corner& corner : plant) {
        double x = corner.x - middle, y = corner.y, across = (corner.colour & 0xff) - 128.0, down = (corner.colour >> 8 & 0xff) - 128.0;
        turn(x, y);
        turn(across, down);
        corner.x = static_cast<float>(x + middle);
        corner.y = static_cast<float>(y);
        corner.colour = (corner.colour & 0xffff0000u) | whole((across + 128) / 255, 255) | whole((down + 128) / 255, 255) << 8;
        if (is_wood(corner)) turn_wood(corner, to_west);
    }
}

// --- Trees -----------------------------------------------------------------------------------------------------------

namespace {

constexpr Tree kTrees[] = {
    // The large one of the forest
    {93, 76, 32, 51, 6.8, 1, kTreeColours, 27, 19, 11.5, {7, 4, 1}, 11, 17, 6, kForestCrown, kForestTrunk},
    // The village: clipped bushes and pink trees, in low frames of posts
    {34, 82, 16, 21.4, 3.7, 0.2, kNeedleColours, 12.9, 11.0, 0, {7}, 0, 12.6, 0, kGreenCrown, kTubPicture, 11.8, false, kPinkColours, 0, Tree::kClipped},
    {116, 34, 16, 21.4, 3.7, 0.2, kNeedleColours, 12.9, 11.0, 0, {7}, 0, 12.6, 0, kGreenCrown, kTubPicture, 11.8, false, kPinkColours, 0, Tree::kClipped},
    {38, 82, 16, 21.4, 2.9, 0.2, kPinkColours, 12.5, 11.0, 0, {10}, 0, 12.6, 0, kPinkCrown, kTubPicture, 11.8, true, kPinkColours, 0, Tree::kClipped},
    // Bushes in blossom: two red ones, one behind the other, and a small yellow one
    {47, 76, 12, 12.5, 3.0, 0.2, kRedColours, 10.6, 9.0, 0, {5}, 0, 0, 0, kPinkBush, kTubPicture, 0, true, kRedColours, 12.5, Tree::kClipped},
    {45, 76, 8, 10.5, 2.5, 0.2, kYellowColours, 7.3, 9.4, 0, {5}, 0, 0, 0, kYellowPicture, kTubPicture, 0, true, kYellowColours, 0, Tree::kClipped},
    {45, 79, 8, 0, 4, 0, kCactusColours, 6.8, 19.6, 0, {}, 0, 7, 0, kCactusPicture, kTubPicture, 0, false, kYellowColours, 0, Tree::kCactus},
};

constexpr double kInCrown = 0.6;  // so much of a crown's height below its widest place the trunk ends, where one sees it from the side

}  // namespace

const Tree* find_tree(int left, int top) {
    for (const Tree& tree : kTrees) {
        if (tree.left == left && tree.top == top) return &tree;
    }
    return nullptr;
}

std::vector<Tree> all_trees(int floor) {
    std::vector<Tree> all(std::begin(kTrees), std::end(kTrees));
    all.push_back(flora_of(floor).bush);
    all.push_back(flora_of(floor).flowers);
    for (int kind = 1; kind < kForestKinds && floor == 0; kind++) all.push_back(forest_tree(static_cast<ForestKind>(kind)));
    return all;
}

const Tree& large_tree() { return kTrees[0]; }
int variants_of(const Tree& tree) { return tree.trunk > 0 ? kPlantCells[tree.picture].variants : kTreeVariants; }

int Tree::above(PlantPicture shown) const {
    // Some areas have a bush without a crown.
    constexpr int kFromFoot = 21;
    return shown == kBushPicture && !has_crown() ? kFromFoot : kPlantCells[shown].above;
}

Plant grow_tree(const Tree& tree, int variant, const PlantSight& sight, int wood) {
    const int seed = variant * 7919 + tree.left * 131 + tree.top, other = seed + tree.kind * 577;
    if (tree.kind == Tree::kCactus) return {{}, grow_cactus(tree, variant)};
    if (tree.kind == Tree::kFlowers) return {{}, grow_flowers(tree, seed)};
    Plant plant;
    if (tree.trunk > 0) plant.foot = WoodStock::all().wood(wood < 0 ? variant : wood, sight);
    if (tree.trunk > 0 && tree.snows) clear_grass(plant.foot);
    if (tree.trunk > 0) set_bark(plant.foot, tree.bark);
    if (tree.trunk > 0 && tree.kind > Tree::kFlowers) open_top(plant.foot);
    if (tree.tub > 0) plant.foot = grow_tub(tree, seed);
    if (tree.kind == Tree::kClipped || tree.kind == Tree::kLobed) {
        plant.crown = tree.kind == Tree::kLobed ? grow_lobed(tree, seed, variant) : grow_clipped(tree, seed, variant);
        return plant;
    }
    switch (tree.kind) {
        case Tree::kOak: plant.crown = grow_oak(tree, other, sight); break;
        case Tree::kLime: plant.crown = grow_lime(tree, other, sight); break;
        case Tree::kWillow: plant.crown = grow_willow(tree, other, sight); break;
        case Tree::kFir: plant.crown = grow_fir(tree, other, sight); break;
        case Tree::kAncient: plant.crown = grow_ancient(tree, other, sight); break;
        default: plant.crown = grow_crown(tree, seed, {0, sight.sine, sight.cosine}, variant);
    }
    return plant;
}

// --- Pictures --------------------------------------------------------------------------------------------------------

namespace {

// The corners of a net are where the shader finds them again in the picture: in thirds from its middle and in fifteenths of its height.
struct Knot {
    int across = 0, along = 0;
};

class NetMaker {
public:
    NetMaker(const Tree& tree, int variant, const PlantSight& sight, double size) : tree_(tree), variant_(variant), sight_(sight), size_(size) {}
    Plant make();

private:
    template <typename Place>
    void add(std::vector<Corner>& to, Knot first, Knot last, PlantPicture picture, Place&& place) const;
    void place_foot(double across, double up, PlantCorner& corner) const;
    void place_crown(double across, double up, PlantCorner& corner) const;

    const Tree& tree_;
    const int variant_;
    const PlantSight sight_;
    const double size_;
};

// One quad between two knots.
template <typename Place>
void NetMaker::add(std::vector<Corner>& to, Knot first, Knot last, PlantPicture picture, Place&& place) const {
    const PlantCell& cell = kPlantCells[picture];
    for (int k = 0; k < 4; k++) {
        const Knot at{k == 1 || k == 2 ? last.across : first.across, k >= 2 ? last.along : first.along};
        PlantCorner corner;
        corner.shape = PlantShape::kPicture;
        corner.colours = static_cast<PlantColours>(picture);
        corner.across = at.across / 3.0;
        corner.along = at.along / 15.0;
        corner.own = (picture == tree_.foot ? picture_of_trunk(tree_, variant_) : variant_ % cell.variants) / 63.0;
        place(corner.across * cell.width / 2 * size_, (above_middle(tree_, picture, sight_) - corner.along * cell.height) * size_, corner);
        corner.x += tree_.middle;
        to.push_back(corner.packed());
    }
}

// What a tree stands on leans from the ground before it to its trunk.
void NetMaker::place_foot(double across, double up, PlantCorner& corner) const {
    constexpr double kUpright = 1.073;
    corner.x = across;
    corner.z = std::max(up, 0.0) * kUpright * sight_.sine;
    corner.y = (sight_.sine * corner.z - up) / sight_.cosine;
    corner.turned_y = 0.45;
}

// A crown is half of a ball around its lowest boughs. They move the more, the closer to its edge one is.
void NetMaker::place_crown(double across, double up, PlantCorner& corner) const {
    const double second = tree_.behind * sight_.cosine, behind = second > 0 && up > second / 2 ? tree_.behind : 0;
    if (behind > 0) up -= second;
    const int boughs = tree_.boughs[0];
    // The other trees of the forest are no balls: some are taller than wide, and others flat.
    const double radius = tree_.radius + tree_.leaf * 0.45, tall = tree_.kind <= Tree::kFlowers ? radius : std::hypot(tree_.rise * sight_.sine, tree_.radius * sight_.cosine) + tree_.leaf * 0.45;
    const double out = std::hypot(across / radius, up / tall), near = 0.9 * std::min(radius, tall) * std::sqrt(std::max(1 - out * out, 0.0));
    const Vector way{across, near * sight_.sine - up * sight_.cosine, near * sight_.cosine + up * sight_.sine}, normal = unit(way);
    const double turn = std::atan2(way.y, way.x) / (2 * kPi) * boughs + boughs, bough = std::floor(turn);
    corner.x = way.x;
    corner.y = way.y - behind;
    corner.z = way.z;
    corner.high = static_cast<int>(tree_.high);
    corner.turned_x = normal.x;
    corner.turned_y = normal.y;
    corner.flex = tree_.soft * softly(0.30, 1.0, out) * 0.9;
    corner.bough = static_cast<int>(bough) % boughs * 5;
    corner.beside = (turn - bough) * 2 - 1;
    corner.sway = 0.80 + 0.20 * std::min(near / radius, 1.0);
}

Plant NetMaker::make() {
    Plant plant;
    const auto place = [&](double across, double up, PlantCorner& corner) { place_foot(across, up, corner); };
    if (!tree_.has_crown()) {
        add(plant.crown, {-3, 0}, {3, 15}, tree_.picture, [&](double across, double up, PlantCorner& corner) {
            place_foot(across, up, corner);
            corner.sway = tree_.soft * std::clamp(up / 14, 0.0, 1.0);
        });
        return plant;
    }
    if (tree_.trunk > 0) {
        // The trunk, which goes up into the crown however high that is, and its roots, which reach further
        add(plant.foot, {-1, 0}, {1, 5}, tree_.foot, [&](double across, double up, PlantCorner& corner) {
            place_foot(across, up, corner);
            if (sight_.is_low() && corner.along == 0) corner.z = std::max(corner.z, tree_.high - tree_.rise * kInCrown);
        });
        add(plant.foot, {-3, 5}, {3, 15}, tree_.foot, place);
    }
    if (tree_.tub > 0) add(plant.foot, {-3, 0}, {3, 15}, tree_.foot, place);
    const int wide = tree_.trunk > 0 ? 1 : 2, tall = tree_.trunk > 0 ? 3 : 5;
    for (int along = 0; along < 15; along += tall) {
        for (int across = -3; across < 3; across += wide) {
            add(plant.crown, {across, along}, {across + wide, along + tall}, tree_.picture,
                [&](double aside, double up, PlantCorner& corner) { place_crown(aside, up, corner); });
        }
    }
    return plant;
}

}  // namespace

Plant grow_net(const Tree& tree, int variant, const PlantSight& sight, double size) { return NetMaker(tree, variant, sight, size).make(); }

void plant_there(const std::vector<Corner>& plant, double x, double y, double z, bool mirrored, int number, std::vector<Corner>& to) {
    to.reserve(to.size() + plant.size());
    for (Corner corner : plant) {
        if (mirrored) {
            corner.x = -corner.x;
            corner.colour = (corner.colour & ~0xffu) | (256 - std::max<uint32_t>(corner.colour & 0xff, 1u));
            if (is_wood(corner)) mirror_wood(corner);
        }
        corner.x += static_cast<float>(x);
        corner.y += static_cast<float>(y);
        corner.z += static_cast<float>(z);
        if (is_wood(corner)) {
            number_wood(corner, number, AllAround::is_on());
        } else {
            const int before = bough_of(corner), after = (before + number) % PlantCorner::kBoughs;
            corner.v += static_cast<float>((after - before) * 32);
        }
        to.push_back(corner);
    }
}

}  // namespace beyond
