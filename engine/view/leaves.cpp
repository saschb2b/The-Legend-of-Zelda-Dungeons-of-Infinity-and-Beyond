#include "view/leaves.h"

#include <iterator>

namespace beyond {

namespace {

void put(const Vector& at, const Vector& facing, PlantCorner& corner) {
    const Vector normal = unit(facing);
    corner.x += at.x;
    corner.y += at.y;
    corner.z += at.z;
    corner.turned_x = normal.x;
    corner.turned_y = normal.y;
}

}  // namespace

void Leaves::add(double depth, const PlantCorner (&corners)[4]) {
    quads_.push_back({depth, {corners[0].packed(), corners[1].packed(), corners[2].packed(), corners[3].packed()}});
}

void Leaves::add(double depth, const WoodCorner (&corners)[4]) {
    quads_.push_back({depth, {corners[0].packed(), corners[1].packed(), corners[2].packed(), corners[3].packed()}});
}

void Leaves::add(const Leaf& leaf) {
    const Vector way = leaf.down * leaf.long_by + leaf.normal * (0.4 * leaf.thick);
    add(leaf, dot(leaf.root, eye_) + 0.35 * dot(way, eye_));
}

void Leaves::add(const Leaf& leaf, double depth) {
    const Vector across = unit(cross(leaf.normal, leaf.down)), &normal = leaf.normal, &down = leaf.down;
    const double half_wide = leaf.long_by * leaf.wide * 0.5 * 1.25;
    const Vector tip = leaf.root + down * leaf.long_by + normal * (0.4 * leaf.thick), belly = leaf.root + down * (leaf.long_by * 0.4);
    const Vector places[4] = {leaf.root, belly + across * half_wide, tip, belly - across * half_wide};
    const Vector faces[4] = {normal - down * 0.30, normal + across * 0.55, normal + down * 0.42, normal - across * 0.55};
    constexpr double kAcross[4] = {0, 1, 0, -1}, kAlong[4] = {0, 0.4, 1, 0.4};
    PlantCorner corners[4];
    for (int k = 0; k < 4; k++) {
        PlantCorner& corner = corners[k] = leaf.like;
        put(places[k], faces[k], corner);
        corner.shape = PlantShape::kLeaf;
        corner.across = kAcross[k];
        corner.along = kAlong[k];
        corner.flex = leaf.like.flex * (leaf.stiff + (1 - leaf.stiff) * kAlong[k]);
    }
    add(depth, corners);
}

void Leaves::add_berries(PlantCorner like, const Vector& middle, const Vector& normal, double half, double nearer) {
    like.shape = PlantShape::kBlossom;
    like.form = LeafForm::kBerries;
    add_round(like, middle, normal, half, nearer, 0.2);
}

void Leaves::add_clump(PlantCorner like, const Vector& middle, const Vector& normal, double half, double nearer) {
    like.shape = PlantShape::kBlossom;
    like.form = LeafForm::kClump;
    like.colours = kWhiteColours;
    add_round(like, middle, normal, half, nearer, 0.10);
}

void Leaves::add_round(const PlantCorner& like, const Vector& middle, const Vector& normal, double half, double nearer, double cup) {
    const Vector across = unit(cross(Vector{0, -0.8, 0.6}, normal)), up = cross(normal, across);
    PlantCorner corners[4];
    for (int k = 0; k < 4; k++) {
        const double aside = k == 1 || k == 2 ? 1 : -1, above = k < 2 ? 1 : -1;
        PlantCorner& corner = corners[k] = like;
        put(middle + across * (aside * half) + up * (above * half), normal + (across * aside + up * above) * cup, corner);
        corner.across = aside;
        corner.along = k < 2 ? 0 : 1;
    }
    add(dot(middle, eye_) + 0.3 * half + nearer, corners);
}

void Leaves::add_dark(PlantCorner like, const Vector& middle, double wide, double nearer) {
    PlantCorner corners[4];
    like.light = 0.25;
    like.shape = PlantShape::kHollow;
    for (int k = 0; k < 4; k++) {
        const double aside = k == 1 || k == 2 ? 1 : -1, above = k < 2 ? 1 : -1;
        PlantCorner& corner = corners[k] = like;
        put(middle + Vector{aside * wide, -above * wide * eye_.z, above * wide * eye_.y}, {0, 0.3, 0.954}, corner);
        corner.across = aside;
        corner.along = k < 2 ? 0 : 1;
    }
    add(dot(middle, eye_) + nearer, corners);
}

void Leaves::add_core(PlantCorner like, const Vector& middle, double wide, double up, double down) {
    const double half = (up + down) / 2;
    const Vector raised = middle + Vector{0, 0, (up - down) / 2}, east{wide, 0, 0}, south{0, wide, 0}, above{0, 0, half};
    struct Disc {
        Vector middle, across, up;
    };
    like.light = 0.25;
    like.shape = PlantShape::kHollow;
    for (const Disc& disc : {Disc{middle, east, south * -1}, Disc{raised, east, above}, Disc{raised, south, above}}) {
        PlantCorner corners[4];
        for (int k = 0; k < 4; k++) {
            const double aside = k == 1 || k == 2 ? 1 : -1, higher = k < 2 ? 1 : -1;
            PlantCorner& corner = corners[k] = like;
            put(disc.middle + disc.across * aside + disc.up * higher, {0, 0.3, 0.954}, corner);
            corner.across = aside;
            corner.along = k < 2 ? 0 : 1;
        }
        add(dot(middle, eye_), corners);
    }
}

std::vector<Corner> Leaves::take() {
    std::stable_sort(quads_.begin(), quads_.end(), [](const Quad& a, const Quad& b) { return a.depth < b.depth; });
    std::vector<Corner> packed;
    packed.reserve(quads_.size() * 4);
    for (const Quad& quad : quads_) packed.insert(packed.end(), std::begin(quad.corners), std::end(quad.corners));
    quads_ = {};
    return packed;
}

}  // namespace beyond
