#include "view/garden.h"

#include <utility>

#include "view/chance.h"
#include "view/leaves.h"
#include "view/snow_leaves.h"
#include "view/wood.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kBehind = -1000;  // everything else

class Gardener {
public:
    Gardener(const Tree& tree, int seed) : tree_(tree), seed_(seed) {}
    void put_tub();
    void put_cactus();
    void put_flowers();
    std::vector<Corner> take();

private:
    struct Ring {  // around the middle
        double wide, z, light;
    };
    double own(int which) const { return chance(seed_, which, 216); }  // a number from 0 to 1 that stays the same
    double between(int which, double least, double most) const { return least + (most - least) * own(which); }
    Vector around(double turn, double wide, double z) const { return {std::cos(turn) * wide, std::sin(turn) * wide - tree_.stands, z}; }
    PlantCorner start(PlantShape shape, PlantColours colours, double number) const;
    void add_disc(PlantCorner like, double wide, double z, double nearer);
    void add_wood(WoodCorner corner);

    const Tree& tree_;
    const int seed_;
    Leaves leaves_;
    std::vector<Corner> behind_, wood_;  // what lies below all of them, and over them
};

PlantCorner Gardener::start(PlantShape shape, PlantColours colours, double number) const {
    PlantCorner corner;
    corner.x = tree_.middle;
    corner.shape = shape;
    corner.colours = colours;
    corner.own = number;
    return corner;
}

// One that lies flat
void Gardener::add_disc(PlantCorner like, double wide, double z, double nearer) {
    PlantCorner corners[4];
    like.shape = PlantShape::kHollow;
    for (int k = 0; k < 4; k++) {
        const double aside = k == 1 || k == 2 ? 1 : -1, down = k < 2 ? -1 : 1;
        PlantCorner& corner = corners[k] = like;
        corner.x += aside * wide;
        corner.y += down * wide - tree_.stands;
        corner.z += z;
        corner.across = aside;
        corner.along = k < 2 ? 0 : 1;
    }
    leaves_.add(dot(around(0, 0, z), kPlantEye) + nearer, corners);
}

// --- The tub ---------------------------------------------------------------------------------------------------------

