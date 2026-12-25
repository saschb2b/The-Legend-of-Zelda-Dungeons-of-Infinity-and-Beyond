#include "view/garden.h"

#include "view/chance.h"
#include "view/leaves.h"
#include "view/snow_leaves.h"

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
    std::vector<Corner> take() { return leaves_.take(); }

private:
    struct Ring {  // around the middle
        double wide, z, light;
    };
    double own(int which) const { return chance(seed_, which, 216); }  // a number from 0 to 1 that stays the same
    double between(int which, double least, double most) const { return least + (most - least) * own(which); }
    Vector around(double turn, double wide, double z) const { return {std::cos(turn) * wide, std::sin(turn) * wide - tree_.stands, z}; }
    PlantCorner start(PlantShape shape, PlantColours colours, double number) const;
    void add_strip(PlantCorner like, double from, double to, double left, double right, const Ring& upper, const Ring& lower);
    void add_disc(PlantCorner like, double wide, double z, double nearer);

    const Tree& tree_;
    const int seed_;
    Leaves leaves_;
};

PlantCorner Gardener::start(PlantShape shape, PlantColours colours, double number) const {
    PlantCorner corner;
    corner.x = tree_.middle;
    corner.shape = shape;
    corner.colours = colours;
    corner.own = number;
    return corner;
}

// A piece of what is round: between two turns, where the shape goes from `left` to `right`, and two rings.
void Gardener::add_strip(PlantCorner like, double from, double to, double left, double right, const Ring& upper, const Ring& lower) {
    PlantCorner corners[4];
    const double leans = (lower.wide - upper.wide) / std::max(upper.z - lower.z, 0.1);
    for (int k = 0; k < 4; k++) {
        const bool second = k == 1 || k == 2;
        const Ring& ring = k < 2 ? upper : lower;
        const double turn = second ? to : from;
        const Vector at = around(turn, ring.wide, ring.z), normal = unit(Vector{std::cos(turn), std::sin(turn), leans});
        PlantCorner& corner = corners[k] = like;
        corner.x += at.x;
        corner.y += at.y;
        corner.z += at.z;
        corner.turned_x = normal.x;
        corner.turned_y = normal.y;
        corner.light = ring.light;
        corner.across = second ? right : left;
        corner.along = k < 2 ? 0 : 1;
    }
    leaves_.add(dot(around((from + to) / 2, (upper.wide + lower.wide) / 2, (upper.z + lower.z) / 2), kPlantEye), corners);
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

// As low as the game draws it: dark staves with a hoop around them, and eight thick posts that hold them. Most of it is in the shade of the crown.
void Gardener::put_tub() {
    constexpr int kStaves = 24, kPosts = 8;
    constexpr double kStep = 2 * kPi / kStaves, kHigh = 6.6, kNarrow = 0.92, kEdge = 1.4;
    const double wide = tree_.tub;
    const Ring top{wide, kHigh, 0.55}, bottom{wide * kNarrow, 0, 0.72};
    PlantCorner inside = start(PlantShape::kHollow, kBarkColours, 0);
    inside.light = 0.3;
    add_disc(inside, wide * 0.97, kHigh * 0.55, kBehind);
    add_disc(inside, bottom.wide * 1.02, 0.6, kBehind);
    add_disc(inside, wide - 0.6, kHigh - 0.8, -wide);
    const auto ring_at = [&](double part, double out) { return Ring{(bottom.wide + (top.wide - bottom.wide) * part) + out, kHigh * part, bottom.light + (top.light - bottom.light) * part}; };
    for (int i = 0; i < kStaves; i++) {
        const double turn = i * kStep, from = turn - kStep / 2, to = turn + kStep / 2;
        const PlantCorner stave = start(PlantShape::kStave, kTubColours, own(i));
        // Its upper end is seen all around, and its side only from the south.
        PlantCorner end = stave;
        add_strip(end, from, to, -1, 1, {wide - kEdge, kHigh, 0.6}, {wide + 0.3, kHigh - 0.01, 0.8});
        if (std::sin(turn) < -0.3) continue;
        add_strip(stave, from, to, -1, 1, top, bottom);
        add_strip(start(PlantShape::kStave, kBarkColours, 0.12), from, to, -0.01, 0.01, ring_at(0.62, 0.3), ring_at(0.34, 0.3));
    }
    for (int i = 0; i < kPosts; i++) {
        constexpr double kHalf = 1.7, kTall = 8.6, kOut = 1.5;
        const double turn = i * 2 * kPi / kPosts, half = kHalf / wide;
        const PlantCorner post = start(PlantShape::kStave, kBarkColours, 0.80 + 0.2 * own(40 + i));
        add_strip(post, turn - half, turn + half, -0.5, 0.5, {wide - 0.6, kTall, 1}, {wide + kOut - 0.3, kTall, 1});
        if (std::sin(turn) < -0.3) continue;
        add_strip(post, turn - half, turn + half, -0.7, 0.7, {wide + kOut - 0.3, kTall, 0.95}, {wide + kOut, kTall - 0.7, 0.9});
        add_strip(post, turn - half, turn + half, -1, 1, {wide + kOut, kTall - 0.7, 0.85}, {wide * kNarrow + kOut, 0, 0.62});
    }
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
