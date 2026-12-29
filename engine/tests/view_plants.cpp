// What grows in the HD-2D view, made of single leaves (view/plants.h).
#include <algorithm>
#include <cmath>
#include <set>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/flora.h"
#include "view/forest_trees.h"
#include "view/hedges.h"
#include "view/plants.h"
#include "view/vector.h"
#include "view/wood.h"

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
    found.sway = take(numbers, 16) / 15;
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
    bool stands = true, inside = true, still = true, sways = true, holds = true;
    for (int variant = 0; variant < kTreeVariants; variant++) {
        double left = 100, right = 0, low = 100, tall = 0, before = -100, west = 0, east = 0;
        const Plant plant = grow_tree(*tree, variant), again = grow_tree(*tree, variant);
        check(!plant.foot.empty() && plant.foot.size() % 4 == 0 && plant.crown.size() % 4 == 0, "a tree has roots, and is made of quads");
        check(plant.crown.size() == again.crown.size() && plant.crown[7].x == again.crown[7].x && plant.crown[7].v == again.crown[7].v, "it is the same every time");
        check(plant.crown.size() < 4 * 640, "and not of too many");
        sizes.insert(plant.crown.size());
        for (const Corner& corner : plant.foot) {
            const WoodKind kind = is_wood(corner) ? kind_of_wood(corner) : WoodKind::kBark;
            stands = stands && corner.z >= -0.01f && corner.y <= (kind == WoodKind::kSoil || kind == WoodKind::kBlade ? 3.5 : 1.5);
            still = still && (is_wood(corner) || unpack(corner).sway == 0);
            const double aside = corner.x - tree->middle;
            if (corner.z < 1 || kind == WoodKind::kBlade) continue;
            west = std::min(west, aside), east = std::max(east, aside);
            if (std::fabs(aside) < 12) before = std::max(before, static_cast<double>(corner.y));
        }
        // Where the game stops somebody: 24 pixels beside its middle, and with the feet at the foot of its picture.
        holds = holds && std::fabs(west + 24) < 3 && std::fabs(east - 24) < 3 && before > -3;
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
    check(holds, "and end where nobody gets any further");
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

// The other plants of the game: how large they are in its pictures, and that all of them are made of leaves.
void test_garden() {
    bool fits = true, few = true, grounded = true;
    std::vector<Tree> all;
    for (int floor = 0; floor <= 13; floor++) {
        for (const Tree& tree : all_trees(floor)) all.push_back(tree);
    }
    for (const Tree& tree : all) {
        if (tree.trunk > 0) continue;
        double left = 100, right = -100, low = 100;
        const Plant plant = grow_tree(tree, 1);
        few = few && plant.crown.size() % 4 == 0 && plant.crown.size() > 40 && plant.crown.size() < 4 * 900;
        for (const std::vector<Corner>* const part : {&plant.foot, &plant.crown}) {
            for (const Corner& corner : *part) {
                left = std::min(left, static_cast<double>(corner.x));
                right = std::max(right, static_cast<double>(corner.x));
                low = std::min(low, unpack(corner).high + corner.z * 0.559 - corner.y * 0.829);
            }
        }
        // Nobody takes it for wider than what one cannot walk through.
        fits = fits && left > -5 && right < 2 * tree.middle + 5 && right - left > tree.middle;
        grounded = grounded && low > -5 && low < 8;
    }
    check(few, "bushes, flowers and cactuses are made of single leaves");
    check(fits, "and as wide as in the game's pictures");
    check(grounded, "and stand on the ground");
}

// Measure the packed geometry the eye sees. A long spine has two folded quads.
// Its triangular base is on one of the edges shared by the two sides of a rib.
void test_cacti() {
    const Tree& tree = *find_tree(45, 79);
    const auto at = [](const Corner& c) { return Vector{c.x, c.y, c.z}; };
    const auto form = [](const Corner& c) { return static_cast<LeafForm>(static_cast<int>(c.v) >> 18); };
    for (int variant = 0; variant < 3 * kPlantCells[kCactusPicture].variants; variant++) {
        const auto plant = grow_tree(tree, variant).crown;
        int spines = 0, halves = 0;
        double worst = 0;
        for (size_t i = 0; i < plant.size(); i += 4) {
            if (form(plant[i]) != LeafForm::kSpine) continue;
            halves++;
            if (unpack(plant[i + 3]).own < 0.99) continue;
            const Vector root = (at(plant[i]) + at(plant[i + 1]) + at(plant[i + 2])) * (1.0 / 3);
            double best = 100;
            for (size_t j = 0; j < plant.size(); j += 4) {
                if (unpack(plant[j]).shape != static_cast<int>(PlantShape::kRib) || unpack(plant[j]).colours == kDryColours) continue;
                for (size_t k = 0; k < 4; k++) {
                    const Vector a = at(plant[j + k]), edge = at(plant[j + (k + 1) % 4]) - a;
                    const double part = std::clamp(dot(root - a, edge) / std::max(dot(edge, edge), 1e-8), 0.0, 1.0);
                    best = std::min(best, length(root - (a + edge * part)));
                }
            }
            worst = std::max(worst, best);
            spines++;
        }
        check(spines >= 8 && halves == 2 * spines && worst <= 0.3, "cactus " + std::to_string(variant) + " has its thorns on the ribs, furthest " + std::to_string(worst));
        check(plant.size() <= 4 * 300, "cactus " + std::to_string(variant) + " has at most 600 triangles");
    }
}

// The lower half lies inside the ring in every direction. Measure it in the room, without a card's lean.
void test_tubs() {
    AllAround::set(true);
    for (const Tree& tree : all_trees(6)) {
        if (tree.tub <= 0) continue;
        for (int i = 0; i < kTreeVariants; i++) {
            const Plant plant = grow_tree(tree, i);
            int covered = 0;
            bool seated = false, fixed = true;
            for (const Corner& c : plant.crown) {
                fixed = fixed && high_of(c) == 0;
                if (c.z > 6.6) continue;
                if (unpack(c).shape == static_cast<int>(PlantShape::kHollow)) {
                    if (c.z < 4.1) seated = true;
                    continue;
                }
                const double x = c.x - tree.middle, y = c.y + tree.stands;
                if (std::hypot(x, y) < 6.0) continue;
                const double turn = std::atan2(y, x) / 6.283185307179586;
                covered |= 1 << (static_cast<int>(8 * (turn + 1)) % 8);
            }
            check(fixed && seated && covered == 255, "the ball sits in the ring with leaves below the rim on all eight sides");
        }
    }
    AllAround::set(false);
}

void test_roots() {
    AllAround::set(true);
    for (const Tree& tree : all_trees(6)) {
        if (tree.kind != Tree::kClipped || tree.tub > 0) continue;
        for (int i = 0; i < kTreeVariants; i++) {
            const Plant plant = grow_tree(tree, i);
            bool centred = true, leaves = false;
            int roots = 0;
            for (const Corner& c : plant.crown) {
                const Unpacked part = unpack(c);
                if (part.shape == static_cast<int>(PlantShape::kLeaf) && part.light < 0.6) leaves = true;
                if (part.shape != static_cast<int>(PlantShape::kStave) || c.z > 0) continue;
                centred = centred && std::hypot(c.x - tree.middle, c.y + tree.behind * 0.5) <= 4;
                roots++;
            }
            check(centred && roots > 0 && leaves, "the bush has one root and dark leaves among the flowers");
            // Measure the middles of the flowers. A petal can stick out a long way.
            double south = 0, north = 0, foot = 0, waist = 0;
            int low = 0, high = 0;
            for (size_t j = 0; j < plant.crown.size(); j += 4) {
                if (unpack(plant.crown[j]).shape != static_cast<int>(PlantShape::kBlossom)) continue;
                Vector centre{};
                for (size_t k = j; k < j + 4; k++) {
                    const Corner& c = plant.crown[k];
                    centre = centre + Vector{c.x, c.y, c.z} * 0.25;
                }
                if (centre.y >= 0) south = std::max(south, centre.z);
                if (centre.y <= -tree.behind - 2) north = std::max(north, centre.z);
                const double wide = std::hypot(centre.x - tree.middle, centre.y);
                if (centre.z < 4) {
                    foot += wide;
                    low++;
                } else if (centre.z >= 6 && centre.z <= 9) {
                    waist += wide;
                    high++;
                }
            }
            if (tree.behind > 0) check(north > 10 && south > north + 1.5, "the smaller red crown leans below the taller one");
            else check(low && high && foot / low > 0.66 * tree.radius && foot / low < waist / high && waist / high > tree.radius * 0.9,
                       "the yellow bush spreads over its stems and still draws in under its widest part");
        }
    }
    // Between the winter berries one sees through to the snow if the lower branches taper too soon.
    for (Tree tree : all_trees(6)) {
        if (tree.picture != kPinkBush) continue;
        tree.snows = true;
        for (int i = 0; i < kTreeVariants; i++) {
            const Plant plant = grow_tree(tree, i);
            double left = tree.middle, right = tree.middle;
            for (const Corner& c : plant.crown) {
                if (unpack(c).shape != static_cast<int>(PlantShape::kHollow) || c.z < 0 || c.z > 5) continue;
                left = std::min<double>(left, c.x);
                right = std::max<double>(right, c.x);
            }
            check(tree.middle - left > 0.6 * tree.radius && right - tree.middle > 0.6 * tree.radius, "the lower branches fill both sides of the berry hedge");
        }
    }
    std::vector<Corner> post;
    add_stake(post, {}, {0, 0, 9}, 1.5, 1);
    int bark = 0;
    for (const Corner& c : post) {
        if (kind_of_wood(c) == WoodKind::kBark) bark++;
    }
    check(bark == 12 * 3 * 4, "bark closes all twelve sides of the post up to its sawn end");
    AllAround::set(false);
}

// In winter snow lies on the end of every stake around a tub, over its edge, and stays there in any wind.
void test_stakes() {
    constexpr int kStakes = 8, kClumps = 3;
    for (Tree tree : all_trees(6)) {
        if (tree.tub <= 0) continue;
        const auto is_snow = [](const Corner& corner) { return !is_wood(corner) && unpack(corner).colours == kWhiteColours; };
        const std::vector<Corner> summer = grow_tree(tree, 0).foot;
        tree.snows = true;
        const std::vector<Corner> winter = grow_tree(tree, 0).foot;
        check(std::none_of(summer.begin(), summer.end(), is_snow) && winter.size() == summer.size() + kStakes * kClumps * 4, "the stakes of a tub have snow on them in winter");
        bool lies = true, still = true;
        for (const Corner& corner : winter) {
            if (!is_snow(corner)) continue;
            lies = lies && corner.z > 6.5f && corner.z < 13;
            still = still && unpack(corner).sway == 0;
        }
        check(lies && still, "it lies on their ends and does not move");
    }
}

// At eye level the snow has a shoulder and reaches down into each support. A stack of flat discs leaves air between them.
void test_snow_caps() {
    AllAround::set(true);
    for (Tree tree : all_trees(6)) {
        if (tree.kind != Tree::kClipped && tree.kind != Tree::kFlowers) continue;
        tree.snows = true;
        const Plant plant = grow_tree(tree, 0);
        const auto curved = [](const std::vector<Corner>& corners) {
            bool found = false;
            for (size_t i = 0; i < corners.size(); i += 4) {
                if (is_wood(corners[i]) || unpack(corners[i]).colours != kWhiteColours) continue;
                found = true;
                const auto height = [](const Corner& a, const Corner& b) { return a.z < b.z; };
                const auto range = std::minmax_element(&corners[i], &corners[i] + 4, height);
                if (range.second->z - range.first->z < 0.01) return false;
            }
            return found;
        };
        check(curved(plant.crown), "the snow curves down over the plant");
        if (tree.tub > 0) check(curved(plant.foot), "the snow curves down over the ends of the stakes");
    }
    AllAround::set(false);
}

// --- Hedges ----------------------------------------------------------------------------------------------------------

HedgeTile hedge_at(int column, int row, bool roof) {
    HedgeTile tile{column * 8.0, row * 8.0, roof ? 26.4 : 13.2, roof ? 0 : 13.2};
    for (const HedgeTile::Side side : {HedgeTile::kEast, HedgeTile::kSouth, HedgeTile::kWest}) tile.open[side] = true;
    return tile;
}

void test_hedges() {
    bool inside = true, low = true, few = true, same = true, nets = true;
    for (int i = 0; i < 40; i++) {
        HedgeTile tile = hedge_at(i * 3, i % 7, i % 2);
        tile.snows = i % 4 > 1;
        const Plant plant = grow_hedge(tile), again = grow_hedge(tile), net = grow_hedge_net(tile);
        few = few && plant.crown.size() % 4 == 0 && plant.crown.size() < 4 * 150 && plant.foot.size() == 4;
        same = same && plant.crown.size() == again.crown.size() && plant.crown[5].x == again.crown[5].x;
        for (const Corner& corner : plant.crown) {
            inside = inside && corner.x > tile.x - 8 && corner.x < tile.x + 16 && corner.y > tile.y - 8 && corner.y < tile.y + 16;
            low = low && corner.z < tile.z + 6 && corner.z > tile.z - 15;
        }
        nets = nets && net.foot.size() == 4 && net.crown.size() == 4 * 4;
        for (const Corner& corner : net.crown) nets = nets && unpack(corner).colours == kHedgePicture;
    }
    check(few, "a tile of a hedge has not too many leaves");
    check(same, "and always the same ones");
    check(inside && low, "they stay close to it");
    check(nets, "in the lighter qualities it shows pictures");
    HedgeTile middle = hedge_at(4, 4, false);
    AllAround::set(true);
    for (const Plant& hedge : {grow_hedge(middle), grow_hedge_net(middle)}) {
        const auto grounded = [](const Corner& c) { return std::abs(c.z) < 0.01; };
        check(std::count_if(hedge.foot.begin(), hedge.foot.end(), grounded) == 6, "the three open sides of the hedge reach the ground");
    }
    const Plant hedge = grow_hedge(middle);
    int over = 0;
    for (size_t j = 0; j < hedge.crown.size(); j += 4) {
        const Corner& root = hedge.crown[j];
        const Corner& tip = hedge.crown[j + 2];
        if (root.z > middle.z && tip.z < middle.z - 1 && tip.y > middle.y + 9.5) over++;
    }
    check(over >= 5, "the top folds over the end of the hedge");
    int twigs = 0, stems = 0;
    for (const Corner& c : hedge.crown) {
        const Unpacked at = unpack(c);
        if (at.colours != kBarkColours) continue;
        twigs++;
        stems += std::abs(c.z) < 0.01;
    }
    check(twigs == 3 * 2 * 4 && stems == 3 * 2, "a fork of dark wood reaches the ground on each open side");
    for (int row = 0; row < 3; row++) {
        int out = 0;
        for (const Corner& c : hedge.crown) {
            if (c.y > middle.y + 8.5 && c.z >= row * 4 && c.z < (row + 1) * 4) out++;
        }
        check(out >= 16, "sprigs cover the end of the hedge in front of the stones");
    }
    AllAround::set(false);
    const size_t open = grow_hedge(middle).crown.size();
    for (bool& side : middle.open) side = false;
    check(grow_hedge(middle).crown.size() < open, "nothing hangs down where the hedge goes on");
}

// The lighter qualities show pictures of plants (view/plant_page.h). A net has to lie where its picture does, or a tree would be another one there.
void test_nets() {
    constexpr double kCosine = 0.829, kSine = 0.559;
    bool lies = true, faces = true, few = true, own = true;
    std::string cut;
    const auto down = [&](const Corner& corner, int above) { return corner.y * kCosine - corner.z * kSine + above; };
    const auto is_in = [&](const std::vector<Corner>& leaves, const PlantCell& cell, int above, double middle) {
        return std::all_of(leaves.begin(), leaves.end(), [&](const Corner& corner) {
            return std::fabs(corner.x - middle) < cell.width / 2.0 && down(corner, above) > 0 && down(corner, above) < cell.height;
        });
    };
    const auto compare = [&](const std::vector<Corner>& leaves, const std::vector<Corner>& net, const Tree& tree, PlantPicture kind, int variant) {
        const PlantCell& cell = kPlantCells[kind];
        const int above = tree.above(kind);
        if (!is_in(leaves, cell, above, tree.middle)) cut += " " + std::to_string(kind) + "/" + std::to_string(variant);
        for (const Corner& corner : net) {
            const Unpacked found = unpack(corner);
            lies = lies && is_near(corner.x - tree.middle, found.across * cell.width / 2, 0.01) && is_near(down(corner, above), found.along * cell.height, 0.05);
            faces = faces && found.shape == static_cast<int>(PlantShape::kPicture) && found.colours == kind && is_near(found.own * 63, variant % cell.variants, 0.01);
        }
        few = few && !net.empty() && net.size() * 5 < leaves.size();
    };
    std::vector<Tree> all = all_trees(0);
    for (int floor = 1; floor <= 13; floor++) all.push_back(flora_of(floor).bush);
    const std::vector<Tree> summer = all;
    for (Tree tree : summer) {
        tree.snows = true;
        all.push_back(tree);
    }
    for (const Tree& tree : all) {
        for (int variant = 0; variant < std::max(kPlantCells[tree.picture].variants, tree.has_foot() ? kPlantCells[tree.foot].variants : 0); variant++) {
            const Plant plant = grow_tree(tree, variant), net = grow_net(tree, variant);
            if (!plant.foot.empty()) compare(plant.foot, net.foot, tree, tree.foot, variant);
            if (variant < kPlantCells[tree.picture].variants) compare(plant.crown, net.crown, tree, tree.picture, variant);
        }
        // Where there are pictures only of some trunks, one has to have the picture of its own.
        for (int number = 0; tree.trunk > 0 && number < kPlantCells[tree.foot].variants; number++) {
            const int trunk = trunk_on_picture(tree, number);
            own = own && (suits(tree, trunk) || kPlantCells[tree.foot].variants == kTreeVariants) && picture_of_trunk(tree, trunk) == number;
            if (!is_in(grow_tree(tree, number, {}, trunk).foot, kPlantCells[tree.foot], tree.above(tree.foot), tree.middle)) cut += " " + std::to_string(tree.foot) + "/" + std::to_string(number);
        }
    }
    check(cut.empty(), "the picture of a plant has all of it:" + cut);
    check(lies, "a net lies where its picture does");
    check(faces, "and says which one that is");
    check(few, "with much fewer corners");
    check(own, "a trunk that suits its tree has a picture of its own");
    bool hedges = true, apart = true, there = true;
    for (int number = 0; number < kPlantCells[kHedgePicture].variants; number++) {
        for (const bool snows : {false, true}) hedges = hedges && is_in(grow_hedge_picture(number, snows), kPlantCells[kHedgePicture], kPlantCells[kHedgePicture].above, 0);
    }
    check(hedges, "so do those of hedges");
    for (const PlantCell& cell : kPlantCells) {
        const int right = cell.left + cell.width * cell.variants, bottom = cell.top + cell.height;
        const bool of_forest = &cell >= &kPlantCells[kOakCrown];  // below the meadow
        there = there && right <= kPlantCanvasWidth && bottom <= (of_forest ? kForestCanvasBottom : kPlantCanvasBottom) && (!of_forest || cell.top >= kForestCanvasTop);
        for (const PlantCell& other : kPlantCells) {
            if (&other == &cell) continue;
            apart = apart && (other.left >= right || other.left + other.width * other.variants <= cell.left || other.top >= bottom || other.top + other.height <= cell.top);
        }
    }
    check(apart, "no picture lies on another one");
    check(there, "and all are on the canvas");
}

}  // namespace

