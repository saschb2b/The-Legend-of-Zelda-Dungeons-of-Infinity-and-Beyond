#include "view/dim_crystals.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/chance.h"
#include "view/crystals.h"
#include "view/modeller.h"
#include "view/own_light.h"
#include "view/paint_box.h"
#include "view/prop_builder.h"
#include "view/relief.h"
#include "view/rocks.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Box = PaintBox;
constexpr double kHigh = 13.5;  // of the tallest one
constexpr int kNumbers = 0xffffff;

// Their own ways: along the row in which they stand, and out of the wall. One looks at a wall in the north from its front, and along one at a side. There they stand
// one before the other and lean into the room, or one would see only the first of them.
class Cluster {
public:
    Cluster(Modeller& to, const WallFeet::Place& place, int seed) : to_(to), place_(place), seed_(seed), is_aside_(place.side != WallFrame::kNorth), hand_(is_aside_ || own(0) < 0.5 ? 1 : -1) {}

    void build() const { is_aside_ ? build_aside() : build_in_front(); }

private:
    double own(int which) const { return chance(seed_, which, 641); }
    double tall(double part, double more, int which) const { return kHigh * (0.92 + 0.16 * own(1)) * (part + more * own(which)); }
    Vector at(double aside, double out) const;
    void rock(double aside, double out, double size, int which) const;
    void grow(double aside, double out, double high, double radius, double lean, int which) const;
    void build_aside() const;
    void build_in_front() const;

    Modeller& to_;
    const WallFeet::Place& place_;
    const int seed_;
    const bool is_aside_;
    const double hand_;
};

Vector Cluster::at(double aside, double out) const {
    if (!is_aside_) return place_.along * (aside * hand_) + place_.facing * out;
    return Vector{place_.facing.x * 0.45, 0.69, 0} * aside + place_.facing * (out + 0.6);
}

void Cluster::rock(double aside, double out, double size, int which) const {
    const Vector foot = at(aside, out);
    add_rock(to_, {foot.x, foot.y, -1.2}, {size * 1.1, size * 0.8, size * 1.1}, painted(Box::kUmber, Matter::kRough, 0.95, 0.6), seed_ + which);
}

void Cluster::grow(double aside, double out, double high, double radius, double lean, int which) const {
    const Vector foot = at(aside, out);
    const Vector leans = is_aside_ ? Vector{place_.facing.x * (0.20 + 0.5 * std::fabs(lean)) * high, lean * high * 0.5, 0} : place_.along * (lean * high * hand_) + place_.facing * (0.12 * high);
    add_crystal(to_, {foot.x, foot.y, -1}, {radius, high + 1, leans.x, leans.y, Box::kSapphire, 0.6 * (own(which) - 0.5), Box::kPaleGlass});
}

// Those that stand further back come first. One is by far the tallest, and the others lean away from it.
void Cluster::build_aside() const {
    rock(-4.2, 0.4, 2.0, 1);
    grow(-3.4, 0.2, tall(0.56, 0.10, 5), 1.35, -0.20, 6);
    if (own(2) < 0.7) grow(-1.6, 1.9, tall(0.36, 0.10, 3), 0.95, 0.44, 4);
    grow(0.2, 0.2, tall(1, 0, 7), 2.0, 0.04, 8);
    grow(2.2, 1.7, tall(0.46, 0.10, 9), 1.25, 0.34, 10);
    if (own(11) < 0.6) grow(4.3, 0.4, tall(0.34, 0.10, 12), 1.0, 0.30, 13);
    rock(1.2, 3.0, 1.1, 14);
    rock(3.4, 2.6, 1.3, 15);
    rock(5.2, 0.2, 1.4, 16);
}

void Cluster::build_in_front() const {
    rock(-3.6, 0.3, 2.6, 1);
    if (own(2) < 0.7) grow(3.5, 0.5, tall(0.44, 0.12, 3), 1.1, 0.40, 4);
    grow(-2.4, 0.6, tall(0.62, 0.10, 5), 1.4, -0.22, 6);
    grow(0.4, 1.0, tall(1, 0, 7), 2.0, 0.05 + 0.08 * (own(7) - 0.5), 8);
    grow(2.7, 1.9, tall(0.50, 0.10, 9), 1.25, 0.28, 10);
    if (own(11) < 0.6) grow(-4.2, 1.8, tall(0.30, 0.10, 12), 0.9, -0.38, 13);
    rock(-1.5, 2.5, 2.2, 14);
    rock(1.5, 2.9, 1.8, 15);
    rock(4.6, 1.7, 1.7, 16);
}

}  // namespace

