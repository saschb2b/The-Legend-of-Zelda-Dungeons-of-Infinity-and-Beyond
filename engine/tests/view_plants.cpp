// What grows in the HD-2D view, made of single leaves (view/plants.h).
#include <algorithm>
#include <cmath>
#include <set>

#include "system_checks.h"
#include "view/plants.h"

using namespace beyond;

namespace {

// Takes a corner apart in the same way as the shader (kPlantCorner).
struct Unpacked {
    double across, along, own, high, flex, beside, sway, light;
    int bough, shape, colours;
};
Unpacked unpack(const Corner& corner) {
    const auto take = [](double& from, int most) {
        const double rest = std::floor(from / most), part = from - rest * most;
        from = rest;
        return part;
    };
    Unpacked found{};
    double numbers = corner.u;
    found.across = take(numbers, 8) / 3 - 1;
    found.along = take(numbers, 16) / 15;
    found.own = take(numbers, 64) / 63;
    found.high = numbers;
    numbers = corner.v;
    found.flex = take(numbers, 32) / 31;
    found.bough = static_cast<int>(take(numbers, 64));
    found.beside = take(numbers, 8) / 3 - 1;
    found.sway = numbers / 15;
    found.light = (corner.colour >> 16 & 0xff) / 255.0;
    found.shape = corner.colour >> 24 & 7;
    found.colours = static_cast<int>(corner.colour >> 27);
    return found;
}
bool is_near(double a, double b, double far) { return std::fabs(a - b) <= far; }

void test_packing() {
    PlantCorner corner;
    corner.high = 53;
    corner.shape = PlantShape::kHollow;
    corner.colours = kBarkColours;
    corner.across = -1.0 / 3;
    corner.along = 0.4;
    corner.own = 0.7;
    corner.flex = 0.62;
    corner.bough = 41;
    corner.beside = 0.66;
    corner.sway = 0.8;
    corner.light = 0.3;
    corner.turned_x = -0.5;
    corner.turned_y = 0.25;
    const Corner packed = corner.packed();
    const Unpacked found = unpack(packed);
    check(found.high == 53 && found.bough == 41 && found.shape == static_cast<int>(PlantShape::kHollow) && found.colours == kBarkColours,
          "whole numbers come out as they went in");
    check(is_near(found.across, corner.across, 0.01) && is_near(found.along, 0.4, 0.04) && is_near(found.own, 0.7, 0.01) && is_near(found.flex, 0.62, 0.02) &&
              is_near(found.beside, 0.66, 0.01) && is_near(found.sway, 0.8, 0.04) && is_near(found.light, 0.3, 0.01),
          "and the others almost");
    check(is_near(((packed.colour & 0xff) - 128.0) / 127, -0.5, 0.01) && is_near(((packed.colour >> 8 & 0xff) - 128.0) / 127, 0.25, 0.01), "so does the way it faces");
    check(bough_of(packed) == 41, "a bough is known by its number");
    check(packed.u < 1 << 24 && packed.v < 1 << 24, "a float holds them exactly");
}

void test_trees() {
    const Tree* const tree = find_tree(93, 76);
    check(tree && !find_tree(1, 1), "the forest's tree is known");
    if (!tree) return;
    std::set<size_t> sizes;
    bool stands = true, inside = true, still = true, sways = true;
    for (int variant = 0; variant < kTreeVariants; variant++) {
        double left = 100, right = 0, low = 100, tall = 0;
        const Plant plant = grow_tree(*tree, variant), again = grow_tree(*tree, variant);
        check(!plant.foot.empty() && plant.foot.size() % 4 == 0 && plant.crown.size() % 4 == 0, "a tree has roots, and is made of quads");
        check(plant.crown.size() == again.crown.size() && plant.crown[7].x == again.crown[7].x && plant.crown[7].v == again.crown[7].v, "it is the same every time");
        check(plant.crown.size() < 4 * 640, "and not of too many");
        sizes.insert(plant.crown.size());
        for (const Corner& corner : plant.foot) {
            stands = stands && corner.z >= -0.01f && corner.y <= 1;
            still = still && unpack(corner).sway == 0;
        }
        for (const Corner& corner : plant.crown) {
            sways = sways && unpack(corner).sway > 0;
            if (unpack(corner).shape != static_cast<int>(PlantShape::kLeaf)) continue;
            // Where the picture shows it: up by its card and its place in the crown
            const double up = unpack(corner).high + corner.z * 0.559 - corner.y * 0.829;
            left = std::min(left, static_cast<double>(corner.x));
            right = std::max(right, static_cast<double>(corner.x));
            low = std::min(low, up);
            tall = std::max(tall, up);
        }
        inside = inside && left > -7 && left < 6 && right > 2 * tree->middle - 6 && right < 2 * tree->middle + 7 && low > 12 && low < 26 && tall > 72 && tall < 90;
    }
    check(stands && still, "its roots lie on the ground and never move");
    check(inside && sways, "its crown fills the picture of the game's tree and moves");
    check(sizes.size() > 1, "one is not like the other");
}

void test_places() {
    const Plant plant = grow_tree(*find_tree(93, 76), 0);
    std::vector<Corner> there, turned;
    plant_there(plant.crown, 100, 200, -21, false, 5, there);
    plant_there(plant.crown, 164, 200, -21, true, 5, turned);
    bool moved = true, mirrored = true, numbers = true;
    for (size_t i = 0; i < plant.crown.size(); i++) {
        const Corner &from = plant.crown[i], &to = there[i], &other = turned[i];
        moved = moved && is_near(to.x - from.x, 100, 0.001) && is_near(to.y - from.y, 200, 0.001) && is_near(to.z - from.z, -21, 0.001);
        mirrored = mirrored && is_near(other.x, 164 - from.x, 0.001) &&
            is_near(static_cast<double>(other.colour & 0xff) - 128, 128 - static_cast<double>(from.colour & 0xff), 1.01) && (other.colour >> 8) == (from.colour >> 8);
        numbers = numbers && bough_of(to) == (bough_of(from) + 5) % PlantCorner::kBoughs && unpack(to).flex == unpack(from).flex && unpack(to).sway == unpack(from).sway;
    }
    check(moved, "a tree can stand anywhere");
    check(mirrored, "and be turned around");
    check(numbers, "its boughs get numbers of their own");
}

// The lighter qualities show pictures of plants (view/plant_page.h). A net has to lie where its picture does, or a tree would be another one there.
void test_nets() {
    constexpr double kCosine = 0.829, kSine = 0.559;
    bool fits = true, lies = true, faces = true, few = true;
    const auto compare = [&](const std::vector<Corner>& leaves, const std::vector<Corner>& net, const Tree& tree, PlantColours kind, int variant) {
        const PlantCell& cell = kPlantCells[kind];
        const auto down = [&](const Corner& corner) { return corner.y * kCosine - corner.z * kSine + cell.above; };
        for (const Corner& corner : leaves) {
            fits = fits && std::fabs(corner.x - tree.middle) < cell.width / 2.0 && down(corner) > 0 && down(corner) < cell.height;
        }
        for (const Corner& corner : net) {
            const Unpacked found = unpack(corner);
            lies = lies && is_near(corner.x - tree.middle, found.across * cell.width / 2, 0.01) && is_near(down(corner), found.along * cell.height, 0.05);
            faces = faces && found.shape == static_cast<int>(PlantShape::kPicture) && found.colours == kind && is_near(found.own * 63, variant, 0.01);
        }
        few = few && !net.empty() && net.size() * 5 < leaves.size();
    };
    for (int variant = 0; variant < kTreeVariants; variant++) {
        const Plant tree = grow_tree(large_tree(), variant), tree_net = grow_net(large_tree(), variant);
        compare(tree.foot, tree_net.foot, large_tree(), kBarkColours, variant);
        compare(tree.crown, tree_net.crown, large_tree(), kTreeColours, variant);
        compare(grow_tree(bush(), variant).crown, grow_net(bush(), variant).crown, bush(), kBushColours, variant);
    }
    check(fits, "the picture of a plant has all of it");
    check(lies, "a net lies where its picture does");
    check(faces, "and says which one that is");
    check(few, "with much fewer corners");
    int below = 0;
    for (const PlantCell& cell : kPlantCells) {
        check(cell.top == below && cell.width * kTreeVariants <= kPlantCanvasWidth, "no picture lies on another one");
        below += cell.height;
    }
    check(below <= kPlantCanvasBottom, "and all are on the canvas");
}

}  // namespace

int main() {
    test_packing();
    test_trees();
    test_places();
    test_nets();
    return result();
}
