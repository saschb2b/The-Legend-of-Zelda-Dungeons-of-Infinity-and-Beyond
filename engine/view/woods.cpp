#include "view/woods.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/chance.h"
#include "view/grove_looks.h"
#include "view/kept_floor.h"
#include "view/valley.h"

namespace beyond {

namespace {

constexpr double kMiddle = (KeptFloor::kLeft + KeptFloor::kRight) / 2, kTwoPi = 6.283185307;
constexpr double kFirst = 648;       // nothing stands closer to the wall,
constexpr double kFar = 1010;        // and north of this there are groups instead of single trees

// Those that make the picture: high ones at both sides, each before a lighter ground, and dark ones in the lower corners.
constexpr GroveTree kChosen[] = {
    {622, 1236, 0, 1.26, -0.10, 0.02, kLimeTree},  {1206, 1108, 0, 1.26, -0.06, -0.03, kFirTree},  {446, 1010, 0, 1.25, 0, 0.02, kLimeTree},
    {1392, 1002, 0, 1.30, -0.08, 0, kFirTree},     {300, 1180, 0, 1.36, -0.12, 0.03, kFirTree},    {1616, 1196, 0, 1.28, -0.05, -0.02, kLimeTree},
    {1238, 1402, 0, 1.18, -0.14, -0.04, kLimeTree}, {556, 1452, 0, 1.24, -0.16, 0.03, kOakTree},
    {664, 1716, 0, 1.30, -0.30, 0.04, kOakTree},   {1204, 1728, 0, 1.26, -0.30, -0.05, kArmedTree}, {588, 1690, 0, 1.15, -0.34, 0, kArmedTree},
    {1296, 1700, 0, 1.18, -0.34, 0.02, kStoreyTree}, {500, 1716, 0, 1.30, -0.36, 0, kOakTree},     {1392, 1722, 0, 1.30, -0.36, 0, kOakTree},
    // Small ones at the castle's wall in the east. Without them its line cuts off the slope, when the camera comes down there.
    {1098, 634, 0, 0.80, -0.05, -0.04, kThicket},  {1136, 650, 0, 0.84, 0.10, 0.05, kYoungTree},   {1176, 640, 0, 0.92, -0.05, -0.03, kThicket},
    // Old ones, whose crowns the camera passes on its way from the menu to the hero. They are so far away from it that no leaf is large. While it
    // waits they are below its picture.
    {696, 1868, 0, 1.3, -0.2, 0, kOwnTree},        {664, 1944, 0, 1.5, -0.2, 0, kOwnTree},
};

// Whether the ground is free: the foot of the wall, the rooms with what one sees of them beside their edges, and the path to the south.
bool is_free(double x, double y, double wide) {
    constexpr double kBeforeWall = 44, kBeside = 26, kPath = 884;
    if (y < Valley::wall_line(x) + kBeforeWall) return false;
    const double aside = std::fabs(x - kMiddle);
    if (y < KeptFloor::kBottom + 24 && aside < (KeptFloor::kRight - KeptFloor::kLeft) / 2 + kBeside) return false;
    return y < KeptFloor::kBottom + 24 || std::fabs(x - kPath) > 96 + wide * 0.4 + 0.42 * (y - KeptFloor::kBottom);
}

// Old and large in the middle of a group, young or slim at its edge. The other kinds of trees have groups of their own (forest_trees.h).
int look_of(double old, double own, bool is_far, ForestKind kind) {
    constexpr int kOld[] = {kStoreyTree, kArmedTree, kOwnTree}, kYoung[] = {kYoungTree, kSlimTree, kLeaningTree, kThicket, kOwnTree};
    constexpr int kOldFar[] = {kFarThree, kFarBroad, kFarTwo, kFarPair, kFarBroad}, kYoungFar[] = {kFarRound, kFarThicket, kFarTwo, kFarHigh};
    if (is_far ? kind == ForestKind::kFir : kind != ForestKind::kRound) return is_far ? kFarFirs : look_of(kind);
    const auto choose = [&](const auto& all) { return all[static_cast<size_t>(own * static_cast<double>(std::size(all)))]; };
    if (is_far) return old > 0.5 ? choose(kOldFar) : choose(kYoungFar);
    return old > 0.5 ? choose(kOld) : choose(kYoung);
}

}  // namespace

// Finds the nearest of many trees without asking all of them.
class WoodsBuilder::Taken {
public:
    static constexpr double kReach = 96;  // further away it finds none

