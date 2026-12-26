#include "view/mine_carts.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "view/all_around.h"
#include "view/arcade_joinery.h"
#include "view/chance.h"
#include "view/crystals.h"
#include "view/models.h"
#include "view/models_parts.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846, kX = 8;

// The outer edge of its rim, as one looks down on it, and the heights of its bottom and of that.
struct Tub {
    double left, back, right, front, low, high;
};
Tub tub_of(bool is_across, const MineCart& cart) {
    constexpr Tub kAcross{0.6, -12.7, 15.4, -2.1, 2.4, 11.2}, kAlong{2.7, -13.4, 13.3, -2.4, 2.4, 11.2};
    constexpr double kSunk = 0.9;
    Tub tub = is_across ? kAcross : kAlong;
    if (cart.has_sunk()) tub.low -= kSunk, tub.high -= kSunk;
    return tub;
}

// The colours of what it carries, in the order of the game's pictures of that, and those of its points in the light.
struct Load {
    PaintBox::Colour colour, tip;
};
constexpr Load kLoadTable[MineCart::kLoads] = {
    {Box::kEmerald, Box::kCitron}, {Box::kSapphire, Box::kPaleGlass}, {Box::kQuartz, Box::kPaleSteel}, {Box::kGarnet, Box::kTopaz}, {Box::kAmethyst, Box::kPaleAmethyst},
    {Box::kJade, Box::kMint}, {Box::kRuby, Box::kBlush}, {Box::kGarnet, Box::kEmber}, {Box::kTopaz, Box::kFlame}, {Box::kOre, Box::kPaleOre}, {Box::kEmerald, Box::kCitron},
};

Paint iron(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kIron, light); }
Paint steel(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kSteel, light); }

// Five spokes look the same after each fifth of a turn, and as many steps as the game's wheels have go so far.
constexpr int kSpokes = 5;
double angle_of(int spoke, int step) { return 2 * kPi / kSpokes * (spoke + step / static_cast<double>(MineCart::kSteps)); }

// One that looks at us. It begins in the middle of its outer side.
void add_near_wheel(Modeller face, double radius, int step) {
    const double inner = radius - 0.65;
    face.plate(oval({0, 0}, inner + 0.1, inner + 0.1, face.is_fine() ? 14 : 8), {0, 0}, -0.8, -0.6, 0.05, iron(Box::kOre));
    for (int spoke = 0; spoke < kSpokes; spoke++) {
        const double angle = angle_of(spoke, step), x = std::cos(angle), y = std::sin(angle);
        const auto at = [&](double out, double beside) { return Dot{x * out - y * beside, y * out + x * beside}; };
        constexpr double kHalf = 0.26;
        face.plate({at(0, -kHalf), at(inner, -kHalf), at(inner, kHalf), at(0, kHalf)}, at(inner / 2, 0), -0.6, -0.2, 0.1, steel(Box::kSteel, 0.95));
    }
    face.ball({0, 0, -0.2}, {0.6, 0.6, 0.4}, steel(Box::kQuartz, 0.9));
    face.turned(0, 0, {{inner, -0.8}, {radius, -1}, {radius, -0.3}, {radius - 0.25, 0}, {inner, 0}, {inner - 0.05, -0.4}}, iron(Box::kPaleOre, 1.15));
}
// And one that shows its edge. Bars go across that, so one sees it turn. An eye that goes around it sees its spokes, too.
void add_side_wheel(Modeller& to, const Vector& middle, bool is_east, double radius, int step) {
    const double way = is_east ? 1 : -1;
    if (AllAround::is_on()) {
        add_level_turned(to, middle, is_east, {{0.3, -1.6}, {radius - 0.3, -1.7}, {radius, -1.4}, {radius, -1}}, iron(Box::kPaleOre, 1.1));
        add_near_wheel(to.set(middle, {0, -way, 0}, {0, 0, -1}, {way, 0, 0}), radius, is_east ? -step : step);
    } else {
        add_level_turned(to, middle, is_east, {{0.3, -1.6}, {radius - 0.3, -1.7}, {radius, -1.4}, {radius, -0.3}, {radius - 0.3, 0}, {0.3, 0.1}}, iron(Box::kPaleOre, 1.1));
    }
    for (int spoke = 0; spoke < kSpokes; spoke++) {
        const double angle = angle_of(spoke, step), y = std::sin(angle) * (radius - 0.08), z = std::cos(angle) * (radius - 0.08);
        if (y * 0.559 + z * 0.829 < 0.2 && !AllAround::is_on()) continue;  // nobody sees that one
        to.rod({{{middle.x - way * 1.4, middle.y + y, middle.z + z}, 0.3}, {{middle.x - way * 0.3, middle.y + y, middle.z + z}, 0.3}}, steel(Box::kQuartz, 0.85));
    }
}

