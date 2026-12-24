#include "view/wild.h"

#include "view/chance.h"
#include "view/leaves.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;

class Wild {
public:
    Wild(const Tree& tree, int seed) : tree_(tree), seed_(seed) {}
    void put_reeds();
    void put_rosette();
    std::vector<Corner> take() { return leaves_.take(); }

private:
    double own(int which) const { return chance(seed_, which, 219); }  // a number from 0 to 1 that stays the same
    double between(int which, double least, double most) const { return least + (most - least) * own(which); }
    Vector around(double turn, double wide, double z) const { return {std::cos(turn) * wide, std::sin(turn) * wide * 0.9 - tree_.stands, z}; }
    PlantCorner start(PlantColours colours, double number, int bough) const;
    void add_reed(int which, double turn, double out, double high, double wide, bool heads);

    const Tree& tree_;
    const int seed_;
    Leaves leaves_;
};

PlantCorner Wild::start(PlantColours colours, double number, int bough) const {
    PlantCorner corner;
    corner.x = tree_.middle;
    corner.colours = colours;
    corner.own = number;
    corner.sway = 0.70;
    corner.flex = tree_.soft;
    corner.bough = bough * 5;
    return corner;
}

// A stalk or a leaf that stands nearly upright. Some leaves have a kink, and their tips hang down.
void Wild::add_reed(int which, double turn, double out, double high, double wide, bool heads) {
    const Vector away{std::cos(turn), std::sin(turn), 0}, root = around(turn, out, 0);
    const Vector way = unit(away * (heads ? 0.10 : between(which, 0.08, 0.42)) + Vector{0, 0, 1}), side = unit(cross(Vector{0, 1, 0.3}, way)), faces = unit(cross(way, side) * -1 + side * (0.5 * (own(which + 1) - 0.5)));
    const bool bent = !heads && own(which + 2) < 0.34;
    const double length = high * between(which + 3, 0.82, 1.08), first = bent ? length * 0.72 : length;
    PlantCorner like = start(tree_.colours, heads ? 0.35 : between(which + 4, 0.08, 0.92), which);
    like.light = between(which + 5, 0.62, 1.0);
    leaves_.add({like, root, way, faces, first / 0.94, wide / first, 0.2, 0.2});
    if (bent) {
        const Vector tip = root + way * (first * 0.92), falls = unit(away + Vector{0, 0, -0.35});
        leaves_.add({like, tip, falls, unit(Vector{0, 0.2, 1} + away * 0.3), length * 0.40, wide / (length * 0.40), 0.2, 0.9}, dot(tip, kPlantEye) + 1);
    }
    if (!heads) return;
    PlantCorner head = start(kBarkColours, 0.25, which);
    head.light = 0.95;
    leaves_.add({head, root + way * (first * 1.02), way * -1, faces, 6.2, 0.19, 0.8, 0.9}, dot(root + way * first, kPlantEye) + 2);
}

void Wild::put_reeds() {
    constexpr int kLeaves = 30, kHeads = 3, kAtFoot = 7;
    for (int i = 0; i < kLeaves; i++) {
        const double part = std::sqrt((i + 0.5) / kLeaves);
        add_reed(20 + i * 7, i * 2.39996 + 0.5 * own(i), tree_.radius * 0.72 * part, tree_.rise * (1.06 - 0.36 * part), 1.15, false);
    }
    const double first = own(3) * 2 * kPi;
    for (int i = 0; i < kHeads; i++) add_reed(300 + i * 7, first + i * 2.2, tree_.radius * between(330 + i, 0.15, 0.42), tree_.rise * between(340 + i, 0.98, 1.16), 0.7, true);
    // What has gathered around their feet
    for (int i = 0; i < kAtFoot; i++) {
        const double turn = (i + 0.6 * own(350 + i)) * 2 * kPi / kAtFoot;
        const Vector away{std::cos(turn), std::sin(turn), 0};
        PlantCorner like = start(tree_.colours, between(360 + i, 0.0, 0.5), i);
        like.form = LeafForm::kSprig;
        like.light = 0.55;
        like.sway = like.flex = 0;
        leaves_.add({like, around(turn, tree_.radius * 0.45, 0.4), unit(away + Vector{0, 0, 0.05}), unit(Vector{0, 0, 1} - away * 0.1), between(370 + i, 3.4, 4.8), 0.80, 0.3}, -100);
    }
}

// Rings of leaves, the outer ones low and long, the inner ones short and upright
void Wild::put_rosette() {
    constexpr int kRings = 3, kCounts[kRings] = {9, 7, 4};
    constexpr double kUp[kRings] = {0.30, 0.95, 2.2}, kLong[kRings] = {1.0, 0.92, 0.72}, kLight[kRings] = {0.68, 0.86, 1.0};
    const double turned = own(1) * 2 * kPi;
    for (int ring = 0; ring < kRings; ring++) {
        for (int i = 0; i < kCounts[ring]; i++) {
            const int which = 20 + ring * 60 + i * 5;
            const double turn = turned + ring * 0.4 + (i + between(which, -0.2, 0.2)) * 2 * kPi / kCounts[ring];
            const Vector away{std::cos(turn), std::sin(turn), 0}, way = unit(away + Vector{0, 0, kUp[ring] * between(which + 1, 0.8, 1.2)});
            const Vector side = unit(cross(Vector{0, 0, 1}, away)), faces = unit(cross(way, side) + side * (0.5 * (own(which + 2) - 0.5)));
            PlantCorner like = start(tree_.colours, std::clamp(between(which + 3, 0.05, 0.75) + ring * 0.08, 0.0, 1.0), ring * 3 + i);
            like.form = tree_.form;
            like.light = kLight[ring] * (way.y < -0.3 ? 0.88 : 1);
            const double size = tree_.leaf * kLong[ring] * between(which + 4, 0.88, 1.12);
            leaves_.add({like, around(turn, tree_.radius * (0.20 - 0.05 * ring), 0.8 + ring), way, dot(faces, kPlantEye) < 0 ? faces * -1 : faces, size, tree_.bulge, 0.8, 0.6}, ring * 10 + dot(way, kPlantEye) * 4);
        }
    }
    if (tree_.bloom <= 0) return;
    // A bud or two between them
    for (int i = 0; i < 2; i++) {
        const double turn = turned + 1.2 + i * 2.6;
        PlantCorner like = start(tree_.blossoms, between(200 + i, 0.4, 0.9), i);
        like.shape = PlantShape::kBlossom;
        const Vector at = around(turn, tree_.radius * 0.28, tree_.leaf * between(210 + i, 0.75, 1.0));
        leaves_.add_blossom(like, at, unit(Vector{0.2 * std::cos(turn), 0.45, 0.9}), tree_.bloom, 40);
    }
}

}  // namespace

std::vector<Corner> grow_reeds(const Tree& tree, int seed) {
    Wild wild(tree, seed);
    wild.put_reeds();
    return wild.take();
}

std::vector<Corner> grow_rosette(const Tree& tree, int seed) {
    Wild wild(tree, seed);
    wild.put_rosette();
    return wild.take();
}

}  // namespace beyond