// As low as the game draws it: dark old staves with a hoop of split hazel around them, and eight round stakes that hold them, each a little
// different. Most of it is in the shade of the crown.
void Gardener::put_tub() {
    constexpr int kStaves = 24, kPosts = 8;
    constexpr double kStep = 2 * kPi / kStaves, kHigh = 6.6, kNarrow = 0.92, kEdge = 1.4;
    const double wide = tree_.tub;
    PlantCorner inside = start(PlantShape::kHollow, kBarkColours, 0);
    inside.light = 0.3;
    add_disc(inside, wide * 0.97, kHigh * 0.55, kBehind);
    add_disc(inside, wide * kNarrow * 1.02, 0.6, kBehind);
    add_disc(inside, wide - 0.6, kHigh - 0.8, -wide);
    // From its foot, 0, to its upper edge, 1
    const auto ring_at = [&](double part, double out, double light) { return Ring{wide * (kNarrow + (1 - kNarrow) * part) + out, kHigh * part, light}; };
    for (int i = 0; i < kStaves; i++) {
        const double turn = i * kStep, shifted = (own(i) - 0.5) * 0.5, old = 0.72 + 0.28 * own(30 + i);
        for (const int half : {-1, 0}) {  // Each stave is a little round, so there is a line in its middle.
            const double from = turn + half * kStep / 2, to = from + kStep / 2;
            const auto sawn = [&](double at, const Ring& ring, double up) {
                WoodCorner corner;
                const bool is_edge = std::fabs(at - turn) > 0.01;
                const double aside = (at - turn) * wide;
                corner.kind = WoodKind::kCut;
                corner.at = around(at, ring.wide - (is_edge ? 0.12 : 0), ring.z + shifted * 0.5 * up);
                corner.normal = unit(Vector{std::cos(at + (at - turn) * 1.6), std::sin(at + (at - turn) * 1.6), up > 1 ? 3 : 0.06});
                corner.along = {0, 0, 1};
                corner.light = ring.light;
                corner.around = WoodCorner::kHeart + 14 + 9 * own(60 + i) + aside * 1.7;  // It is sawn far from the heart, so that its rings are fibres along it.
                corner.way = WoodCorner::kHeart + (own(90 + i) - 0.5) * 8 + ring.z * 0.55;
                corner.moss = old;
                corner.high = ring.z;
                corner.fold = is_edge ? 0.06 : 1.2;
                return corner;
            };
            const auto put = [&](const Ring& upper, const Ring& lower, double up) {
                for (const WoodCorner& corner : {sawn(from, upper, up), sawn(to, upper, up), sawn(to, lower, up), sawn(from, lower, up)}) add_wood(corner);
            };
            // Its upper end is seen all around, and its side only from the south.
            put({wide - kEdge, kHigh, 0.6}, {wide + 0.3, kHigh - 0.01, 0.8}, 1.01);
            if (std::sin(turn) < -0.3) continue;
            put(ring_at(1, 0, 0.55), ring_at(0, 0, 0.72), 1);
        }
    }
    // The hoop still has its bark, and that goes around with it.
    constexpr double kHoop = 0.48, kThick = 0.95;
    const auto hoop = [&](double turn, int row) {
        WoodCorner corner;
        const double above = 1 - row;  // its upper edge, its middle and its lower one
        corner.at = around(turn, wide * (kNarrow + (1 - kNarrow) * kHoop) + (row == 1 ? 0.75 : 0.1), kHigh * kHoop + above * kThick);
        corner.normal = unit(Vector{std::cos(turn), std::sin(turn), above * 1.7});
        corner.along = {-std::sin(turn), std::cos(turn), 0};
        corner.light = 0.62 + 0.10 * above;
        corner.around = 20 + 24 * own(120) - above * 2.4;
        corner.way = 2 + 10 * own(121) + turn * wide * 1.5;
        corner.high = WoodCorner::kHighest;
        return corner;
    };
    for (int i = 0; i < kStaves; i++) {
        const double from = -0.4 + i * (kPi + 0.8) / kStaves, to = from + (kPi + 0.8) / kStaves;
        for (const int row : {0, 1}) {
            for (const WoodCorner& corner : {hoop(from, row), hoop(to, row), hoop(to, row + 1), hoop(from, row + 1)}) add_wood(corner);
        }
    }
    // Those in the north stand behind all of it, and the one in the south before it.
    for (const int i : {6, 5, 7, 4, 0, 3, 1, 2}) {
        const double turn = i * 2 * kPi / kPosts + 0.10 * (own(40 + i) - 0.5), thick = between(50 + i, 1.45, 1.90), high = between(70 + i, 8.0, 9.3);
        std::vector<Corner> stake;
        add_stake(stake, around(turn, wide * kNarrow + thick * 0.85, 0) + Vector{tree_.middle, 0, 0}, around(turn + 0.05 * (own(80 + i) - 0.5), wide + thick * 0.62, high) + Vector{tree_.middle, 0, 0}, thick, seed_ * 8 + i);
        std::vector<Corner>& all = std::sin(turn) < -0.3 ? behind_ : wood_;
        all.insert(all.end(), stake.begin(), stake.end());
    }
}

void Gardener::add_wood(WoodCorner corner) {
    corner.at.x += tree_.middle;
    wood_.push_back(corner.packed());
}

std::vector<Corner> Gardener::take() {
    std::vector<Corner> all = std::move(behind_);
    for (const std::vector<Corner>& next : {leaves_.take(), wood_}) all.insert(all.end(), next.begin(), next.end());
    return all;
}

// --- A cactus --------------------------------------------------------------------------------------------------------