    void add(double x, double y, double wide) { cells_[at(x, y)].push_back({x, y, wide}); }
    // How much room is left to the nearest one for somebody who is so wide. To the north and south more counts.
    double room(double x, double y, double wide) const {
        constexpr double kDown = 1.15;
        double least = 1000;
        for (int row = -1; row < 2; row++) {
            for (int column = -1; column < 2; column++) {
                for (const One& one : cells_[at(x + column * kReach, y + row * kReach)]) {
                    const double across = one.x - x, down = (one.y - y) * kDown, far = across * across + down * down, reach = least + one.wide + wide;
                    if (reach > 0 && far < reach * reach) least = std::sqrt(far) - one.wide - wide;
                }
            }
        }
        return least;
    }

private:
    struct One {
        double x, y, wide;
    };
    static constexpr int kColumns = 30, kRows = 20;
    static size_t at(double x, double y) {
        const auto part = [](double from, double to, int most) { return std::clamp(static_cast<int>(std::floor((to - from) / kReach)) + 1, 0, most - 1); };
        return static_cast<size_t>(part(Valley::kNorth, y, kRows) * kColumns + part(Valley::kWest, x, kColumns));
    }
    std::vector<One> cells_[kColumns * kRows];
};

double Woods::band(double x, double y) {
    // They are further apart where one sees them from the side.
    constexpr double kNear = 132, kApart = 176, kPhase = 0.30;
    const double aside = x - kMiddle, bend = 40 * std::sin(aside * 0.0061 + 0.9) + 20 * std::sin(aside * 0.0153 + 2.3) - 0.15 * std::fabs(aside);
    const double at = y + bend, south = Valley::kWoods - at;
    // So many bands from the south to there, if their distance grows evenly.
    const double grows = (kApart - kNear) / (Valley::kWoods - kFirst), count = std::log(1 + grows * std::max(south, -200.0) / kNear) / grows;
    return 0.5 + 0.5 * std::cos((count + kPhase) * kTwoPi);
}

WoodsBuilder::WoodsBuilder(const std::vector<Props::Trunk>& rooms) : taken_(std::make_unique<Taken>()) {
    constexpr double kOwnWide = 19, kNorthOfFoot = 17;
    for (const Props::Trunk& trunk : rooms) {
        // Near the edges of a room each has a twin beyond it.
        for (const double x : {trunk.x, 2 * KeptFloor::kLeft - trunk.x, 2 * KeptFloor::kRight - trunk.x}) taken_->add(x, trunk.y + kNorthOfFoot, kOwnWide);
    }
    for (const GroveTree& tree : kChosen) add(tree);
}

WoodsBuilder::~WoodsBuilder() = default;

void WoodsBuilder::add(GroveTree tree) {
    constexpr double kBesideWay = 330, kBesideFrom = 1330;
    tree.z = Valley::ground(tree.x, tree.y);
    tree.tone += tone_of(kGroveLook[tree.look].tree);
    tree.beside = tree.y > kBesideFrom && std::fabs(tree.x - kMiddle) < kBesideWay;
    taken_->add(tree.x, tree.y, kGroveLook[tree.look].wide() * tree.size * 0.62);
    trees_.push_back(tree);
}

bool WoodsBuilder::step() {
    constexpr int kThrows = 9000, kPortion = 1500;
    if (next_ >= kThrows) return false;
    for (const int end = next_ + kPortion; next_ < end; next_++) try_one(next_);
    return true;
}

void WoodsBuilder::try_one(int number) {
    constexpr double kEdge = 90;
    const auto own = [&](int which) { return chance(number, which, 231); };
    const double x = Valley::kWest + kEdge + own(1) * (Valley::kEast - Valley::kWest - 2 * kEdge), y = kFirst + own(2) * (Valley::kWoods - kFirst);
    if (!is_free(x, y, 0)) return;
    const double there = Woods::band(x, y), gap = 0.5 + 0.5 * std::sin(x * 0.0230 + y * 0.011 + 1.9 * std::sin(y * 0.013)) * std::sin(x * 0.0091 - y * 0.017 + 2.0);
    if (there < 0.34 || gap > 0.93) return;
    const bool is_far = y < kFar;
    const double old = there * 0.55 + (1 - gap) * 0.45 + (own(3) - 0.5) * 0.5;
    GroveTree tree;
    tree.look = look_of(old, own(4), is_far, forest_kind_at(x, y));
    tree.size = 0.86 + 0.30 * own(5) + 0.10 * (old - 0.5);
    const double wide = kGroveLook[tree.look].wide() * tree.size * 0.62;
    if (!is_free(x, y, wide) || taken_->room(x, y, wide) < 9 * gap - 3) return;
    tree.x = x;
    tree.y = y;
    // The nearest ones stand like a dark frame around the way.
    tree.tone = (own(6) - 0.5) * 0.44 + 0.10 * (0.5 - old) - 0.30 * std::clamp((y - 1440) / 240, 0.0, 1.0);
    tree.leans = (own(7) - 0.5) * 0.16;
    // Whoever looks like the one beside it is larger or smaller than that.
    const auto far = [&](const GroveTree& other) { return std::hypot(other.x - x, other.y - y); };
    const auto beside = std::min_element(trees_.begin(), trees_.end(), [&](const GroveTree& a, const GroveTree& b) { return far(a) < far(b); });
    if (beside != trees_.end() && beside->look == tree.look && std::fabs(beside->size - tree.size) < 0.06) tree.size += beside->size > tree.size ? -0.08 : 0.08;
    add(tree);
}

std::vector<GroveTree> WoodsBuilder::take() {
    std::stable_sort(trees_.begin(), trees_.end(), [](const GroveTree& a, const GroveTree& b) { return a.y < b.y; });
    return std::move(trees_);
}

std::vector<GroveTree> Woods::grow(const std::vector<Props::Trunk>& rooms) {
    WoodsBuilder builder(rooms);
    while (builder.step()) continue;
    return builder.take();
}

std::vector<GroveTree> Woods::of_rooms(const std::vector<Props::Trunk>& rooms) {
    constexpr double kStands = 17, kTwins = 56;  // of a tree so close to an edge
    std::vector<GroveTree> all;
    for (const Props::Trunk& trunk : rooms) {
        GroveTree tree;
        tree.x = trunk.x;
        tree.y = trunk.y + kStands;
        tree.stands = kStands;
        tree.of_room = true;
        tree.size = Valley::tree_size(trunk.x, tree.y);
        tree.look = look_of(forest_kind_at(trunk.x, trunk.y));
        const auto own = [&](int which) { return chance(static_cast<int>(tree.x), static_cast<int>(tree.y), which); };
        tree.tone = (own(271) - 0.5) * 0.24 + tone_of(kGroveLook[tree.look].tree);
        tree.leans = (own(272) - 0.5) * 0.06;
        all.push_back(tree);
        for (const double edge : {KeptFloor::kLeft, KeptFloor::kRight}) {
            if (std::fabs(trunk.x - edge) >= kTwins) continue;
            tree.x = 2 * edge - trunk.x;
            all.push_back(tree);
        }
    }
    return all;
}

bool Woods::is_seen(const GroveTree& tree, const TiltedCamera& camera) {
    // So far the leaves of a crown reach, times its radius, how far the wind bends it, and a round for its roots
    constexpr double kReach = 1.26, kSways = 5, kRoots = 34;
    const GroveLook& look = kGroveLook[tree.look];
    const TiltedCamera::Way eye = camera.eye();
    const auto is_in = [&](double across, double toward, double up, double reach) {
        const double z = tree.z + up, x = tree.x + across + tree.leans * up, y = tree.y - tree.stands + toward;
        const double far = (static_cast<double>(eye.y) - y) * camera.sine() + (static_cast<double>(eye.z) - z) * camera.cosine();
        if (far < reach * 1.5) return far > -reach;  // around the eye, or behind it
        const TiltedCamera::Point at = camera.project(x, y, z);
        const double wide = reach * at.size;
        return at.x > -wide && at.x < camera.width() + wide && at.y > -wide && at.y < camera.height() + wide;
    };
    for (int i = 0; i < look.count(); i++) {
        const Lobe& lobe = look.lobes[i];
        const double across = static_cast<double>(lobe.across) * tree.size, toward = static_cast<double>(lobe.toward) * tree.size;
        // A model beside the way of the camera is turned (surroundings.cpp).
        const double turned = tree.beside ? 0.77 * std::hypot(across, toward) : 0;
        const double reach = static_cast<double>(lobe.radius * std::max(lobe.stretch, 1.0f)) * tree.size * kReach + kSways + turned;
        if (is_in(across, toward, static_cast<double>(lobe.up) * tree.size, reach)) return true;
    }
    return look.stem > 0 && is_in(0, 0, kRoots * 0.4, kRoots * tree.size);
}

}  // namespace beyond
