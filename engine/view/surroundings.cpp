#include "view/surroundings.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/chance.h"
#include "view/kept_floor.h"
#include "view/matter.h"
#include "view/rampart.h"
#include "view/valley.h"

namespace beyond {

namespace {

constexpr double kMiddle = (KeptFloor::kLeft + KeptFloor::kRight) / 2;
constexpr double kLeft = KeptFloor::kLeft - kRim * kTile, kRight = KeptFloor::kRight + kRim * kTile;  // so far the room's ground reaches
constexpr double kPath = 888;
constexpr double kPassed = 1800;  // The camera passes the trees behind that on its way to the hero.

float number(double value) { return static_cast<float>(value); }

double smooth(double low, double high, double at) {
    const double part = std::clamp((at - low) / (high - low), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

// To and fro between 0 and `length`.
double back_and_forth(double at, double length) {
    const double part = std::fmod(std::fabs(at), 2 * length);
    return part < length ? part : 2 * length - part;
}

// The castle's wall goes on as in a mirror at first. Then its pieces stand as high as the ground, and the tower of each hides the step.
constexpr int kFlat = 13, kWide = 23;  // columns
constexpr double kPast = 32;           // so far the room's wall goes on by itself
constexpr double kWestEnds[] = {656, 480, 296, 120, -48, -224}, kEastEnds[] = {1144, 1320, 1496, 1680, 1848, 2024};

Rampart::Annex annex_of(size_t which) {
    constexpr int kColumns = KeptFloor::kColumns;
    if (which == 0) return {KeptFloor::kLeft, KeptFloor::kWestLine, kColumns, 0, kFlat, 0, KeptFloor::kLeft - kPast, false};
    if (which == 1) return {KeptFloor::kLeft, KeptFloor::kEastLine, kColumns, kColumns - kFlat, kColumns, 0, KeptFloor::kRight + kPast, false};
    which -= 2;
    if (which < std::size(kWestEnds)) {
        const double end = kWestEnds[which];
        return {end - kWide * kTile, KeptFloor::kWestLine, kWide + 1, 0, kWide, Valley::ground(end - 50, KeptFloor::kWestLine), 0, true};
    }
    const double end = kEastEnds[which - std::size(kWestEnds)];
    return {end - kWide * kTile, KeptFloor::kEastLine, kWide + 1, 0, kWide, Valley::ground(end + 50, KeptFloor::kEastLine), end, true};
}
constexpr size_t kAnnexes = 2 + std::size(kWestEnds) + std::size(kEastEnds);

}  // namespace

// --- The path --------------------------------------------------------------------------------------------------------

// It goes on, as if in mirrors between its last row in the room and the place where it gets wide. Beside it that would show tufts on which no
// blade grows.
void Surroundings::add_land(Relief& relief) {
    constexpr double kOver = 1;  // so far it lies over the edge of the room's own ground, or there would be gaps between them here and there
    constexpr double kLast = KeptFloor::kBottom - 0.5, kFirst = 1498, kFold = 2 * kLast - kFirst;
    constexpr double kPathLeft = 864, kPathRight = 912, kPastPath = 928, kStep = 16;
    // Behind its last row nothing takes light away from the room's own ground. That ends in the middle of its last pixels, because the flat picture
    // is empty beside them and a smooth one would show a dark line there.
    for (Corner& corner : relief.corners) {
        if (static_cast<double>(corner.y) > KeptFloor::kBottom - kRim * kTile && corner.z == 0) corner.colour |= 0x00ff0000u;
        if (static_cast<double>(corner.y) == KeptFloor::kBottom && corner.z == 0) corner.y -= 0.5f, corner.v -= 0.5f;
    }
    const uint32_t first = static_cast<uint32_t>(relief.corners.size() / 4);
    const auto add = [&](double x0, double y0, double x1, double y1, Matter::Kind matter) {
        for (int i = 0; i < 4; i++) {
            const double x = i == 1 || i == 2 ? x1 : x0, y = i >= 2 ? y1 : y0;
            // Everywhere else the same piece of the room, where nothing but grass grows
            const bool is_path = x0 >= kPathLeft && x0 < kPastPath;
            const double u = is_path ? x : 776 + back_and_forth(x - kLeft, 64), v = is_path ? kLast - back_and_forth(std::max(y - kLast, 0.0), kLast - kFirst) : 1104 + back_and_forth(y, 288);
            relief.corners.push_back({number(x), number(y), 0, 0xffff8080u, number(u), number(v) + Relief::kMatter * static_cast<float>(matter)});
        }
    };
    for (double y = KeptFloor::kBottom - kOver; y < Valley::kSouth;) {
        const double next = y < kFold ? kFold : std::min(y + kLast - kFirst, Valley::kSouth);
        for (double x = kLeft; x < kRight;) {
            const double to = x < KeptFloor::kLeft ? KeptFloor::kLeft : x < KeptFloor::kRight ? x + kStep : kRight;
            add(x, y, to, next, x >= kPathLeft && x < kPathRight ? Matter::kEarth : Matter::kGrass);
            x = to;
        }
        y = next;
    }
    const uint32_t count = static_cast<uint32_t>(relief.corners.size() / 4) - first;
    relief.parts.push_back({Relief::kUpperRim, Relief::kLevel, first, count, number(KeptFloor::kBottom), number(Valley::kSouth)});
}

// --- What stands there -----------------------------------------------------------------------------------------------

bool Surroundings::step(PropBuilder& builder, Props& props) {
    size_t step = static_cast<size_t>(step_++);
    if (step < kAnnexes) {
        Rampart::add_annex(builder, props, annex_of(step));
        return true;
    }
    step -= kAnnexes;
    if (step == 0) {
        if (!woods_) woods_ = std::make_unique<WoodsBuilder>(props.trunks);
        if (woods_->step()) {
            step_--;
            return true;
        }
        trees_ = woods_->take();
        woods_.reset();
        if (!builder.is_fine()) return false;
        for (const GroveTree& tree : trees_) {
            if (tree.beside) models_.push_back(&tree);
        }
        return !models_.empty();
    }
    const GroveTree& tree = *models_[step - 1];
    add_tree(builder, tree, false);
    if (tree.y > Valley::kFromAbove && tree.y <= kPassed) add_tree(builder, tree, true);
    return step < models_.size();
}

const std::vector<Corner>& Surroundings::leaves(LobeKind kind, int variant, bool later) {
    std::vector<Corner>& all = leaves_[later][static_cast<int>(kind)][variant];
    if (all.empty()) all = grow_lobe(kind, variant, later ? PlantSight() : sight_);
    return all;
}

// With the same crowns as its picture has. They only have leaves where the camera sees them while it waits, and those that it passes at last are
// turned to its way. On those that are left the game's camera looks down, so they give way to others with leaves for that (grove.h).
void Surroundings::add_tree(PropBuilder& builder, const GroveTree& tree, bool later) {
    constexpr double kTurned = 45;
    const GroveLook& look = kGroveLook[tree.look];
    const int x = static_cast<int>(tree.x), y = static_cast<int>(tree.y), boughs = static_cast<int>(chance(x, y, 263) * PlantCorner::kBoughs);
    std::vector<Corner> corners;
    if (stem_.empty()) stem_ = grow_stem(sight_);
    const auto add = [&](Corner corner, const Vector& at) {
        corner.x = number(at.x);
        corner.y = number(at.y);
        corner.z = number(at.z);
        corners.push_back(corner);
    };
    for (const GroveLook::Stem& stem : look.stems()) {
        const double wide = stem.wide / kStemWide, up = stem.high / kStemHigh;
        for (const Corner& corner : stem_) {
            const double z = static_cast<double>(corner.z) * up;
            add(corner, {static_cast<double>(corner.x) * wide + stem.aside * z / std::max(stem.high, 1.0), static_cast<double>(corner.y) * wide, z});
        }
    }
    for (int i = 0; i < look.count(); i++) {
        const Lobe& lobe = look.lobes[i];
        const double radius = static_cast<double>(lobe.radius), scale = radius / lobe_tree(look.kind(lobe)).radius, tall = scale * static_cast<double>(lobe.stretch);
        const Vector middle{static_cast<double>(lobe.across), static_cast<double>(lobe.toward), static_cast<double>(lobe.up)};
        for (Corner corner : leaves(look.kind(lobe), (tree.look + i) % kLobeVariants, later)) {
            const Vector at = middle + Vector{static_cast<double>(corner.x) * scale, static_cast<double>(corner.y) * scale, static_cast<double>(corner.z) * tall};
            corner.v += static_cast<float>(((bough_of(corner) + boughs + i * 11) % PlantCorner::kBoughs - bough_of(corner)) * 32);  // for its own time in the wind
            darken(corner, light_in(look, i, at));
            add(corner, at);
        }
    }
    tint_leaves(corners, 0.4 * tree.tone);
    if (tree.y > kPassed) turn_plant(corners, 0, tree.x > kPath ? kTurned : -kTurned);
    for (Corner& corner : corners) {
        const double z = static_cast<double>(corner.z);
        corner.x = number(tree.x + (static_cast<double>(corner.x) + tree.leans * z) * tree.size);
        corner.y = number(tree.y - tree.stands + static_cast<double>(corner.y) * tree.size);
        corner.z = number(tree.z + z * tree.size);
    }
    const int row = builder.row_of(tree.y);
    PropBuilder::Order order{later ? Props::kNearTrees : Props::kReachingUp, row, PropBuilder::kBodyTurn, tree.y, tree.x};
    order.trunk = tree.x;
    builder.add_plant(order, corners);
    if (later) return;
    const double wide = std::max(static_cast<double>(look.stem), 4.0) * 2.5 * tree.size;
    builder.add_foot(row, tree.x, tree.y - tree.stands + 2, tree.z, wide, wide * 0.6, 200, true);
}

// --- The meadow ------------------------------------------------------------------------------------------------------

// Thick below the trees and in patches between them, as far as one can tell blades apart. The room has its own meadow, which reaches a little to both sides.
void Surroundings::add_meadow(Planter& planter, bool is_fine) const {
    constexpr double kBeside = 3 * kTile, kFirst = 1300, kAside = 330;
    const int throws = is_fine ? 2600 : 1100;
    for (int i = 0; i < throws; i++) {
        const auto own = [&](int which) { return chance(i, which, 251); };
        const double x = kMiddle - kAside + own(1) * 2 * kAside, y = kFirst + own(2) * (Valley::kWoods - kFirst - 20);
        const bool is_south = y > KeptFloor::kBottom;
        if (!is_south && x > KeptFloor::kLeft - kBeside && x < KeptFloor::kRight + kBeside) continue;
        const double from_path = is_south ? std::fabs(x - kPath) - 26 : 1000;
        if (from_path < 0) continue;
        double nearest = 1e6;
        for (const GroveTree& tree : trees_) {
            const double across = tree.x - x, down = (tree.y - y) * 1.3;
            nearest = std::min(nearest, across * across + down * down);
        }
        nearest = std::sqrt(nearest);
        if (nearest < 11) continue;
        const double patch = 0.5 + 0.5 * std::sin(x * 0.037 + 2.1 * std::sin(y * 0.021)) * std::sin(y * 0.043 + 1.3 * std::sin(x * 0.019));
        const double wild = std::max({1 - smooth(20, 46, nearest), 0.9 * smooth(0.55, 0.85, patch), 0.8 * (1 - smooth(2, 16, from_path))});
        if (own(3) > 0.12 + 0.88 * wild) continue;
        planter.go_to(Meadow::kOnUpper, Valley::ground(x, y), is_south && from_path < 24);
        const double kind = own(4);
        if (kind < 0.09 * wild) planter.add_fern(x, y, 7 + 5 * own(5));
        else if (kind > 0.985) planter.add_flower(x, y, 6 + 3 * own(5), own(6));
        else if (kind > 0.55) planter.add_tuft(x, y, 2.4 + 1.8 * own(5), 4 + static_cast<int>(3 * own(6)), 5 + 5 * own(7));
        else planter.add_blades(x, y, 3.4 + 3.6 * own(5), 1 - 0.3 * wild);
    }
    // They hang over both edges of the path, as they do in the room.
    constexpr double kEdges[] = {878, 912};
    planter.go_to(Meadow::kOnUpper, 0, true);
    for (const double edge : kEdges) {
        const int count = static_cast<int>((Valley::kWoods - KeptFloor::kBottom) / 1.25);
        for (int i = 0; i < count; i++) {
            const auto own = [&](int which) { return chance(i, which, static_cast<int>(edge)); };
            const double y = KeptFloor::kBottom + (Valley::kWoods - KeptFloor::kBottom) * (i + 0.8 * own(1)) / count;
            planter.add_blade(edge + (own(2) - 0.5) * 5, y, 3 + 4.5 * own(3), (own(4) - 0.5) * 4.5, 0.65 + 0.3 * own(5));
        }
    }
}

}  // namespace beyond