void Gardener::put_cactus() {
    constexpr int kRibs = 10, kRings = 7;
    constexpr double kStep = 2 * kPi / kRibs, kValley = 0.84;
    constexpr double kAt[kRings] = {1.0, 0.95, 0.84, 0.66, 0.42, 0.18, 0}, kWide[kRings] = {0.16, 0.48, 0.76, 0.94, 1.0, 0.95, 0.80};
    const double first = own(1) * kStep, high = tree_.rise * between(2, 0.92, 1.08);
    const PlantCorner rib = start(PlantShape::kRib, tree_.colours, 0.5);
    PlantCorner inside = start(PlantShape::kHollow, tree_.colours, 0);
    for (int ring = 1; ring < kRings; ring++) leaves_.add_dark(inside, around(0, 0, high * kAt[ring]), tree_.radius * kWide[ring] * 0.98, kBehind + ring * -0.1);
    for (int i = 0; i < kRibs; i++) {
        const double turn = first + i * kStep;
        for (int side = 0; side < 2; side++) {
            const double from = turn + (side - 1) * kStep / 2, to = turn + side * kStep / 2;
            if (std::sin((from + to) / 2) < -0.35) continue;
            for (int ring = 0; ring + 1 < kRings; ring++) {
                PlantCorner corners[4];
                for (int k = 0; k < 4; k++) {
                    const bool second = k == 1 || k == 2;
                    const int at = ring + (k < 2 ? 0 : 1);
                    // Its crest stands out, and beside it the skin turns away.
                    const bool crest = second != (side == 1);
                    const double here = second ? to : from, faces = here + (crest ? 0 : (side ? 1 : -1) * 0.95);
                    const double up = at == 0 ? 0.95 : at == 1 ? 0.75 : at == 2 ? 0.45 : at == 3 ? 0.18 : 0, aside = std::sqrt(1 - up * up);
                    const Vector place = around(here, tree_.radius * kWide[at] * (crest ? 1 : kValley), high * kAt[at]);
                    PlantCorner& corner = corners[k] = rib;
                    corner.x += place.x;
                    corner.y += place.y;
                    corner.z += place.z;
                    corner.turned_x = std::cos(faces) * aside;
                    corner.turned_y = std::sin(faces) * aside;
                    corner.light = (0.42 + 0.58 * kAt[at]) * (crest ? 1 : 0.62);
                    corner.across = crest ? 0 : side ? 1 : -1;
                    corner.along = 1 - kAt[at];
                }
                leaves_.add(dot({corners[0].x - tree_.middle, corners[0].y, corners[0].z}, kPlantEye), corners);
            }
        }
    }
    // Strong thorns, every other one on a rib of its own
    for (int i = 0; i < 2 * kRibs; i++) {
        const double turn = first + (i % kRibs) * kStep, up = (i < kRibs ? 0.70 : 0.34) + (i % 2 ? 0.14 : 0);
        if (std::sin(turn) < -0.2) continue;
        const Vector away{std::cos(turn), std::sin(turn), 0};
        PlantCorner thorn = start(PlantShape::kLeaf, kDryColours, 0.95);
        thorn.light = 0.70 + 0.30 * up;
        leaves_.add({thorn, around(turn, tree_.radius * 0.94, high * up), unit(away + Vector{0, 0, 0.5}), unit(Vector{0, 0.4, 1} - away * 0.5), 2.8 * between(20 + i, 0.85, 1.15), 0.56, 0.3});
    }
    // A dry star of six rays lies on its top. It is no wider than that.
    const Vector top = around(0, 0, high + 0.3);
    for (int i = 0; i < 6; i++) {
        const double turn = (i + 0.5 + 0.12 * (own(40 + i) - 0.5)) * 2 * kPi / 6;
        const Vector away{std::cos(turn), std::sin(turn), 0};
        PlantCorner ray = start(PlantShape::kLeaf, kDryColours, between(50 + i, 0.62, 0.86));
        ray.light = 0.95;
        leaves_.add({ray, top + away * 0.6, unit(away + Vector{0, 0, 0.1}), unit(Vector{0, 0, 1} - away * 0.1), 4.9 * between(60 + i, 0.94, 1.06), 0.42, 0.3});
    }
    leaves_.add_blossom(start(PlantShape::kDaisy, kBarkColours, 0.05), top + Vector{0, 0, 0.8}, kPlantEye, 1.3);
    // The tips of its rays look out of the snow.
    if (tree_.snows) add_snow(leaves_, {start(PlantShape::kLeaf, kWhiteColours, 0), {0, -tree_.stands, high - 3.4}, tree_.radius * 1.05, 4.6, 0.70, 40, seed_});
}

