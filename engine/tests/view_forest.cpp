// The kinds of trees in the forest (view/forest_trees.h): where each of them stands, that none is more in the way than the game's own tree, and that all of them belong
// together. Without a window.
#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/fallen_bough.h"
#include "view/flora.h"
#include "view/forest_trees.h"
#include "view/grove_looks.h"
#include "view/height_map.h"
#include "view/kept_floor.h"
#include "view/prop_builder.h"
#include "view/room_cells.h"
#include "view/sheet.h"
#include "view/stature.h"
#include "view/wood.h"
#include "view/wood_stock.h"
#include "view/woods.h"
#include "view/young_wood.h"

using namespace beyond;

namespace {

constexpr double kCosine = 0.829, kSine = 0.559, kWall = 584;

// The middle of every trunk in both rooms
std::vector<Props::Trunk> all_trunks() {
    std::vector<uint32_t> maps[RoomTiles::kMaps];
    RoomTiles tiles;
    for (int map = 0; map < RoomTiles::kMaps; map++) {
        maps[map] = KeptFloor::tiles(map);
        if (!maps[map].empty()) tiles.maps[map] = {maps[map].data(), KeptFloor::kColumns, KeptFloor::kRows};
    }
    tiles.columns = KeptFloor::kColumns;
    tiles.rows = KeptFloor::kRows;
    tiles.x = KeptFloor::kLeft;
    tiles.y = KeptFloor::kTop;
    const RoomCells cells = read_cells(Sheet(), tiles);
    Props props;
    props.width = tiles.columns;
    props.height = tiles.rows;
    props.x = tiles.x;
    props.y = tiles.y;
    props.cells = cells.props;
    return PropBuilder::find_trunks(props);
}

// Grow each one by itself so the next tree cannot fill in for it.
void test_roots() {
    int empty = 0, places = 0, over = 0;
    for (const Props::Trunk& trunk : all_trunks()) {
        for (bool fine : {false, true}) {
            Props props;
            props.width = 8;
            props.height = 10;
            props.x = trunk.x - 32;
            props.y = trunk.y - 63;
            props.cells.resize(static_cast<size_t>(props.width * props.height * Props::kPlanes));
            props.trunks.push_back(trunk);
            PropBuilder builder(props, {true, fine});
            AllAround::set(true);
            build_young_wood(builder, props, fine);
            builder.finish();
            AllAround::set(false);
            if (forest_kind_at(trunk.x, trunk.y) == ForestKind::kAncient) {
                check(props.corners.empty(), "the oldest tree keeps its own roots");
                continue;
            }
            const auto wood = props.between(Props::kOnUpper, -1e6, 1e6, Props::kWood);
            for (double across = -24; across <= 24; across++) {
                places++;
                bool near = false;
                for (const Corner& corner : props.corners) {
                    if (corner.z >= 4 && std::hypot(corner.x - trunk.x - across, corner.y - trunk.y + 55) <= 8) near = true;
                }
                if (!near) empty++;
            }
            over += wood.count > (fine ? 70u : 32u);
        }
    }
    check(places > 5000, "trees of both forest rooms");
    check_same(empty, 0, "a root or shoot close to every rear stop");
    check_same(over, 0, "at most 70 faces of wood per tree, 32 in Low");
}

void test_places() {
    const std::vector<Props::Trunk> trunks = all_trunks();
    int count[kForestKinds] = {}, alone = 0, by_wall = 0, looks = 0, strange = 0;
    double between_willows = 1e6, oldest = 0;
    std::vector<const Props::Trunk*> willows;
    const auto kind_of = [](const Props::Trunk& trunk) { return forest_kind_at(trunk.x, trunk.y); };
    for (const Props::Trunk& trunk : trunks) {
        const ForestKind kind = kind_of(trunk);
        count[static_cast<int>(kind)]++;
        strange += !suits(forest_tree(kind), trunk.wood);
        if (kind == ForestKind::kAncient) oldest = trunk.y;
        if (kind == ForestKind::kWillow) willows.push_back(&trunk);
        // What hangs over the hedge and the wall behind it stays as it was.
        if (trunk.y < kWall + 100 && trunk.x < 990 && trunk.x > 860 && kind != ForestKind::kRound) by_wall++;
        if (kind == ForestKind::kOak || kind == ForestKind::kLime) {
            const bool has_like = std::any_of(trunks.begin(), trunks.end(), [&](const Props::Trunk& at) { return &at != &trunk && kind_of(at) == kind && std::hypot(at.x - trunk.x, at.y - trunk.y) < 90; });
            alone += !has_like;
        }
    }
    for (const Props::Trunk* const one : willows) {
        for (const Props::Trunk* const other : willows) {
            if (one != other) between_willows = std::min(between_willows, std::hypot(one->x - other->x, one->y - other->y));
        }
    }
    for (const GroveTree& tree : Woods::of_rooms(trunks)) {
        // What stands beyond an edge of the rooms is the twin of the one on this side of it.
        const double sides[] = {tree.x, 2 * KeptFloor::kLeft - tree.x, 2 * KeptFloor::kRight - tree.x};
        looks += std::any_of(std::begin(sides), std::end(sides), [&](double x) { return kGroveLook[tree.look].tree == forest_kind_at(x, tree.y - tree.stands); });
    }
    const int all = static_cast<int>(trunks.size());
    check(all > 60, "both rooms have their trees");
    check(count[0] * 100 >= all * 36 && count[0] * 100 <= all * 50, "about two in five are the game's own: " + std::to_string(count[0]) + " of " + std::to_string(all));
    check(count[static_cast<int>(ForestKind::kWillow)] >= 1 && count[static_cast<int>(ForestKind::kWillow)] <= 4 && between_willows > 200, "a willow stands by itself");
    check_same(count[static_cast<int>(ForestKind::kAncient)], 1, "there is one very old tree");
    check(oldest > kWall + 250, "far from the wall, where it is no hint");
    check_same(by_wall, 0, "before the wall all trees are the game's own");
    check(strange * 4 <= all, "most of them stand on a trunk that suits their kind: " + std::to_string(strange) + " do not");
    check(alone <= 2, "oaks and limes stand in groups: " + std::to_string(alone) + " alone");
    check_same(looks, static_cast<int>(Woods::of_rooms(trunks).size()), "the title paints the same kinds");
}

// Where its leaves and boughs are in the picture, from the middle of its trunk and over its foot
struct Outline {
    double left = 0, right = 0, low = 1e6, high = -1e6;
    size_t quads = 0;
};
Outline outline_of(const Tree& tree, int variant) {
    Outline all;
    const Plant plant = grow_tree(tree, variant);
    for (const Corner& corner : plant.crown) {
        const double across = static_cast<double>(corner.x) - tree.middle, up = static_cast<double>(corner.z) * kSine - static_cast<double>(corner.y) * kCosine + high_of(corner);
        all.left = std::min(all.left, across);
        all.right = std::max(all.right, across);
        all.low = std::min(all.low, up);
        all.high = std::max(all.high, up);
    }
    all.quads = plant.crown.size() / 4;
    return all;
}

void test_outlines() {
    const Outline own = outline_of(forest_tree(ForestKind::kRound), 0);
    double quads = 0;
    // About so many of them there are.
    constexpr double kShare[kForestKinds] = {0.42, 0.18, 0.19, 0.03, 0.17, 0.01};
    for (int kind = 0; kind < kForestKinds; kind++) {
        const Tree& tree = forest_tree(static_cast<ForestKind>(kind));
        const std::string name = " of kind " + std::to_string(kind);
        check(tree.left == large_tree().left && tree.top == large_tree().top && tree.stands == large_tree().stands && tree.middle == large_tree().middle, "the foot" + name + " is that of the game's tree");
        for (int variant = 0; variant < variants_of(tree); variant++) {
            const Outline one = outline_of(tree, variant);
            if (variant == 0) quads += kShare[kind] * static_cast<double>(one.quads);
            check(one.left > own.left - 2.5 && one.right < own.right + 2.5, "the crown" + name + " is as wide at most: " + std::to_string(one.left) + " to " + std::to_string(one.right));
            check(one.low > own.low - (kind == static_cast<int>(ForestKind::kFir) ? 9 : 7), "and does not hang down much further: " + std::to_string(one.low) + " beside " + std::to_string(own.low));
            check(one.high < own.high + 8, "nor is it much higher: " + std::to_string(one.high) + " beside " + std::to_string(own.high));
        }
    }
    check(quads < 1.35 * static_cast<double>(own.quads), "all of them together take little more than today: " + std::to_string(quads) + " beside " + std::to_string(own.quads));
}

struct Hue {
    double turn, light;
};
Hue hue_of(const float (&colour)[3]) {
    const double red = static_cast<double>(colour[0]), green = static_cast<double>(colour[1]), blue = static_cast<double>(colour[2]), least = std::min({red, green, blue});
    return {60 * (2 + (blue - red) / (green - least)), 0.30 * red + 0.59 * green + 0.11 * blue};
}

// A wood reads as one dark mass. So the greens of its trees are close to each other, and none is as light as the grass.
void test_tones() {
    int own_rows = 0;
    for (const Flora::Tint& tint : flora_of(0).tints) {
        if (tint.width <= 0) continue;
        own_rows++;
        const Hue one = hue_of(tint.shades[1]), round = hue_of(kPlantPalette[kTreeColours * kColoursOfPlant + 1]);
        const std::string name = "row " + std::to_string(static_cast<int>(tint.colours));
        check(std::fabs(one.turn - round.turn) < 25, name + " is of the same green: " + std::to_string(one.turn) + " beside " + std::to_string(round.turn));
        check(one.light < round.light * 1.25, name + " is not much lighter: " + std::to_string(one.light) + " beside " + std::to_string(round.light));
    }
    check_same(own_rows, kForestKinds - 1, "each kind has its own green");
    // Wood keeps its bark, wherever it is.
    std::vector<Corner> wood = grow_tree(forest_tree(ForestKind::kFir), 0).foot;
    const auto sort_of = [](const Corner& corner) { return static_cast<int>(corner.colour >> 27) - kBarkColours; };
    check(std::all_of(wood.begin(), wood.end(), [&](const Corner& corner) { return !is_wood(corner) || sort_of(corner) == static_cast<int>(BarkSort::kScaly); }), "the trunk of a fir has scales");
    const std::vector<Corner> crown = grow_tree(forest_tree(ForestKind::kAncient), 0).crown;
    check(std::any_of(crown.begin(), crown.end(), [](const Corner& corner) { return is_aloft(corner) && high_of(corner) == WoodCorner::kAloft; }), "the oldest tree has bare boughs");
}

// What they are like for an eye behind Link: no two beside each other are alike, and all stand on the feet that they always had.
void test_statures() {
    constexpr double kToday = 113, kBeside = 60, kAboveHim = 26;  // how tall the game's tree is there with its crown, and how high he reaches
    const std::vector<Props::Trunk> trunks = all_trunks();
    std::vector<double> talls;
    std::vector<Stature> all;
    double thinnest = 1e6, thickest = 0, lowest = 1e6, highest = 0, moved = 0, furthest = 0;
    PlantSight sight;
    sight.around = sight.coarse = true;
    for (const Props::Trunk& trunk : trunks) {
        const Tree& tree = forest_tree(forest_kind_at(trunk.x, trunk.y));
        const Stature stature = stature_at(tree, trunk.x, trunk.y);
        const double tall = (stature.high + tree_around(tree).rise * stature.tall) / kToday;
        all.push_back(stature);
        talls.push_back(tall);
        thinnest = std::min(thinnest, stature.thick), thickest = std::max(thickest, stature.thick);
        lowest = std::min(lowest, tall), highest = std::max(highest, tall);
        const Vector foot{0, 0, 0};
        std::vector<Corner> wood = WoodStock::all().wood(trunk.wood, sight);
        for (Corner& corner : wood) corner.x -= static_cast<float>(tree.middle), corner.y += static_cast<float>(tree.stands);
        const std::vector<Corner> before = wood;
        shape_wood(wood, stature, tree, foot, true);
        for (size_t i = 0; i < std::min(before.size(), wood.size()) && !stature.is_round; i++) {
            if (before[i].z < 3) moved = std::max(moved, static_cast<double>(std::fabs(wood[i].x - before[i].x) + std::fabs(wood[i].y - before[i].y)));
        }
        for (const Corner& corner : wood) {
            if (corner.z > 8 && static_cast<double>(corner.z) < kAboveHim) furthest = std::max(furthest, static_cast<double>(std::hypot(corner.x, corner.y)));
        }
    }
    int alike = 0;
    for (size_t i = 0; i < trunks.size(); i++) {
        for (size_t k = i + 1; k < trunks.size(); k++) {
            if (std::hypot(trunks[i].x - trunks[k].x, trunks[i].y - trunks[k].y) > kBeside || forest_kind_at(trunks[i].x, trunks[i].y) != forest_kind_at(trunks[k].x, trunks[k].y)) continue;
            alike += std::fabs(all[i].thick - all[k].thick) < 0.08 && std::fabs(talls[i] - talls[k]) < 0.08 && all[i].is_twin == all[k].is_twin;
        }
    }
    check(thinnest >= 0.55 && thinnest < 0.65 && thickest <= 1.40 && thickest > 1.25, "slim and stout trunks: " + std::to_string(thinnest) + " to " + std::to_string(thickest));
    check(lowest >= 0.72 && lowest < 0.85 && highest <= 1.34 && highest > 1.2, "low and tall trees: " + std::to_string(lowest) + " to " + std::to_string(highest));
    check_same(alike, 0, "no two of a kind beside each other are alike");
    check(moved < 0.01, "their roots lie where they always did: " + std::to_string(moved));
    check(furthest < 20, "and nothing reaches out beside them where he walks: " + std::to_string(furthest));
}

// Keep the trunk and crown out of this height map. Only what fell can explain the stop behind the tree.
void test_fallen_bough(bool around, bool fine) {
    AllAround::set(around);
    const bool leaves = around || fine;
    Props props;
    props.width = 8;
    props.height = 10;
    props.cells.resize(static_cast<size_t>(props.width * props.height * Props::kPlanes));
    PropBuilder builder(props, {leaves, fine});
    Props::Trunk trunk;
    trunk.x = 32;
    trunk.y = 63;
    add_fallen_bough(builder, trunk, leaves);
    builder.finish();
    AllAround::set(false);

    if (around) check(props.wholes.empty(), "the low bough stays visible when the camera looks past the player");
    HeightMap high({0, 0, 64, 80}, 0);
    const Props::Range range = props.between(Props::kOnUpper, -1e6, 1e6, leaves ? Props::kWood : Props::kBodies);
    if (range.count) high.add(props.corners.data() + 4 * static_cast<size_t>(range.first), range.count, leaves ? HeightMap::kPlants : HeightMap::kBodies);
    // His tree takes up 48 by 64 pixels. Look six pixels into that ground from every point along the edge.
    int gaps = 0;
    for (int y = 8; y <= 72; y++) {
        for (int x = 8; x <= 56; x++) {
            if (x != 8 && x != 56 && y != 8 && y != 72) continue;
            bool found = false;
            for (double v = std::max(y - 6, 8) + 0.5; v < std::min(y + 6, 72) && !found; v++) {
                for (double u = std::max(x - 6, 8) + 0.5; u < std::min(x + 6, 56); u++) {
                    if (std::hypot(u - x, v - y) <= 6 && high.at(u, v) >= 4) found = true;
                }
            }
            if (!found) gaps++;
        }
    }
    check_same(gaps, 0, std::string("oldest tree, no bare ground at the stop ") + (around ? "from behind" : "from above") + (fine ? ", fine" : ", coarse"));
}

}  // namespace

int main() {
    test_places();
    test_roots();
    test_outlines();
    test_tones();
    test_statures();
    for (bool around : {false, true}) {
        for (bool fine : {false, true}) test_fallen_bough(around, fine);
    }
    return result();
}
