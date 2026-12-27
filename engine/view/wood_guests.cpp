// What else is on the wood of an old tree (wood_plans.h): ivy that climbs it, shelves of fungus, and leaves that fell into its forks.
#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/wood_maker.h"

namespace beyond {

namespace {

constexpr double kDegree = 3.14159265358979 / 180, kClose = 0.04;

Vector out_of(double degrees) { return {std::sin(degrees * kDegree), std::cos(degrees * kDegree), 0}; }

}  // namespace

void WoodMaker::add_guests() {
    const Guests& guests = plan_.guests;
    int number = 0;
    for (const Guests::Vine& vine : guests.ivy) add_vine(vine, number++);
    for (const Guests::Shelf& shelf : guests.shelf) add_shelf(shelf, number++);
    for (const Guests::Fallen& fallen : guests.leaf) add_fallen(fallen, number++);
}

Vector WoodMaker::find_side(double turn, double up) const {
    const Vector out = out_of(turn), middle{plan_.leans * up, 0, up};
    double away = 16;
    for (int i = 0; i < 30 && away > 0; i++) {
        const double left = form_.far(middle + out * away);
        if (left < kClose) break;
        away -= left * 0.9;
    }
    return middle + out * std::max(away, 0.0);
}

Vector WoodMaker::find_top(double turn, double far) const {
    Vector at = out_of(turn) * far;
    at.z = 14;
    for (int i = 0; i < 30 && at.z > 0; i++) {
        const double left = form_.far(at);
        if (left < kClose) break;
        at.z -= left * 0.9;
    }
    at.z = std::max(at.z, 0.0);
    return at;
}

// It lies over all of the wood below it, and never in the ground.
void WoodMaker::add_leaf(Leaves& leaf) {
    std::vector<Corner> corners = leaf.take();
    double nearest = -1e9;
    for (Corner& corner : corners) {
        corner.z = std::max(corner.z, 0.0f);
        nearest = std::max(nearest, dot({static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)}, eye_));
    }
    for (size_t i = 0; i + 3 < corners.size(); i += 4) quads_.push_back({nearest + 0.8, {corners[i], corners[i + 1], corners[i + 2], corners[i + 3]}});
}

// Its leaves hang from a stem that one hardly sees, to both sides of it and into the light.
void WoodMaker::add_vine(const Guests::Vine& vine, int number) {
    constexpr double kApart = 1.05;
    const int count = static_cast<int>(vine.high / kApart);
    for (int i = 0; i < count; i++) {
        const auto one = [&](int which) { return chance(seed_ + number * 131 + i, which, 583); };
        const double part = (i + 0.5) / count, side = i % 2 ? 1 : -1, wanders = 7 * std::sin(part * 7 + number * 2);
        const double turn = vine.turn + (vine.to_turn - vine.turn) * part + wanders + side * (4 + 6 * one(1));
        const Vector at = find_side(turn, 0.8 + part * vine.high), normal = form_.normal(at);
        const Vector down = unit(Vector{0, 0, -1} + normal * normal.z), aside = cross(normal, down);
        Leaves::Leaf leaf;
        leaf.like.colours = kVineColours;
        leaf.like.form = LeafForm::kLobed;
        leaf.like.light = std::min(light_at(at, normal) * 1.15, 1.0);
        leaf.like.own = 0.15 + 0.75 * one(2);
        leaf.normal = unit(normal + Vector{0, 0.15, 0.55} + aside * ((one(3) - 0.5) * 0.6));
        leaf.down = unit(down * (0.5 + 0.6 * one(4)) + aside * (side * (0.4 + 0.8 * one(5))));
        leaf.down = unit(leaf.down - leaf.normal * dot(leaf.down, leaf.normal));
        leaf.root = at + normal * (0.35 + 0.4 * one(6));
        leaf.long_by = (3.0 + 1.3 * one(7)) * (1 - 0.35 * part);
        leaf.wide = 0.98;
        leaf.thick = 0.6;
        Leaves drawn(eye_);
        drawn.add(leaf);
        add_leaf(drawn);
    }
}

