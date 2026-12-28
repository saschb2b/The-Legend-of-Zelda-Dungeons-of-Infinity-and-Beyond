#include "view/young_wood.h"

#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/forest_crowns.h"
#include "view/forest_trees.h"
#include "view/leaves.h"
#include "view/limbs.h"
#include "view/stature.h"
#include "view/wood_plans.h"
#include "view/wood_stock.h"

namespace beyond {

namespace {

constexpr double kDegree = 3.14159265358979 / 180;

Vector out_to(double degrees) { return {std::cos(degrees * kDegree), std::sin(degrees * kDegree), 0}; }

// Two trees so close beside each other that nobody gets through, from the west to the east
struct Pair {
    const Props::Trunk *west, *east;
    Vector middle() const { return {(west->x + east->x) / 2, (west->y + east->y) / 2, west->lower ? kLowerFloor : 0}; }
};
std::vector<Pair> find_pairs(const Props& props) {
    constexpr double kBeside = 50, kInLine = 4;
    std::vector<Pair> pairs;
    for (const Props::Trunk& west : props.trunks) {
        for (const Props::Trunk& east : props.trunks) {
            if (west.of_forest && east.of_forest && east.x > west.x && east.x - west.x < kBeside && std::fabs(east.y - west.y) < kInLine) pairs.push_back({&west, &east});
        }
    }
    return pairs;
}

class YoungWood {
public:
    YoungWood(PropBuilder& builder, const Props& props, bool fine) : builder_(builder), props_(props), fine_(fine) {
        sight_.around = true;
        sight_.coarse = !fine;
    }

    void build() {
        // What is known of the first two rooms. It is beside the way, but does not show one.
        constexpr struct { double x, y; bool is_stump; } kKnown[] = {{792, 1103, false}, {856, 1295, true}};
        for (const Props::Trunk& trunk : props_.trunks) {
            if (!trunk.of_forest) continue;
            const ForestKind kind = forest_kind_at(trunk.x, trunk.y);
            if (kind == ForestKind::kAncient) continue;
            at_x_ = static_cast<int>(trunk.x);
            at_y_ = static_cast<int>(trunk.y);
            add_roots({trunk.x, trunk.y, trunk.lower ? kLowerFloor : 0}, forest_tree(kind).bark);
        }
        for (const Pair& pair : find_pairs(props_)) {
            const Vector middle = pair.middle();
            at_x_ = static_cast<int>(std::lround(middle.x)), at_y_ = static_cast<int>(std::lround(middle.y));
            const auto known = std::find_if(std::begin(kKnown), std::end(kKnown), [&](const auto& one) { return std::fabs(one.x - middle.x) < 4 && std::fabs(one.y - middle.y) < 4; });
            if (known != std::end(kKnown)) known->is_stump ? add_stump(middle) : add_dead(middle, *pair.east);
            else if (own(0) < 0.62) add_young(middle, *pair.west, *pair.east);
        }
    }

private:
    double own(int which) const { return chance(at_x_, at_y_, 1010 + which); }
    PropBuilder::Order order_of(const Vector& foot) const {
        return {foot.z < 0 ? Props::kOnLower : Props::kOnUpper, builder_.row_of(foot.y), PropBuilder::kBodyTurn, foot.y, foot.x};
    }
    // The same limb once more in few quads throws its shadow.
    void add(const Limb& limb) {
        add_limb(limb, wood_);
        Limb plain = limb;
        plain.kind = WoodKind::kPlain;
        plain.sides = 4, plain.steps = 1;
        add_limb(plain, leaves_);
    }
    void finish(const Vector& foot) {
        builder_.add_whole(order_of(foot), leaves_, wood_);
        leaves_.clear(), wood_.clear();
    }