// A heap of crystals like those in the walls. Each has a bright dot on its point, and those at the edge lean a little outwards. They have been thrown
// into each other, so it is their faces that are put in order from the far ones to the near ones.
void add_load(const ModelSpace& space, bool is_fine, const Tub& tub, const Load& load, int seed, double side, std::vector<Corner>& to) {
    constexpr double kInside = 1.3, kApart = 2.9, kWidest = 2.3;
    const double wide = (tub.right - tub.left) / 2 - kInside, deep = (tub.front - tub.back) / 2 - kInside, middle = (tub.front + tub.back) / 2;
    std::vector<Corner> corners;
    Modeller heap(space, is_fine, corners);
    std::vector<std::pair<double, size_t>> order;
    const auto depth = [&](size_t face) {
        double sum = 0;
        for (size_t i = face; i < face + 4; i++) sum += corners[i].y * 0.559 + corners[i].z * 0.829;
        return sum / 4;
    };
    const int rows = static_cast<int>(std::lround(2 * deep / kApart)), most = static_cast<int>(std::lround(2 * wide / kApart));
    int which = 0;
    for (int row = 0; row < rows; row++) {
        const int columns = most - row % 2;
        for (int column = 0; column < columns; column++, which++) {
            const auto own = [&](int what) { return chance(seed, which, 251 + what); };
            const double across = (2.0 * column - (columns - 1)) / (most - 1), down = 2.0 * row / (rows - 1) - 1;
            Crystal crystal;
            crystal.radius = kWidest - 0.6 * own(2);
            crystal.high = 5 + 2 * own(3);
            crystal.colour = load.colour;
            crystal.tip = load.tip;
            crystal.turned = 1.0 * (own(6) - 0.5);
            crystal.shoulder = 0.45;
            crystal.spark = is_fine ? 0.55 : 0.7;
            // Its point stays above the tub.
            const double x = across * (wide - 1.6) + 0.8 * (own(0) - 0.5), y = down * (deep - 1.5) + 0.8 * (own(1) - 0.5);
            const double lean_x = std::clamp(across + 2.4 * (own(4) - 0.5), -wide - x, wide - x), lean_y = std::clamp(0.8 * down + 1.6 * own(5), -deep - y, deep - y);
            crystal.lean_x = side * lean_x;
            crystal.lean_y = lean_y;
            const double far = std::max(std::fabs(across), std::fabs(down));
            const size_t first = corners.size();
            add_crystal(heap, {kX + side * x, middle + y, tub.high - 1 + 1.4 * (1 - far * far)}, crystal);
            double nearest = -1e9;
            for (size_t face = first; face < corners.size(); face += 4) {
                // The bright dot and the bright edge lie on its sides. They are the last of it.
                const size_t sides = static_cast<size_t>(3 * (is_fine ? 3 : 2)), place = (face - first) / 4;
                const double here = depth(face);
                nearest = std::max(nearest, here);
                order.push_back({place < sides ? here : nearest + 0.01, face});
            }
        }
    }
    std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    Modeller ground(space, is_fine, to);
    constexpr double kBeside = 0.2;
    ground.plate(rounded(kX - wide + kBeside, middle - deep + kBeside, kX + wide - kBeside, middle + deep - kBeside, 1.2), {kX, middle}, tub.high - 1.6, tub.high + 0.4, 1.4, painted(load.colour, Matter::kCrystal, 0.35, 0.6), 1);
    for (const auto& [at, face] : order) to.insert(to.end(), corners.begin() + static_cast<std::ptrdiff_t>(face), corners.begin() + static_cast<std::ptrdiff_t>(face) + 4);
}