// --- Flowers ---------------------------------------------------------------------------------------------------------

void Gardener::put_flowers() {
    constexpr int kHeads = 7, kLeaves = 18;
    const double turned = own(1) * 2 * kPi;
    const auto moves = [&](PlantCorner& corner, int bough, double high) {
        corner.sway = 0.75 * std::min(high / 9, 1.0);
        corner.flex = tree_.soft * std::min(high / 9, 1.0);
        corner.bough = bough * 7;
    };
    // Their leaves lie around the foot.
    for (int i = 0; i < kLeaves; i++) {
        const double turn = turned + i * 2.4, out = i < 10 ? 1 : 0.5;
        const Vector away{std::cos(turn), std::sin(turn), 0}, down = unit(away + Vector{0, 0, i < 10 ? 0.15 : 0.75});
        PlantCorner like = start(PlantShape::kLeaf, tree_.colours, between(10 + i, 0.05, 0.75));
        like.light = i < 10 ? 0.62 : 0.82;
        moves(like, i, 3);
        leaves_.add({like, around(turn, 1.2 + out, i < 10 ? 1.0 : 2.2), down, unit(Vector{0, 0, 1} - away * 0.2), tree_.leaf * between(30 + i, 0.85, 1.15), 0.34, 0.5});
    }
    for (int i = 0; i < kHeads; i++) {
        const bool middle = i == 0;
        const double turn = turned + 0.4 + (i + between(50 + i, -0.22, 0.22)) * 2 * kPi / (kHeads - 1), out = middle ? 0 : tree_.radius * between(60 + i, 0.74, 0.96);
        const double high = tree_.rise * (middle ? 1.0 : between(70 + i, 0.62, 0.84));
        const Vector foot = around(turn, out * 0.25, 0.5), head = around(turn, out, high), way = head - foot;
        PlantCorner stalk = start(PlantShape::kLeaf, tree_.colours, 0.45), petals = start(PlantShape::kDaisy, tree_.blossoms, between(80 + i, 0.25, 0.95));
        stalk.light = 0.7;
        moves(stalk, i, high);
        moves(petals, i, high);
        petals.light = middle ? 1 : 0.92;
        leaves_.add({stalk, foot, unit(way), unit(Vector{0, 1, 0.4}), length(way), 0.9 / std::max(length(way), 1.0), 0, 0});
        const Vector faces = unit(Vector{(head.x) * 0.055 + 0.2 * (own(90 + i) - 0.5), 0.35 + (head.y + tree_.stands) * 0.055, 0.9});
        const double half = tree_.leaf * between(100 + i, 0.48, 0.58) * (middle ? 1.12 : 1);
        if (!tree_.snows) {
            leaves_.add_blossom(petals, head, faces, half);
            continue;
        }
        leaves_.add_berries(petals, head, faces, half * 0.92);
        if (i % 2 == 0) leaves_.add_clump(petals, head + Vector{0, -0.6, 1.5}, {0, 0, 1}, 1.3, 1);
    }
    if (tree_.snows) add_snow(leaves_, {start(PlantShape::kLeaf, kWhiteColours, 0), {0, -tree_.stands, 0}, tree_.radius * 0.95, 2.6, 0.62, 0, seed_});
}

}  // namespace

std::vector<Corner> grow_tub(const Tree& tree, int seed) {
    Gardener gardener(tree, seed);
    gardener.put_tub();
    return gardener.take();
}

std::vector<Corner> grow_cactus(const Tree& tree, int seed) {
    Gardener gardener(tree, seed);
    gardener.put_cactus();
    return gardener.take();
}

std::vector<Corner> grow_flowers(const Tree& tree, int seed) {
    Gardener gardener(tree, seed);
    gardener.put_flowers();
    return gardener.take();
}

}  // namespace beyond