    // The young leaves lean out from a common stem.
    void shoot(Leaves& green, Vector at, int seed, double tall) {
        const int count = fine_ ? 9 : 6;
        for (int i = 0; i < count; i++) {
            const Vector way = out_to(360 * own(seed) + 137.5 * i);
            const double reach = 0.3 + 1.2 * own(seed + 1 + i);
            Leaves::Leaf leaf;
            leaf.root = at + way * 0.45;
            leaf.normal = unit(Vector{0, 0, reach} - way);
            leaf.down = unit(Vector{0, 0, 1} + way * reach);
            leaf.long_by = tall * (0.72 + 0.38 * own(seed + 11 + i));
            leaf.wide = 0.30;
            leaf.like.form = LeafForm::kPointed;
            leaf.like.colours = kBushColours;
            leaf.like.own = own(seed + 21 + i);
            leaf.like.light = 0.4 + 0.22 * leaf.like.own;
            leaf.like.flex = 0.12;
            green.add(leaf);
        }
    }

    // The tree stops him 55 pixels behind the trunk. Two roots wind out into that ground, rise and sink
    // under the grass. Their forks shelter a few young shoots along the edge.
    void add_roots(const Vector& foot, BarkSort bark) {
        Leaves green;
        const double drift = 9 * own(1) - 4.5;
        const int longest = own(2) < 0.5 ? -1 : 1;
        for (int side : {-1, 1}) {
            const int seed = side < 0 ? 20 : 240;
            const auto at = [&](double x, double back, double high) { return foot + Vector{x * side, -back, high}; };
            const double shoulder = 12 + 6 * own(seed), bend = 16 + 4 * own(seed + 1);
            const double fork = 22 + 7 * own(seed + 2), reach = 50 + 1.7 * own(seed + 3);
            Limb root;
            root.is_on_ground = true;
            root.bark = bark;
            root.sides = fine_ ? 5 : 4;
            root.steps = 1;
            root.moss = 0.6 + 0.4 * own(seed + 4);
            root.around = 32 * own(seed + 5);
            const double rise = side == longest ? 3.4 : 0.3;
            root.bends = {{at(4, 3, 5), 5}, {at(shoulder, 11, 3.3), 4.4}, {at(bend, fork, 2.4), 3.8},
                          {at(10 + 7 * own(seed + 6), 37, rise), 2.9}, {at(19.8, reach, 4.1), 2.5}, {at(21, 53, -1), 0.5}};
            add(root);
            root.sides = fine_ ? 4 : 3;
            root.bends = {{at(shoulder, 11, 3), 3.4}, {at(19, 6, 2.4), 2.7}, {at(21, -4, -1), 0.5}};
            add_limb(root, wood_);
            root.bends = {{at(19.8, reach, 4.1), 2.3}, {at(10, 52 - 1.6 * own(seed + 11), 4.1), 1.8}, {at(5, 47, -0.5), 0.6}};
            add(root);
            if (side == longest) {
                root.bends = {{at(bend, fork, 2), 3.1}, {at(9, 33, 3.3), 2.7}, {at(drift, 51, 4.1), 2.5}, {at(-6, 53, -1), 0.8}};
                add(root);
            }
            shoot(green, at(17, 33 + 4 * own(seed + 8), 0), seed + 50, 11 + 3 * own(seed + 9));
            shoot(green, at(12, reach, 0), seed + 90, 8 + 4 * own(seed + 7));
        }
        shoot(green, foot + Vector{drift, -48, 0}, 520, 12);
        shoot(green, foot + Vector{-drift, -23, 0}, 560, 12 + 5 * own(4));
        const auto tips = green.take();
        leaves_.insert(leaves_.end(), tips.begin(), tips.end());
        auto order = order_of(foot);
        order.stays = true;
        builder_.add_whole(order, leaves_, wood_);
        leaves_.clear();
        wood_.clear();
    }

