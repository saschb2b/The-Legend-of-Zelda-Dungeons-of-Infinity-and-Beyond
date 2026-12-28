#include "view/grove_looks.h"

#include <algorithm>
#include <cmath>

#include "view/crowns.h"
#include "view/leaves.h"
#include "view/wood_stock.h"

namespace beyond {

const GroveLook kGroveLook[kGroveLooks] = {
    // The other trees of the forest, each with a whole crown
    {{{0, 0, 55, 26, 0.85f}}, 11, false, ForestKind::kWillow},
    {{{0, 0, 50, 29, 1.4f}}, 11, false, ForestKind::kAncient},
    {{{0, 0, 51, 21, 1.9f}}, 9, false, ForestKind::kLime},
    {{{0, 0, 62, 25, 1.65f}}, 9, false, ForestKind::kFir},
    {{{0, 0, 50, 24.8f, 1.1f}}, 11, false, ForestKind::kOak},
    // The tree of the game itself, a young one, and whatever is put together of round crowns
    {{{0, 0, 51, 27, 1}}, 11},
    {{{0, 0, 33, 19, 1.05f}}, 6},
    {{{-1, 0, 38, 17, 1.25f}, {3, 1, 61, 13, 1.25f}}, 6},
    {{{-7, 0, 50, 27, 1}, {6, -4, 67, 19, 1}, {21, 5, 38, 17, 1}}, 11},
    {{{-6, 0, 42, 19, 1}, {8, 0, 60, 20, 1.1f}, {16, 0, 79, 13, 1.15f}}, 8},
    {{{0, 0, 42, 27, 0.9f}, {3, -2, 69, 21, 1.05f}}, 10},
    {{{-15, 3, 9, 14, 0.9f}, {9, 0, 11, 17, 0.9f}}, 0},
    // Groups
    {{{-39, 4, 47, 27, 1}, {1, -4, 59, 31, 1.1f}, {41, 2, 45, 26, 1}}, 11, true},
    {{{-21, 0, 54, 30, 1.1f}, {25, 4, 43, 24, 1}, {51, 8, 29, 16, 1}}, 10, true},
    {{{-15, 0, 51, 23, 1.1f}, {-11, -2, 83, 19, 1.2f}, {21, 2, 46, 26, 1}}, 10, true},
    {{{-13, 3, 68, 24, 1}, {14, 1, 74, 24, 1}, {0, -3, 95, 23, 1.15f}}, 11, true},
    {{{0, 0, 50, 31, 1.05f}}, 11, true},
    {{{-62, 6, 25, 20, 0.9f}, {-28, 0, 34, 25, 0.9f}, {9, 4, 27, 23, 0.9f}, {41, 0, 36, 26, 0.9f}, {68, 6, 22, 18, 0.9f}}, 0, true},
    {{{-23, 0, 49, 27, 1}, {23, 0, 53, 28, 1}, {0, -6, 73, 26, 1.05f}}, 13, true},
    {{{-27, 0, 47, 19, 1.65f}, {-2, 2, 62, 23, 1.65f}, {23, 0, 42, 17, 1.65f}}, 7, true, ForestKind::kFir},
};

LookNumber look_of(ForestKind kind) {
    constexpr LookNumber kLooks[kForestKinds] = {kOwnTree, kOakTree, kLimeTree, kWillowTree, kFirTree, kOldestTree};
    return kLooks[static_cast<int>(kind)];
}

double tone_of(ForestKind kind) {
    constexpr double kTones[kForestKinds] = {0, 0.22, 0.34, -0.05, -0.62, 0.05};
    return kTones[static_cast<int>(kind)];
}

int GroveLook::count() const {
    return static_cast<int>(std::count_if(std::begin(lobes), std::end(lobes), [](const Lobe& lobe) { return lobe.radius > 0; }));
}

double GroveLook::wide() const {
    constexpr double kLeaves = 1.10;  // their tips reach over the outline
    double most = stem;
    for (const Lobe& lobe : lobes) most = std::max(most, std::fabs(static_cast<double>(lobe.across)) + static_cast<double>(lobe.radius) * kLeaves);
    return most;
}

double GroveLook::high() const {
    constexpr double kTop = 0.95;  // of a crown over its widest place, measured by its radius
    double most = 0;
    for (const Lobe& lobe : lobes) most = std::max(most, static_cast<double>(lobe.up + lobe.radius * lobe.stretch) * 1.0 * (lobe.radius > 0) - static_cast<double>(lobe.radius) * (1 - kTop));
    return most;
}

std::vector<GroveLook::Stem> GroveLook::stems() const {
    constexpr double kThin = 0.36, kApart = 9, kHighest = 64;
    constexpr float kOnGround = 1.35f;
    std::vector<Stem> all;
    if (stem <= 0) return all;
    const double wide_one = static_cast<double>(stem);
    if (far) {
        // Every crown that hangs over the ground is a tree by itself.
        for (const Lobe& lobe : lobes) {
            const double up = static_cast<double>(lobe.up);
            if (up < kHighest && lobe.up > lobe.radius * kOnGround) all.push_back({wide_one * static_cast<double>(lobe.radius) / 27, up, static_cast<double>(lobe.across)});
        }
        return all;
    }
    const auto away = [](const Lobe& lobe) { return std::fabs(lobe.across) + lobe.up; };
    const Lobe* lowest = lobes;
    for (int i = 1; i < count(); i++) {
        if (away(lobes[i]) < away(*lowest)) lowest = &lobes[i];
    }
    for (int i = 0; i < count(); i++) {
        const double across = static_cast<double>(lobes[i].across);
        if (&lobes[i] != lowest && std::fabs(across - static_cast<double>(lowest->across)) > kApart) all.push_back({wide_one * kThin, static_cast<double>(lobes[i].up), across, true});
    }
    all.push_back({wide_one, static_cast<double>(lowest->up), static_cast<double>(lowest->across)});
    return all;
}

Tree lobe_tree(LobeKind kind) {
    Tree tree = is_whole(kind) ? forest_tree(static_cast<ForestKind>(static_cast<int>(kind) - static_cast<int>(LobeKind::kWhole) + 1)) : large_tree();
    tree.middle = tree.high = tree.stands = 0;
    if (kind == LobeKind::kLarge || is_whole(kind)) return tree;
    const bool small = kind == LobeKind::kSmall;
    const double size = small ? 18 / tree.radius : 1;
    tree.radius *= size;
    tree.rise *= size;
    tree.bulge = small ? 8.6 : 13;
    tree.leaf = small ? 6.2 : 11;
    const int boughs[Tree::kRings] = {5, small ? 2 : 3, 1};
    std::copy(std::begin(boughs), std::end(boughs), tree.boughs);
    return tree;
}

std::vector<Corner> grow_lobe(LobeKind kind, int variant, const PlantSight& sight) {
    if (is_whole(kind)) {
        Tree tree = lobe_tree(kind);
        tree.trunk = 0;  // It has another one here (grow_stem).
        return grow_tree(tree, variant, sight).crown;
    }
    return grow_crown(lobe_tree(kind), 1000 + variant * 7919 + static_cast<int>(kind) * 131, {0, sight.sine, sight.cosine});
}

bool prepare_stem(const PlantSight& sight, StemKind kind) { return WoodStock::all().grow(0, sight, kind == StemKind::kBough); }

std::vector<Corner> grow_stem(const PlantSight& sight, StemKind kind) {
    std::vector<Corner> stem = kind == StemKind::kPlain ? WoodStock::all().plain(0, sight) : WoodStock::all().wood(0, sight, kind == StemKind::kBough);
    for (Corner& corner : stem) {
        corner.x -= static_cast<float>(large_tree().middle);
        corner.y += static_cast<float>(large_tree().stands);
    }
    return stem;
}

// --- Their outlines --------------------------------------------------------------------------------------------------

void Silhouette::add(const SightPlace (&corners)[4]) {
    Span wide;
    double low = 1e6, high = -1e6;
    for (const SightPlace& corner : corners) {
        wide.left = std::min(wide.left, static_cast<float>(corner.across));
        wide.right = std::max(wide.right, static_cast<float>(corner.across));
        low = std::min(low, corner.above);
        high = std::max(high, corner.above);
    }
    const int last = static_cast<int>(rows_.size()) - 1, first_row = std::clamp(static_cast<int>(std::floor(low)) + kBelow, 0, last), last_row = std::clamp(static_cast<int>(std::floor(high)) + kBelow, 0, last);
    for (int row = first_row; row <= last_row; row++) {
        Span& there = rows_[static_cast<size_t>(row)];
        there.left = std::min(there.left, wide.left);
        there.right = std::max(there.right, wide.right);
    }
}

void Silhouette::add(const std::vector<Corner>& corners, const Matrix& place) {
    const auto& at = place.at;
    for (size_t i = 0; i + 4 <= corners.size(); i += 4) {
        SightPlace quad[4];
        for (size_t j = 0; j < 4; j++) {
            const Corner& corner = corners[i + j];
            quad[j] = {static_cast<double>(at[0] * corner.x + at[4] * corner.y + at[8] * corner.z + at[12]), -static_cast<double>(at[1] * corner.x + at[5] * corner.y + at[9] * corner.z + at[13])};
        }
        add(quad);
    }
}

Silhouette::Span Silhouette::between(double low, double high) const {
    Span all;
    for (size_t row = 0; row < rows_.size(); row++) {
        const double above = static_cast<double>(row) - kBelow;
        if (above + 1 <= low || above >= high) continue;
        all.left = std::min(all.left, rows_[row].left);
        all.right = std::max(all.right, rows_[row].right);
    }
    return all;
}

double Silhouette::bottom() const {
    size_t row = 0;
    while (row + 1 < rows_.size() && rows_[row].left > rows_[row].right) row++;
    return static_cast<double>(row) - kBelow;
}

double Silhouette::top() const {
    size_t row = rows_.size();
    while (row > 1 && rows_[row - 1].left > rows_[row - 1].right) row--;
    return static_cast<double>(row) - kBelow;
}

double nearness_of(const GroveLook& look, const PlantSight& sight, double across, double above) {
    constexpr double kFlat = 0.9;  // a crown is not quite as deep as wide
    double nearest = above * sight.cosine / sight.sine;  // upright over the foot
    for (const Lobe& lobe : look.lobes) {
        if (lobe.radius <= 0) continue;
        const double radius = static_cast<double>(lobe.radius) * 1.08, tall = radius * (1 + (static_cast<double>(lobe.stretch) - 1) * sight.sine);
        const SightPlace middle = seen_from(sight, {static_cast<double>(lobe.across), static_cast<double>(lobe.toward), static_cast<double>(lobe.up)});
        const double out = std::hypot((across - middle.across) / radius, (above - middle.above) / tall);
        if (out < 1) nearest = std::max(nearest, middle.near + kFlat * radius * std::sqrt(1 - out * out));
    }
    return nearest;
}

double light_at(double part) { return 0.16 + 0.96 * softly(0.22, 0.95, part); }

double light_in(const GroveLook& look, int lobe, const Vector& at) {
    double open = light_at(at.z / look.high());
    for (int i = 0; i < look.count(); i++) {
        const Lobe& other = look.lobes[i];
        if (i == lobe || other.up < look.lobes[lobe].up + 4) continue;
        const double radius = static_cast<double>(other.radius);
        const Vector way = at - Vector{static_cast<double>(other.across), static_cast<double>(other.toward), static_cast<double>(other.up) - 0.34 * radius};
        open *= 1 - 0.62 * (1 - softly(0.55, 1.25, length(way) / radius));
    }
    return open;
}

void darken(Corner& corner, double light) {
    const double now = static_cast<double>(corner.colour >> 16 & 0xff) * std::clamp(light, 0.0, 1.0);
    corner.colour = (corner.colour & 0xff00ffffu) | static_cast<uint32_t>(std::lround(now)) << 16;
}

}  // namespace beyond