// Its front with two straps, rivets and what has rusted. It gets a little narrower to its foot.
void add_front(Modeller& to, const Tub& tub, double narrow, double worn, double side) {
    const Paint rust = painted(Box::kRustyOre, Matter::kRough, 1.1), strap = iron(Box::kPaleOre, 1.4), rivet = steel(Box::kSteel, 0.9);
    const double high = tub.high - 0.6 - tub.low, in = narrow - worn, wide = (tub.right - tub.left) / 2 - worn;
    Modeller face = to.laid({0, tub.front - worn, tub.high - 0.6}, unit({0, -in, -high}), unit({0, high, -in}));
    const auto patch = [&](const Outline& outline, const Dot& middle) {
        Outline placed;
        for (const Dot& dot : outline) placed.push_back({kX + dot.x, dot.y});
        if (side < 0) placed = flipped(placed, kX);
        face.plate(softened(placed), {kX + side * middle.x, middle.y}, -0.1, 0.1, 0.06, rust);
    };
    patch({{1.6, 0.6}, {3.4, 0.6}, {3, 2}, {1.6, 3.2}, {0.6, 4.4}, {-0.6, 4.2}, {0.4, 2.4}}, {1.6, 2.4});
    patch({{-wide * 0.5, 3.8}, {-wide * 0.2, 3.6}, {-wide * 0.16, 5}, {-wide * 0.46, 5.2}}, {-wide * 0.33, 4.4});
    patch({{-wide + 0.8, high}, {-wide + 0.5, 4.4}, {-wide + 1.7, 5}, {-wide * 0.5, 6.7}, {-1, 7.1}, {0.8, 5.7}, {2.2, 6.2}, {2.8, 7.1}, {wide * 0.7, 6.6}, {wide - 1.4, 5.4}, {wide - 0.5, 5.6}, {wide - 0.8, high}}, {0, 7.8});
    if (!to.is_fine()) return;
    for (const double at : {-0.62, 0.62}) {
        const double x = kX + at * wide;
        face.block({x - 0.6, 0.6, -0.2}, {x + 0.6, high - 0.1, 0.3}, 0.15, strap);
        for (const double y : {1.7, 4.2, 6.8}) face.ball({x, y, 0.3}, {0.36, 0.36, 0.25}, rivet);
    }
}

constexpr double kRound = 1.6, kThick = 0.72, kWheel = 2.3;
Paint rim() { return steel(Box::kSteel, 0.72); }