// Only where nothing burns but the lamp of whoever comes in. On every side of the room as many as on the others, as long as that has a free place.
std::vector<WallFeet::Place> find_dim_crystals(const WallFeet& feet) {
    constexpr double kBeside = 12, kApart = 60, kTiles = 512;  // so many of a room for each of them
    std::vector<WallFeet::Place> taken;
    if (!feet.is_dark || feet.has_lamps) return taken;
    const std::vector<WallFeet::Place> free = feet.find_free(kBeside);
    const size_t many = std::max(static_cast<size_t>(std::lround(feet.props.width * feet.props.height / kTiles)), size_t{1});
    while (taken.size() < many) {
        const WallFeet::Place* best = nullptr;
        double least = std::numeric_limits<double>::max();
        for (size_t i = 0; i < free.size(); i++) {
            const WallFeet::Place& one = free[i];
            if (std::any_of(taken.begin(), taken.end(), [&](const WallFeet::Place& other) { return length(other.foot - one.foot) < kApart; })) continue;
            const auto there = std::count_if(taken.begin(), taken.end(), [&](const WallFeet::Place& other) { return other.side == one.side; });
            const double order = static_cast<double>(there) + chance(static_cast<int>(feet.dice & kNumbers), static_cast<int>(i), 873);
            if (order < least) best = &one, least = order;
        }
        if (!best) break;
        taken.push_back(*best);
    }
    return taken;
}

void build_dim_crystals(std::vector<Corner>& to, const WallFeet::Place& place, double size, int seed, bool fine) {
    const OwnLight light(true);
    const Vector& foot = place.foot;
    light.glow(to, foot + place.facing * 1.5 + Vector{0, 0, 0.45 * kHigh * size}, {13 * size, 0, 0}, {0, -4 * size, 11 * size}, Box::kSapphire, 0.042);
    light.glow(to, foot + place.facing * 3 + Vector{0, 1, 0.15}, {14 * size, 0, 0}, {0, -9 * size, 0}, Box::kSapphire, 0.046);
    const size_t first = to.size();
    ModelSpace space;
    space.corner = foot, space.right = {1, 0, 0}, space.down = {0, 1, 0}, space.out = {0, 0, 1};
    space.least = 0.1;
    Modeller model(space.sized({0, 0, 0}, size), fine, to);
    Cluster(model, place, seed).build();
    // Brightest at their points, and the rock at their feet has a little of it. In the lighter qualities that is all they have: no light goes through them there.
    const double all_over = fine ? 0.03 : 0.12, more = fine ? 1 : 1.25;
    light.lay(to, first, [&](const Vector& at, const Vector& facing) {
        const double up = std::clamp((at.z - foot.z) / (kHigh * size), 0.0, 1.0);
        return all_over + more * (0.05 + 0.28 * up * up) * (0.45 + 0.55 * std::max(facing.z * 0.5 + facing.y * 0.4 - facing.x * 0.5, 0.0));
    });
}

void add_dim_crystals(PropBuilder& to, const WallFeet& feet) {
    constexpr double kLess = 0.22;  // Every second one is smaller
    const int own = static_cast<int>(feet.dice & kNumbers);
    int number = 0;
    for (const WallFeet::Place& place : find_dim_crystals(feet)) {
        const double size = 1 - kLess * (number % 2) * (0.6 + 0.4 * chance(own, number, 874)), y = place.foot.y + 2;
        std::vector<Corner> corners;
        build_dim_crystals(corners, place, size, own + 31 * number, to.is_fine());
        const int row = to.row_of(y);
        to.add_foot(row, place.foot.x + place.facing.x, y - 0.5, place.foot.z, 8 * size, 4 * size, 150, true);
        to.add_body({place.lower ? Props::kOnLower : Props::kOnUpper, row, PropBuilder::kBodyTurn, y, place.foot.x}, corners);
        number++;
    }
}

}  // namespace beyond
