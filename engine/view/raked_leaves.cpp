#include "view/raked_leaves.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "view/all_around.h"
#include "view/cells.h"
#include "view/chance.h"
#include "view/models.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846, kWide = 12.5, kDeep = 9.5;

// How high it is so far from its middle, which counts as 1 at its foot
double high_at(double far) { return RakedLeaves::kHigh * std::pow(std::max(1 - far * far, 0.0), 0.8); }

// Leaves of all colours lie on what is brown and dark below them, some beside it.
void add_heap(Modeller& to) {
    constexpr struct { Box::Colour colour; double light; } kLeaves[] = {{Box::kPalePumpkin, 0.70}, {Box::kEmber, 0.84}, {Box::kPumpkin, 0.62}, {Box::kEmber, 0.66}, {Box::kDeepPumpkin, 0.52}, {Box::kPalePumpkin, 0.54}, {Box::kBrown, 0.82}};
    const auto heap = [&](double across, double below) {
        const double way = kPi * (1.5 - 2 * across), far = below * (1 + 0.08 * std::sin(way * 5));
        return Vector{std::cos(way) * far * kWide, std::sin(way) * far * kDeep, high_at(below)};
    };
    const int columns = to.is_fine() ? 16 : 10, rows = to.is_fine() ? 4 : 3;
    const Paint earth = painted(Box::kEmber, Matter::kEarth, 0.46, 0.8);
    if (AllAround::is_on()) to.surface(columns, rows, earth, heap);
    else to.shell(columns, rows, earth, heap);
    // All over it, and those in the back come before those in the front.
    const int count = to.is_fine() ? 230 : 90;
    std::vector<Dot> places;
    for (int i = 0; i < count; i++) {
        const double far = 1.12 * std::sqrt((i + 0.5) / count), way = i * 2.399963;
        places.push_back({std::cos(way) * far, std::sin(way) * far});
    }
    std::sort(places.begin(), places.end(), [](const Dot& a, const Dot& b) { return a.y < b.y; });
    for (int i = 0; i < count; i++) {
        const auto roll = [&](int which) { return chance(i, which, 871); };
        const double x = places[static_cast<size_t>(i)].x, down = places[static_cast<size_t>(i)].y, far = std::hypot(x, down), turn = roll(1) * 2 * kPi;
        const double size = to.is_fine() ? 1.25 + 0.5 * roll(2) : 1.9, tilt = 0.7 * (roll(3) - 0.5), over = 0.25 + 0.35 * roll(4);
        const auto& kind = kLeaves[static_cast<size_t>(roll(5) * 6.99)];
        // Its two halves are bent up along its rib, and all of it lies as the heap does there, a little askew. Those at its foot are in the shade.
        const auto half = [&](double from, double to_side, double bright) {
            to.surface(1, 1, painted(kind.colour, Matter::kCloth, kind.light * bright * (0.70 + 0.30 * high_at(std::min(far, 1.0)) / RakedLeaves::kHigh), 1), [&](double across, double below) {
                const double side = from + (to_side - from) * below, along = (across * 2 - 1) * size * (1 - 0.62 * std::fabs(side)), aside = side * size * 0.5;
                const double at_x = x * kWide + std::cos(turn) * along - std::sin(turn) * aside, at_y = down * kDeep + std::sin(turn) * along + std::cos(turn) * aside;
                return Vector{at_x, at_y, high_at(std::min(std::hypot(at_x / kWide, at_y / kDeep), 1.0)) + over + tilt * along + 0.35 * std::fabs(aside)};
            });
        };
        if (!to.is_fine()) {
            half(-1, 1, 1);
            continue;
        }
        half(-1, 0, 1.06);
        half(0, 1, 0.86);
    }
}

// Its teeth are in the leaves, and its end lies on the ground.
void add_rake(Modeller& to) {
    const Paint wood = painted(Box::kHoney, Matter::kWood, 0.95), dark = painted(Box::kBrown, Matter::kWood, 1.05);
    const Vector head{-1.5, 3.4, 8.8}, end{25, 9.5, 0.8}, way = unit(end - head), aside = unit({-way.y, way.x, 0});
    to.rod({{head, 0.62}, {end, 0.66}}, wood);
    // One end of each tooth is in the wood and the other one in the leaves, so nobody sees more of it than four sides.
    for (int i = -3; i <= 3; i++) {
        const Vector top = head + aside * (i * 1.6), foot = top + Vector{-0.3, 0.5, -2.4};
        to.mantle(4, 1, dark, [&](double across, double above) {
            const double turn = 2 * kPi * across, thick = 0.18 + 0.12 * above;
            return foot + (top - foot) * above + Vector{-std::cos(turn) * thick, std::sin(turn) * thick, 0};
        });
    }
    to.rod({{head + aside * -5.6, 0.62}, {head + aside * 5.6, 0.62}}, dark);
}

}  // namespace

void build_raked_leaves(PropBuilder& builder, const Props& props, bool fine) {
    if (!RakedLeaves::are_in(props)) return;
    const double x = props.x + RakedLeaves::kX, y = props.y + RakedLeaves::kY, front = y + 5;
    std::vector<Corner> corners;
    Modeller to(space_on_floor(x, y, AllAround::is_on() ? kWallHeight : 0, 0, 0), fine, corners);
    add_heap(to);
    add_rake(to);
    builder.add_body({Props::kOnWalls, builder.row_of(front), PropBuilder::kRoofTurn, front, x}, corners);
}

}  // namespace beyond
