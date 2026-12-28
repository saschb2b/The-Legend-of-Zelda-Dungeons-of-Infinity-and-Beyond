#include "view/forest_trees.h"

#include <cmath>

#include "view/chance.h"
#include "view/wood_plans.h"

namespace beyond {

namespace {

// The game's tree, but for what grows on it
constexpr Tree tree_of(Tree::Kind kind, PlantColours colours, LeafForm form, double leaf, double high, double radius, double rise, PlantPicture crown, PlantPicture foot, BarkSort bark, double soft = 1) {
    Tree tree;
    tree.left = 93;
    tree.top = 76;
    tree.middle = 32;
    tree.high = high;
    tree.leaf = leaf;
    tree.soft = soft;
    tree.colours = colours;
    tree.radius = radius;
    tree.rise = rise;
    tree.boughs[0] = 7;
    tree.trunk = 11;
    tree.stands = 17;
    tree.roots = 6;
    tree.picture = crown;
    tree.foot = foot;
    tree.kind = kind;
    tree.form = form;
    tree.bark = bark;
    return tree;
}

constexpr Tree kOthers[] = {
    tree_of(Tree::kOak, kOakColours, LeafForm::kRound, 6.7, 50, 24.2, 17, kOakCrown, kForestTrunk, BarkSort::kDeep),
    tree_of(Tree::kLime, kLimeColours, LeafForm::kPointed, 4.4, 51, 21, 40, kLimeCrown, kSmoothTrunk, BarkSort::kSmooth),
    tree_of(Tree::kWillow, kWillowColours, LeafForm::kStrand, 5.6, 55, 26, 17, kWillowCrown, kForestTrunk, BarkSort::kRidged),
    tree_of(Tree::kFir, kFirColours, LeafForm::kNeedles, 6.8, 62, 25, 40, kFirCrown, kScalyTrunk, BarkSort::kScaly, 0.5),
    tree_of(Tree::kAncient, kAncientColours, LeafForm::kRound, 5.4, 50, 28.2, 17, kAncientCrown, kBareTrunk, BarkSort::kBare),
};

// The trees of the first two rooms, but for those of the game's own kind. Oaks and limes stand in groups on both sides of the way, and firs only at the edges, where the
// upper end of the wood would be a row of balls without them. A willow grows beside each of the two large puddles. In the middle of the northern room stands the oldest
// tree: far from the wall, for nothing here may show the way.
struct Known {
    int x, y;  // the middle of its trunk
    ForestKind kind;
};
constexpr Known kKnown[] = {
    {888, 887, ForestKind::kAncient},
    {904, 1007, ForestKind::kWillow}, {880, 1295, ForestKind::kWillow},
    {904, 719, ForestKind::kOak}, {792, 839, ForestKind::kOak}, {792, 919, ForestKind::kOak}, {808, 967, ForestKind::kOak}, {784, 1055, ForestKind::kOak},
    {768, 1103, ForestKind::kOak}, {984, 1167, ForestKind::kOak}, {1000, 1207, ForestKind::kOak}, {1016, 1255, ForestKind::kOak},
    {784, 1375, ForestKind::kOak}, {832, 1375, ForestKind::kOak}, {784, 1471, ForestKind::kOak}, {808, 1519, ForestKind::kOak},
    {792, 679, ForestKind::kLime}, {816, 719, ForestKind::kLime}, {1000, 759, ForestKind::kLime}, {968, 799, ForestKind::kLime},
    {1000, 943, ForestKind::kLime}, {1008, 991, ForestKind::kLime}, {776, 1247, ForestKind::kLime}, {824, 1247, ForestKind::kLime},
    {784, 1295, ForestKind::kLime}, {1000, 1391, ForestKind::kLime}, {992, 1439, ForestKind::kLime}, {1016, 1487, ForestKind::kLime},
    {1024, 671, ForestKind::kFir}, {1016, 711, ForestKind::kFir}, {768, 719, ForestKind::kFir}, {1008, 847, ForestKind::kFir}, {1032, 895, ForestKind::kFir}, {760, 967, ForestKind::kFir},
    {1008, 1039, ForestKind::kFir}, {1016, 1127, ForestKind::kFir}, {1032, 1167, ForestKind::kFir}, {752, 1199, ForestKind::kFir}, {760, 1423, ForestKind::kFir},
    {1040, 1439, ForestKind::kFir}, {760, 1519, ForestKind::kFir},
};
constexpr Rectangle kRooms{700, 512, 1100, 1600};

}  // namespace

const Tree& forest_tree(ForestKind kind) { return kind == ForestKind::kRound ? large_tree() : kOthers[static_cast<int>(kind) - 1]; }

bool is_of_forest(const Tree& tree) { return tree.trunk > 0 && tree.left == large_tree().left && tree.top == large_tree().top; }

bool suits(const Tree& tree, int trunk) {
    constexpr int kFirst = 0, kBroad = 1, kOnRoots = 3, kWinding = 4, kWithBurl = 5;
    switch (tree.kind) {
        case Tree::kOak: return trunk == kBroad || trunk == kWithBurl;
        case Tree::kLime: return trunk == kFirst || trunk == kWinding;
        case Tree::kWillow: return trunk == kOnRoots;                       // beside water, which takes the ground away
        case Tree::kFir: return trunk == kFirst || trunk == kOnRoots;
        case Tree::kAncient: return trunk == kWinding;                      // and that has ivy
        default: return true;
    }
}

bool can_stand_on(const Tree& tree, int trunk) {
    constexpr double kLeans = 0.1;
    return (tree.kind != Tree::kOak && tree.kind != Tree::kWillow && tree.kind != Tree::kAncient) || std::fabs(kTreePlans[trunk].leans) < kLeans;
}

int trunk_on_picture(const Tree& tree, int number) {
    if (kPlantCells[tree.foot].variants == kTreeVariants) return number;
    int found = 0;
    for (int trunk = 0; trunk < kTreeVariants; trunk++) {
        if (suits(tree, trunk) && found++ == number) return trunk;
    }
    return number;
}

int picture_of_trunk(const Tree& tree, int trunk) {
    const int all = kPlantCells[tree.foot].variants;
    for (int number = 0; number < all; number++) {
        if (trunk_on_picture(tree, number) == trunk) return number;
    }
    return trunk % all;
}

ForestKind forest_kind_at(double x, double y) {
    for (const Known& one : kKnown) {
        if (std::fabs(x - one.x) < 4 && std::fabs(y - one.y) < 4) return one.kind;
    }
    if (x > kRooms.left && x < kRooms.right && y > kRooms.top && y < kRooms.bottom) return ForestKind::kRound;
    // Wherever else one looks there are groups as well.
    constexpr double kGroup = 88;
    const int column = static_cast<int>(std::floor(x / kGroup + 0.3 * std::sin(y * 0.021))), row = static_cast<int>(std::floor(y / kGroup + 0.3 * std::sin(x * 0.017)));
    const double which = chance(column, row, 147), stray = chance(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)), 148);
    if (stray < 0.15) return ForestKind::kRound;
    return which < 0.34 ? ForestKind::kRound : which < 0.58 ? ForestKind::kOak : which < 0.80 ? ForestKind::kLime : ForestKind::kFir;
}

}  // namespace beyond