    // As its elders are, but slim, and it leans to where there is more light.
    void add_young(const Vector& middle, const Props::Trunk& west, const Props::Trunk& east) {
        ForestKind kind = forest_kind_at(west.x, west.y);
        if (kind == ForestKind::kWillow || kind == ForestKind::kAncient || kind == ForestKind::kFir) kind = forest_kind_at(east.x, east.y);
        if (kind == ForestKind::kWillow || kind == ForestKind::kAncient || kind == ForestKind::kFir) kind = ForestKind::kRound;
        const Tree& tree = forest_tree(kind);
        const Vector foot = middle + Vector{6 * own(1) - 3, -6 * own(2), 0};
        const double tall = 40 + 34 * own(3), thick = 1.2 + 0.9 * own(4), leans = 0.05 + 0.10 * own(5);
        const Vector way = out_to(60 + 60 * own(6));
        const auto at = [&](double up) { return foot + way * (leans * up * up / tall) + out_to(200 * own(7)) * (1.6 * std::sin(up * 0.09)) + Vector{0, 0, up}; };
        Limb stem;
        stem.bark = kind == ForestKind::kLime ? BarkSort::kSmooth : BarkSort::kFurrowed;
        stem.sides = fine_ ? 7 : 5, stem.steps = 2;
        stem.bends = {{at(-2), thick * 1.7, 0.6}, {at(3), thick * 1.15, 0.6}, {at(tall * 0.35), thick, 0.7}, {at(tall * 0.7), thick * 0.75, 0.7}, {at(tall), thick * 0.35, 0.6}};
        stem.around = 40 * own(8), stem.along = 30 * own(9), stem.moss = 0.3;
        add(stem);
        const int boughs = 4 + static_cast<int>(3 * own(10));
        Tree leafy = fine_ ? tree : with_large_leaves(tree);
        leafy.leaf *= 0.72;
        for (int i = 0; i < boughs; i++) {
            const double part = static_cast<double>(i) / (boughs - 1), up = tall * (0.50 + 0.52 * part), far = (9.5 - 5.5 * part) * (0.8 + 0.5 * own(20 + i));
            const Vector to = out_to(360 * own(11) + 137.5 * i), end = at(up) + to * far + Vector{0, 0, 3 + 2 * own(30 + i)};
            Limb arm = stem;
            arm.sides = fine_ ? 5 : 3, arm.moss = 0;
            arm.bends = {{at(up - 2), thick * 0.5, 0.6}, {at(up) + to * (far * 0.5) + Vector{0, 0, 1}, thick * 0.35, 0.6}, {end, thick * 0.12, 0.7}};
            add_limb(arm, wood_);
            const double wide = (8.5 - 3 * part) * (0.85 + 0.4 * own(40 + i));
            put_cloud(grow_cloud(leafy, 50 + i, sight_, wide, wide * (0.62 + 0.3 * own(50 + i))), tree, end, foot.z, leaves_);
        }
        for (Corner& corner : leaves_) corner.colour = (corner.colour & 0xff00ffffu) | static_cast<uint32_t>((corner.colour >> 16 & 0xff) * 0.45) << 16;  // below the crowns of the others
        finish(foot);
    }

    // Its bark fell off long ago. Somebody heavier holds it.
    void add_dead(const Vector& middle, const Props::Trunk& holds) {
        const Vector foot = middle + Vector{-9, 3, 0}, top{holds.x + 9, holds.y + 5, middle.z + 86}, way = unit(top - foot), aside = unit(cross(way, Vector{0, 1, 0}));
        const double tall = length(top - foot);
        const auto at = [&](double up) { return foot + way * up + aside * (3.5 * std::sin(up / tall * 3.0)); };
        Limb stem;
        stem.bark = BarkSort::kBare;
        stem.sides = fine_ ? 10 : 6, stem.steps = fine_ ? 3 : 2, stem.moss = 0.5;
        stem.bends = {{at(-3), 5.2, 0.6}, {at(4), 4.2, 0.7}, {at(tall * 0.3), 3.4, 0.9}, {at(tall * 0.6), 2.8, 0.9}, {at(tall * 0.85), 2.0, 0.9}, {at(tall), 0.5, 0.9}};
        stem.around = 30, stem.along = 12;
        add(stem);
        // Half of its roots came out of the ground.
        for (int i = 0; i < 7; i++) {
            const Vector to = unit(out_to(200 + 40 * i) + Vector{0, 0, i < 4 ? 0.55 - 0.1 * i : -0.25}) * (9 + 5 * own(60 + i));
            Limb root = stem;
            root.sides = 5, root.steps = 2, root.is_on_ground = i >= 4;
            root.bends = {{at(1), 2.4, 0.5}, {at(1) + to * 0.55 + Vector{0, 0, 1.5}, 1.7, 0.6}, {at(0) + to + Vector{0, 0, i < 4 ? 1.5 : -3}, 0.3, 0.6}};
            add_limb(root, wood_);
        }
        // What is left of its boughs
        for (int i = 0; i < 6; i++) {
            const double up = tall * (0.36 + 0.10 * i), far = 7 + 9 * own(70 + i);
            const Vector to = unit(cross(way, out_to(70 + 130 * i)) + way * 0.6);
            Limb arm = stem;
            arm.sides = 5, arm.steps = 2, arm.moss = 0;
            arm.bends = {{at(up), 1.5, 0.7}, {at(up) + to * (far * 0.55) + Vector{0, 0, 1}, 0.9, 0.8}, {at(up) + to * far + Vector{0, 0, 4 * own(80 + i) - 1}, 0.12, 0.9}};
            add_limb(arm, wood_);
        }
        finish(foot);
    }