// A half of a round plate that hangs a little, with a thick pale edge.
void WoodMaker::add_shelf(const Guests::Shelf& shelf, int number) {
    if (shelf.wide <= 0) return;
    constexpr int kParts = 12;
    constexpr double kZones = 1.45;  // on their picture, for a pixel
    const Vector at = find_side(shelf.turn, shelf.up), out = out_of(shelf.turn), beside{out.y, -out.x, 0};
    const double light = std::min(light_at(at, unit(out + Vector{0, 0, 1})) + 0.25, 1.0);
    const auto corner_at = [&](int part, int row) {  // its middle at the wood, its edge above and below, and that where it goes back under it
        constexpr double kFar[] = {0, 1, 1, 0.80}, kUp[] = {0.30, 0, -0.50, -0.78}, kRises[] = {1.0, 0.75, -0.10, -1.2};
        const double turn = (static_cast<double>(part) / kParts - 0.5) * 180 * kDegree, wide = shelf.wide * kFar[row] * (1 + 0.10 * std::sin(turn * 3 + number * 2.1));
        const Vector way = out * std::cos(turn) + beside * std::sin(turn), flat = out * (std::cos(turn) * 0.92) + beside * std::sin(turn);
        WoodCorner corner;
        corner.at = at - out * 0.5 + flat * wide + Vector{0, 0, kUp[row] * shelf.wide * 0.55};
        corner.normal = unit(way * (row == 0 ? 0.25 : 1) + Vector{0, 0, kRises[row] * (row == 1 ? 1.6 : 1)});
        corner.along = beside;
        corner.light = light * (row < 2 ? 1 : 0.7);
        corner.kind = WoodKind::kFungus;
        corner.moss = row == 0 ? 0 : 1;
        corner.around = WoodCorner::kHeart + dot(flat, beside) * wide * kZones;
        corner.way = WoodCorner::kHeart + dot(flat, out) * wide * kZones;
        corner.high = WoodCorner::kHighest;
        return corner;
    };
    const double depth = dot(at + out * 1.5, eye_) + 1.5;
    for (int part = 0; part < kParts; part++) add(depth + 0.1, {corner_at(part, 1), corner_at(part + 1, 1), corner_at(part + 1, 2), corner_at(part, 2)});
    for (int part = 0; part < kParts; part++) add(depth, {corner_at(part, 2), corner_at(part + 1, 2), corner_at(part + 1, 3), corner_at(part, 3)});
    for (int part = 0; part < kParts; part += 2) add(depth + 0.2, {corner_at(part, 0), corner_at(part, 1), corner_at(part + 1, 1), corner_at(part + 2, 1)});
}

void WoodMaker::add_fallen(const Guests::Fallen& fallen, int number) {
    if (fallen.far <= 0) return;
    const auto own = [&](int which) { return chance(seed_, number, which); };
    const Vector at = find_top(fallen.turn, fallen.far), under = at.z > 0 ? form_.normal(at) : Vector{0, 0, 1}, normal = unit(under + Vector{0.15 * own(588), 0.2, 0.9});
    const Vector turned = out_of(360 * own(589)), way = unit(turned - normal * dot(turned, normal)), across = cross(normal, way), middle = at + under * 0.5;
    const double long_by = 3.9 + 0.9 * own(590), half_wide = long_by * 0.36;
    PlantCorner like;
    like.shape = PlantShape::kLeaf;
    like.colours = kYellowColours;  // as orange as those that lie on the meadow, but wet and in the shade
    like.light = 0.46 * std::min(light_at(at, under) + 0.15, 1.0);
    like.own = 0.05 + 0.4 * own(587);
    // In a crown others cover the lower half of each leaf, so that is only pointed. This one lies open: it is two upper halves, from its middle to both ends.
    Leaves drawn(eye_);
    for (const double end : {-1.0, 1.0}) {
        constexpr double kAcross[4] = {0, 1, 0, -1}, kEnd[4] = {0, 0, 1, 0}, kMiddle = 0.4;
        PlantCorner corners[4];
        for (int k = 0; k < 4; k++) {
            const Vector place = middle + way * (kEnd[k] * end * long_by * (end < 0 ? 0.44 : 0.56)) + across * (kAcross[k] * end * half_wide) + normal * (kEnd[k] * 0.45);
            const Vector faces = unit(normal + way * (end * (kEnd[k] > 0 ? 0.42 : 0)) + across * (kAcross[k] * end * 0.45));
            PlantCorner& corner = corners[k] = like;
            corner.x = place.x;
            corner.y = place.y;
            corner.z = place.z;
            corner.turned_x = faces.x;
            corner.turned_y = faces.y;
            corner.across = kAcross[k];
            corner.along = kMiddle + (1 - kMiddle) * kEnd[k];
        }
        drawn.add(0, corners);
    }
    add_leaf(drawn);
}

}  // namespace beyond