// The same bush must not stand in two areas in the same colours.
void test_areas() {
    constexpr int kFloors = 13;
    bool other = true;
    // Without one it has that of the palette: the forest has colours for other trees instead.
    const auto is_own = [](const Flora& flora) { return flora.tints[0].width > 0 && flora.tints[0].colours == kBushColours; };
    for (int floor = 0; floor < kFloors; floor++) {
        for (int before = 0; before < floor; before++) {
            const Flora &one = flora_of(floor), &two = flora_of(before);
            double far = 0;
            for (int i = 0; i < 3; i++) far += std::fabs((is_own(one) ? one.tints[0].shades[1][i] : kPlantPalette[kBushColours * kColoursOfPlant + 1][i]) - (is_own(two) ? two.tints[0].shades[1][i] : kPlantPalette[kBushColours * kColoursOfPlant + 1][i]));
            other = other && far > 0.1;
        }
    }
    check(other, "every area has a green of its own");
    check(&flora_of(13) == &flora_of(12) && &flora_of(-1) == &flora_of(0) && &flora_of(99) == &flora_of(0), "and a floor that nobody knows has that of the forest");
}

int main() {
    test_packing();
    test_trees();
    test_places();
    test_garden();
    test_cacti();
    test_tubs();
    test_roots();
    test_stakes();
    test_snow_caps();
    test_hedges();
    test_nets();
    test_areas();
    return result();
}
