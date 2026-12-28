#include "view/stature.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/forest_crowns.h"
#include "view/limbs.h"
#include "view/wood.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979, kDegree = kPi / 180;
constexpr double kStock = 7.4, kForks = 52, kTop = 93;  // how thick the trunks of wood_plans.h are, and where their boughs begin and end

double softly(double from, double to, double at) {
    const double part = std::clamp((at - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}
Vector out_to(double degrees) { return {std::cos(degrees * kDegree), std::sin(degrees * kDegree), 0}; }

// One trunk of a tree
struct Stem {
    double thick, forks, top, spread;
    Vector leans, bows;
    // Its middle at this height, from that of its foot
    Vector heart(double up) const {
        const double over = up < 4 ? 0 : up < 16 ? (up - 4) * (up - 4) / 24 : up - 10;
        return leans * over + bows * std::sin(kPi * std::clamp((up - 6) / (top - 6), 0.0, 1.0)) + Vector{0, 0, up};
    }
    // Where a place of the wood of wood_maker.h comes, from the middle of its foot
    Vector moved(const Vector& at) const {
        constexpr double kFoot = 10;
        const double up = at.z < kFoot ? at.z : at.z < kForks ? kFoot + (at.z - kFoot) * (forks - kFoot) / (kForks - kFoot) : forks + (at.z - kForks) * (top - forks) / (kTop - kForks);
        const double slim = 1 + (thick - 1) * softly(3, 13, at.z), wide = slim + (spread - slim) * softly(kForks - 4, kForks + 26, at.z);
        return Vector{at.x * wide, at.y * wide, 0} + heart(up);
    }
};
// Those beside the way of the first two rooms, where one walks past each of them. All others are what their place makes of them.
struct Known {
    int x, y;
    double thick, tall;            // beside what its kind has
    double leans = 0, toward = 0;  // in pixels for each of height, and in degrees
    double wide = 1, spread = 1;   // of its crown and of its boughs
    bool is_twin = false;
    double bough = 0, bough_to = 0;
};
constexpr Known kKnown[] = {
    // The game's own trees, from the start to the wall
    {784, 1567, 0.80, 1.10, 0.05, 200}, {992, 1535, 1.20, 0.85}, {808, 1423, 1.24, 0.86, 0.08, 170, 1.12, 1.15}, {1016, 1351, 0.72, 1.22, 0.04, 40, 0.86, 0.7}, {968, 1351, 0.96, 1.00, 0.03, 60, 1, 1, true},
    {864, 1335, 0.60, 1.26, 0.03, 300, 0.80, 0.70}, {816, 1335, 1.18, 0.80, 0.06, 220, 1.10, 1.1}, {768, 1335, 0.70, 1.05}, {832, 1295, 0.92, 1.08, 0.10, 330, 0.94}, {984, 1303, 0.58, 1.18, 0.07, 150, 0.84, 0.72},
    {1032, 1303, 1.15, 0.90}, {800, 1199, 0.64, 1.16, 0.09, 20, 0.86, 0.75}, {792, 1151, 1.20, 0.92, 0.04, 180, 1.1, 1.1}, {816, 1103, 0.78, 1.22, 0.06, 340, 0.92, 0.8}, {1000, 1087, 1.26, 0.80, 0.07, 30, 1.14, 1.2},
    {904, 1055, 1.06, 1.02, 0.02, 90, 1, 1, true}, {784, 1007, 0.62, 1.24, 0.04, 100, 0.84, 0.7}, {984, 895, 0.66, 1.22, 0.05, 60, 0.84, 0.72}, {768, 879, 1.10, 0.95}, {816, 799, 1.24, 0.84, 0.06, 200, 1.1, 1.15},
    {768, 799, 1.14, 0.90}, {1016, 799, 0.75, 1.10}, {792, 759, 0.70, 1.20, 0.05, 160, 0.88, 0.75}, {976, 671, 0.68, 1.12, 0.04, 80, 0.88, 0.8}, {1000, 631, 1.16, 0.90},
    // Oaks: the first of them carries a heavy bough.
    {808, 1519, 1.40, 1.06, 0.03, 90}, {832, 1375, 1.36, 1.00, 0.04, 190, 1, 1}, {1000, 1207, 1.26, 1.06, 0.03, 0, 1, 1, false, 50, 205}, {984, 1167, 1.10, 0.90, 0.06, 20}, {784, 1055, 1.36, 1.10, 0.03, 180, 1, 1, false, 46, 25}, {904, 719, 1.30, 0.92, 0.05, 250},
    // A fir, limes, and one of these that forks
    {1032, 1167, 0.56, 0.80}, {1024, 671, 0.58, 0.78}, {1000, 1391, 0.80, 1.10, 0.05, 330}, {992, 1439, 0.60, 0.92, 0.04, 200}, {824, 1247, 0.86, 1.08, 0.05, 100, 1, 1, true}, {776, 1247, 0.60, 1.05}, {784, 1295, 0.80, 0.84, 0.05, 140}, {968, 799, 0.72, 1.08, 0.05, 40}, {1000, 759, 0.58, 0.90, 0.05, 300}, {816, 719, 0.62, 1.10, 0.04, 220},
};

Stem stem_of(const Stature& stature) {
    return {stature.thick, stature.forks, stature.top, stature.spread, out_to(stature.toward) * stature.leans, out_to(stature.toward) * -stature.bows};
}
// Those of a twin lean away from each other.
Stem half_of(const Stature& stature, int which) {
    Stem stem = stem_of(stature);
    const double side = which ? -1 : 1, lower = which ? 0.86 : 1;
    stem.thick *= which ? 0.60 : 0.72;
    stem.leans = stem.leans + out_to(stature.toward + 90) * (side * (which ? 0.24 : 0.15));
    stem.bows = out_to(stature.toward + 90) * (side * 2.5);
    stem.forks *= lower;
    stem.top *= lower;
    return stem;
}

bool is_ground(const Corner& corner) { return is_wood(corner) && (kind_of_wood(corner) == WoodKind::kSoil || kind_of_wood(corner) == WoodKind::kBlade); }

void set_high(Corner& corner, int high) { corner.u = static_cast<float>((static_cast<int>(corner.u) & 8191) | std::clamp(high, 0, 1023) << 13); }

}  // namespace

Tree tree_around(const Tree& tree) {
    Tree own = tree;
    const auto grow = [&](double high, double radius, double rise) { own.high = high, own.radius = radius, own.rise = rise; };
    switch (tree.kind) {
        case Tree::kOak: grow(70, 34, 24); break;
        case Tree::kLime: grow(90, 24, 46); break;
        case Tree::kWillow: grow(84, 29, 19); break;
        case Tree::kFir: grow(84, 24, 54); break;
        default:
            // Somebody who walks among them looks up to their crowns.
            constexpr double kHigher = 1.75, kWider = 1.12;
            grow(tree.high * kHigher, tree.radius * kWider, tree.rise * kWider);
    }
    return own;
}

// What all trees of a kind have there
static Stature usual_of(const Tree& tree) {
    Stature usual;
    usual.high = tree_around(tree).high;
    switch (tree.kind) {
        case Tree::kOak: usual.forks = 36, usual.top = 74, usual.spread = 1.25; break;
        case Tree::kLime: usual.forks = 54, usual.top = 112, usual.spread = 0.62; break;
        case Tree::kWillow: usual.forks = 40, usual.top = 82, usual.spread = 0.95; break;
        case Tree::kFir: usual.is_round = true, usual.top = 139; break;
        case Tree::kAncient: usual.forks = 50, usual.top = 90, usual.spread = 1.1; break;
        default: break;
    }
    return usual;
}

Stature stature_at(const Tree& tree, double x, double y) {
    const int at_x = static_cast<int>(std::lround(x)), at_y = static_cast<int>(std::lround(y));
    const auto own = [&](int which, double least, double most) { return least + (most - least) * chance(at_x, at_y, 960 + which); };
    Stature stature = usual_of(tree);
    stature.toward = own(1, 0, 360);
    stature.turned = own(2, -45, 45);
    // Slim ones are often tall, and stout ones low.
    const double tall = own(3, 0, 1);
    const auto grow = [&](double by) {
        stature.high *= by, stature.forks *= by, stature.top *= by;
    };
    switch (tree.kind) {
        case Tree::kOak:
            stature.thick = own(4, 1.16, 1.38);
            stature.leans = own(5, 0, 0.05), stature.bows = own(6, 0, 2.5);
            grow(0.90 + 0.24 * tall);
            break;
        case Tree::kLime:
            stature.thick = own(4, 0.58, 0.84);
            stature.leans = own(5, 0, 0.05), stature.bows = own(6, 0, 2);
            stature.tall = 0.84 + 0.28 * tall, stature.wide = own(7, 0.90, 1.10);
            grow(0.82 + 0.28 * tall);
            break;
        case Tree::kWillow:
            stature.thick = 1.14;
            stature.leans = own(5, 0.10, 0.15), stature.bows = 4;
            break;
        case Tree::kFir:
            stature.thick = own(4, 0.55, 0.74);
            stature.leans = own(5, 0, 0.025), stature.bows = 0;
            stature.tall = 0.80 + 0.36 * tall, stature.wide = own(7, 0.86, 1.10);
            grow(0.80 + 0.22 * tall);
            break;
        case Tree::kAncient:
            stature.thick = 1.35;
            stature.leans = 0.03, stature.bows = 2;
            break;
        default:
            stature.thick = own(4, 0.72, 1.22);
            stature.leans = own(5, 0, 0.09), stature.bows = own(6, 0, 3);
            stature.wide = own(7, 0.88, 1.12);
            grow(0.80 + 0.40 * tall);
    }
    for (const Known& one : kKnown) {
        if (std::fabs(x - one.x) >= 4 || std::fabs(y - one.y) >= 4) continue;
        const Stature usual = usual_of(tree);
        stature.thick = one.thick;
        stature.high = usual.high * one.tall, stature.forks = usual.forks * one.tall, stature.top = usual.top * one.tall;
        stature.leans = one.leans, stature.toward = one.toward, stature.bows = 14 * one.leans;
        stature.wide = one.wide, stature.tall = 0.5 + 0.5 * one.tall, stature.spread = usual.spread * one.spread;
        stature.is_twin = one.is_twin, stature.bough = one.bough, stature.bough_to = one.bough_to;
    }
    return stature;
}

void shape_wood(std::vector<Corner>& wood, const Stature& stature, const Tree& tree, const Vector& foot, bool coarse, WoodKind kind) {
    const bool is_plain = kind == WoodKind::kPlain;
    const auto shape = [&](std::vector<Corner>& all, const Stem& stem) {
        for (Corner& corner : all) {
            if (is_ground(corner) || is_aloft(corner)) continue;
            const Vector at = foot + stem.moved(Vector{corner.x, corner.y, corner.z} - foot);
            corner.x = static_cast<float>(at.x), corner.y = static_cast<float>(at.y), corner.z = static_cast<float>(at.z);
        }
    };
    const auto drop = [&](std::vector<Corner>& all, auto&& is_one) {
        size_t kept = 0;
        for (size_t i = 0; i + 3 < all.size(); i += 4) {
            if (is_one(all[i], std::min({all[i].z, all[i + 1].z, all[i + 2].z, all[i + 3].z}) - foot.z)) continue;
            for (size_t k = 0; k < 4; k++) all[kept++] = all[i + k];
        }
        all.resize(kept);
    };
    const Stem stem = stem_of(stature);
    if (stature.is_round) {
        // Of the other wood only the roots are left, which meet it.
        drop(wood, [](const Corner& corner, double up) { return up > 12 && !is_ground(corner); });
        Stem inner = stem;
        inner.thick = stature.thick * 0.86;
        shape(wood, inner);
        Limb trunk;
        trunk.bark = tree.bark;
        trunk.kind = kind;
        trunk.sides = is_plain ? 5 : coarse ? 7 : 12;
        trunk.steps = is_plain ? 1 : 2;
        const double thick = kStock * stature.thick;
        for (const auto& [up, part] : {std::pair{4.0, 1.22}, {10.0, 1.06}, {24.0, 0.94}, {44.0, 0.84}, {70.0, 0.68}, {100.0, 0.46}, {128.0, 0.26}, {150.0, 0.08}}) {
            trunk.bends.push_back({foot + stem.heart(up * stature.top / 154), thick * part, 0.55 + 0.45 * softly(6, 20, up)});
        }
        trunk.around = 20, trunk.along = 10 + 30 * chance(static_cast<int>(foot.x), static_cast<int>(foot.y), 990);
        trunk.moss = 0.25;
        add_limb(trunk, wood);
        if (is_plain) return;
        // Short dead twigs all around it below the living ones
        const int count = coarse ? 7 : 13;
        for (int i = 0; i < count; i++) {
            const auto own = [&](int which) { return chance(static_cast<int>(foot.x) + i * 31, static_cast<int>(foot.y), 991 + which); };
            const double up = 13 + (stature.high - 52 * stature.tall - 8) * (i + own(0)) / count, long_by = 6 + 8 * own(1);
            const Vector way = out_to(137.5 * i + 40 * own(2)), from = foot + stem.heart(up) + way * (thick * 0.7);
            Limb twig;
            twig.bark = BarkSort::kBare;
            twig.sides = 3, twig.steps = 1;
            twig.bends = {{from, 0.95, 0.5}, {from + way * (long_by * 0.55) + Vector{0, 0, -0.6 - 1.4 * own(3)}, 0.60, 0.7}, {from + way * long_by + out_to(137.5 * i + 90) * (3 * own(4) - 1.5) + Vector{0, 0, -0.5 - 2.5 * own(3)}, 0.12, 0.8}};
            twig.around = 60 * own(5);
            add_limb(twig, wood);
        }
        return;
    }
    if (stature.is_twin) {
        std::vector<Corner> other = wood;
        drop(other, [](const Corner& corner, double up) { return up < 3 || is_ground(corner); });
        shape(wood, half_of(stature, 0));
        shape(other, half_of(stature, 1));
        wood.insert(wood.end(), other.begin(), other.end());
        return;
    }
    shape(wood, stem);
    if (stature.bough > 0) {
        const double thick = kStock * stature.thick, from = stature.forks * 0.80 + 2, far = stature.bough;
        const Vector way = out_to(stature.bough_to), aside = out_to(stature.bough_to + 90), at = foot + stem.heart(from);
        Limb bough;
        bough.bark = tree.bark;
        bough.kind = kind;
        bough.sides = is_plain ? 5 : coarse ? 8 : 12;
        bough.moss = 0.5;
        const auto bend = [&](double out, double side, double up, double part) { bough.bends.push_back({at + way * out + aside * side + Vector{0, 0, up}, thick * part, 0.8}); };
        bend(0, 0, -5, 0.60), bend(thick * 0.9, 0, -1, 0.60), bend(far * 0.38, 1.5, 2.5, 0.46), bend(far * 0.60, 3.0, 1.5, 0.38), bend(far * 0.82, 0.5, 6, 0.27), bend(far, -3.0, 15, 0.12);
        add_limb(bough, wood);
        if (is_plain) return;
        for (const auto& [part, side, up] : {std::tuple{0.50, 1.0, 13.0}, {0.70, -1.0, 11.0}, {0.86, 1.0, 9.0}}) {
            Limb arm = bough;
            arm.sides = 6;
            const Vector root = at + way * (far * part) + Vector{0, 0, 3};
            arm.bends = {{root, thick * 0.20, 0.8}, {root + way * 6 + aside * (side * 7) + Vector{0, 0, up * 0.45}, thick * 0.14, 0.8}, {root + way * 9 + aside * (side * 15) + Vector{0, 0, up}, thick * 0.05, 0.9}};
            add_limb(arm, wood);
        }
    }
}

void put_cloud(const std::vector<Corner>& cloud, const Tree& tree, const Vector& middle, double floor, std::vector<Corner>& to) {
    const int high = static_cast<int>(std::lround(middle.z - floor));
    for (Corner corner : cloud) {
        corner.x = static_cast<float>(corner.x - tree.middle + middle.x), corner.y = static_cast<float>(corner.y + middle.y), corner.z = static_cast<float>(corner.z + floor);
        set_high(corner, high);
        to.push_back(corner);
    }
}

void shape_crown(std::vector<Corner>& crown, const Stature& stature, const Tree& tree, const Vector& foot, const PlantSight& sight) {
    const Tree grown = tree_around(tree);
    // The middle of a crown is a whole number for its corners.
    const auto shape = [&](std::vector<Corner>& all, const Stem& stem, double size) {
        const double high = stature.high * stem.top / stature.top;
        const int middle = static_cast<int>(std::lround(high)), before = static_cast<int>(grown.high);
        const Vector heart = foot + stem.heart(std::min(high, stem.top));
        for (Corner& corner : all) {
            const bool wooden = is_wood(corner);
            const double up = static_cast<double>(corner.z) + (wooden ? WoodCorner::kAloft : high_of(corner)) - foot.z - before;
            corner.x = static_cast<float>(heart.x + (corner.x - foot.x) * stature.wide * size);
            corner.y = static_cast<float>(heart.y + (corner.y - foot.y) * stature.wide * size);
            corner.z = static_cast<float>(foot.z + up * stature.tall * size + (wooden ? middle - WoodCorner::kAloft : 0));
            if (!wooden) set_high(corner, middle);
        }
    };
    // turn_plant turns around a place in the north of the room.
    for (Corner& corner : crown) corner.y -= static_cast<float>(foot.y);
    turn_plant(crown, foot.x, stature.turned);
    for (Corner& corner : crown) corner.y += static_cast<float>(foot.y);
    if (stature.is_twin) {
        std::vector<Corner> other = crown;
        shape(crown, half_of(stature, 0), 0.86);
        shape(other, half_of(stature, 1), 0.70);
        crown.insert(crown.end(), other.begin(), other.end());
        return;
    }
    const Stem stem = stem_of(stature);
    shape(crown, stem, 1);
    if (stature.bough > 0) {
        const double from = stature.forks * 0.80 + 2;
        const Vector way = out_to(stature.bough_to), aside = out_to(stature.bough_to + 90), at = foot + stem.heart(from);
        int seed = 31;
        for (const auto& [part, side, up, wide] : {std::tuple{1.04, -3.0, 19.0, 0.42}, {0.80, 13.0, 15.0, 0.30}, {0.72, -14.0, 14.0, 0.28}}) {
            const std::vector<Corner> cloud = grow_cloud(sight.coarse ? with_large_leaves(tree) : tree, seed++, sight, wide * grown.radius, wide * 0.62 * grown.radius);
            put_cloud(cloud, tree, at + way * (stature.bough * part) + aside * side + Vector{0, 0, up}, foot.z, crown);
        }
    }
}

}  // namespace beyond