    // Somebody felled it long ago: the foot of a tree like the others, only smaller, and the rings of its years inside of the bark.
    void add_stump(const Vector& middle) {
        constexpr double kSize = 0.66, kCut = 8.2, kLonger = 1.5;
        constexpr int kSides = 24;
        const Vector foot = middle + Vector{0, 1, 0};
        const Tree& tree = forest_tree(ForestKind::kRound);
        std::vector<Corner> whole;
        plant_there(WoodStock::all().wood(at_x_ % kTreeVariants, sight_), foot.x - tree.middle, foot.y + tree.stands, foot.z, false, 0, whole);
        double rim[kSides] = {};  // So far its bark is from its middle there, all around.
        for (size_t i = 0; i + 3 < whole.size(); i += 4) {
            double low = 1e9;
            for (size_t k = i; k < i + 4; k++) {
                const Vector at = foot + (Vector{whole[k].x, whole[k].y, whole[k].z} - foot) * kSize;
                whole[k].x = static_cast<float>(at.x), whole[k].y = static_cast<float>(at.y), whole[k].z = static_cast<float>(at.z);
                low = std::min(low, at.z - foot.z);
            }
            if (low > kCut) continue;  // The bark stands a little higher than what it lies around.
            for (size_t k = i; k < i + 4; k++) {
                wood_.push_back(whole[k]);
                const double x = whole[k].x - foot.x, y = whole[k].y - foot.y;
                double& far = rim[(static_cast<int>(std::lround(std::atan2(y, x) / kDegree * kSides / 360)) + kSides) % kSides];
                if (whole[k].z - foot.z > kCut - 1) far = std::max(far, std::hypot(x, y));
            }
        }
        const auto cut_at = [&](int side) {
            const Vector out = side < 0 ? Vector{0, 0, 0} : out_to(360.0 * side / kSides) * (0.97 * rim[side % kSides]);
            WoodCorner corner;
            corner.at = foot + out + Vector{0, 0, side < 0 ? kCut - 0.4 : kCut - 0.7};
            corner.along = {0, 1, 0};
            corner.kind = WoodKind::kCut;
            corner.around = WoodCorner::kHeart + out.x * kLonger, corner.way = WoodCorner::kHeart + out.y * kLonger;
            corner.fold = side < 0 ? 6 : 0;
            corner.moss = 0.75, corner.high = WoodCorner::kHighest;
            return corner;
        };
        for (int side = 0; side < kSides; side += 2) {
            for (const int at : {-1, side, side + 1, side + 2}) wood_.push_back(cut_at(at).packed());
        }
        Limb plain;
        plain.kind = WoodKind::kPlain;
        plain.sides = 5, plain.steps = 1;
        plain.bends = {{foot + Vector{0, 0, -1}, 8}, {foot + Vector{0, 0, kCut}, 5.5}};
        add_limb(plain, leaves_);
        finish(foot);
    }

    PropBuilder& builder_;
    const Props& props_;
    bool fine_;
    PlantSight sight_;
    int at_x_ = 0, at_y_ = 0;
    std::vector<Corner> leaves_, wood_;
};

}  // namespace

void build_young_wood(PropBuilder& builder, const Props& props, bool fine) {
    if (AllAround::is_on()) YoungWood(builder, props, fine).build();
}

}  // namespace beyond