// All of it that is behind its load
void add_tub(Modeller& to, const Tub& tub, bool is_across, const MineCart& cart, int step) {
    constexpr double kNarrow = 1.2, kWorn = 0.45;
    const Paint body = iron(Box::kPaleOre, 1.4), dark = iron(Box::kOre);
    if (!AllAround::is_on()) {
        // Nobody sees the wheels on its far side. This throws a shadow for them.
        to.surface(1, 1, dark, [&](double across, double below) { return Vector{kX + (1 - 2 * across) * (is_across ? 6.7 : 7.5), tub.back + 0.6, 2 * kWheel * (1 - below)}; });
    } else if (is_across) {
        for (const double x : {3.6, 12.4}) add_near_wheel(to.set({x, tub.back + 0.1, kWheel}, {-1, 0, 0}, {0, 0, -1}, {0, -1, 0}), kWheel, -step);
    }
    if (!is_across) {
        for (const double y : {-12.4, -4.4}) {
            add_side_wheel(to, {0.5, y, kWheel + 0.1}, false, kWheel + 0.1, step);
            add_side_wheel(to, {2 * kX - 0.5, y, kWheel + 0.1}, true, kWheel + 0.1, step);
        }
    }
    to.block({tub.left + 2, tub.back + 2, 1.4}, {tub.right - 2, tub.front - 1.4, 3}, 0.3, dark);
    to.tapered({tub.left + kNarrow, tub.back + kNarrow, tub.right - kNarrow, tub.front - kNarrow, tub.low}, {tub.left + kWorn, tub.back + kWorn, tub.right - kWorn, tub.front - kWorn, tub.high - 0.6}, 1.2, body);
    add_front(to, tub, kNarrow, kWorn, cart.reversed ? -1 : 1);
    if (AllAround::is_on()) {
        Modeller behind = to.set({2 * kX, tub.front + tub.back, 0}, {-1, 0, 0}, {0, -1, 0}, {0, 0, 1});
        add_front(behind, tub, kNarrow, kWorn, cart.reversed ? 1 : -1);
    }
    const auto within = [&](double much) { return rounded(tub.left + much, tub.back + much, tub.right - much, tub.front - much, std::max(kRound - much / 2, 0.4)); };
    to.plate(within(0.8), {kX, (tub.back + tub.front) / 2}, tub.high - 1.6, tub.high - 0.5, 0.05, dark);
    to.cord(within(kThick), tub.high - 0.2, kThick, rim());
}

// And what lies before that: the front of its rim, with bright places where it is worn, and the wheels that look at us
void add_front_rim(Modeller& to, const Tub& tub, bool is_across, const MineCart& cart, int step) {
    const double y = tub.front - kThick, z = tub.high - 0.2, side = cart.reversed ? -1 : 1, wide = tub.right - kX - kRound;
    to.rod({{{tub.left + kRound, y, z}, kThick}, {{tub.right - kRound, y, z}, kThick}}, rim());
    for (const Dot& worn : {Dot{-0.86, -0.62}, {-0.28, 0.02}, {0.34, 0.72}}) {
        to.rod({{{kX + side * worn.x * wide, y + 0.25, z + 0.3}, 0.2}, {{kX + side * (worn.x + worn.y) / 2 * wide, y + 0.3, z + 0.36}, 0.45}, {{kX + side * worn.y * wide, y + 0.25, z + 0.3}, 0.2}}, steel(Box::kQuartz));
    }
    if (!is_across) return;
    for (const double x : {3.6, 12.4}) add_near_wheel(to.upright({x, tub.front - 0.1, kWheel}), kWheel, step);
}

}  // namespace

void add_mine_cart(ThingShape shape, const SolidPlace& place, const MineCart& cart, bool fine, ShapeFaces& to) {
    const bool is_across = shape == ThingShape::kCartAcross;
    const Tub tub = tub_of(is_across, cart);
    const int step = cart.reversed ? MineCart::kSteps - cart.step : cart.step;
    const ModelSpace space = space_on_floor(place.x, place.y, place.z, place.u, place.v);
    const auto build = [&](bool is_fine, std::vector<Corner>& corners) {
        Modeller maker(space, is_fine, corners);
        add_tub(maker, tub, is_across, cart, step);
        add_load(space, is_fine, tub, kLoadTable[std::clamp(cart.load, 0, MineCart::kLoads - 1)], cart.load, cart.reversed ? -1 : 1, corners);
        add_front_rim(maker, tub, is_across, cart, step);
    };
    ShapeFaces rough;
    build(fine, to.seen);
    build(false, rough.seen);
    finish_joinery(rough, to);
    if (is_across) to.feet.push_back({place.x + kX, place.y - 7.8, place.z, 9.5, 8.2, false});
    else to.feet.push_back({place.x + kX, place.y - 8.3, place.z, 9, 8.6, false});
}

}  // namespace beyond
