// The two pedestals that Link climbs from behind: that of a Kinstone, and the machine that charges rods.
#include <algorithm>
#include <cmath>
#include <utility>

#include "view/all_around.h"
#include "view/models.h"
#include "view/models_parts.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kHigh = 13.2;             // where whatever lies on them has its place (kPieceTable)
constexpr double kLeft = 8.4, kRight = 23.6;  // between them are the steps

double top_line(double row) { return drawn_line(row, kHigh); }

// Three of them behind it, the highest one last. They are flat, so that one sees from the front that there are some, and between them and the arms
// beside them it is dark.
void add_steps(Modeller& to, double front, const Paint& tread, const Paint& riser, const Paint& dark) {
    constexpr int kSteps = 3;
    constexpr double kBack = 1.4, kRise = 1.4;
    const double deep = (front - kBack) / kSteps;
    if (AllAround::is_on()) {
        // Whoever stands behind it sees how high it is. So there they go up from the floor (Props::find_spot lifts who climbs them).
        for (int i = 0; i < kSteps; i++) {
            const double far = kBack + i * deep, high = (kHigh - 0.2) * (i + 1) / kSteps;
            to.block({kLeft - 1.4, far + 0.5, 0}, {kRight + 1.4, front + 0.6, high - 0.7}, 0.3, riser);
            to.block({kLeft - 1.2, far, high - 1.3}, {kRight + 1.2, far + deep + 1, high}, 0.5, tread);
        }
        return;
    }
    to.block({kLeft - 1.4, kBack - 0.6, 0}, {kRight + 1.4, front + 0.6, kHigh - kSteps * kRise - 1.6}, 0.3, dark);
    for (int i = 0; i < kSteps; i++) {
        const double far = kBack + i * deep, high = kHigh - 0.2 - (kSteps - i) * kRise + 0.6;
        to.block({kLeft, far, 0}, {kRight, far + deep + 0.4, high - 0.5}, 0.3, riser);
        to.block({kLeft + 0.3, far + 0.9, high - 1}, {kRight - 0.3, far + deep + 0.2, high}, 0.5, tread);
    }
}

// The same on the left and on the right
template <typename Add>
void on_both_sides(Add&& add) {
    for (const bool right : {false, true}) add([right](double x) { return right ? 32 - x : x; });
}

// A block between a place on its left and one on its right, whichever of them comes first
struct Sides {
    double from, until;
};
template <typename Place>
Sides sides_of(Place&& x, double one, double other) { return {std::min(x(one), x(other)), std::max(x(one), x(other))}; }

// Smooth pale stone with a slanting foot whose front corners are cut off. A raised line goes around the place for the stone, and in its front is
// a black grille of small squares.
void add_kinstone_pedestal(Modeller& to) {
    // As pale as bone, and like that it takes the colour of the light that its stone throws.
    constexpr Matter::Kind kPale = Matter::kBone;
    const Paint pale{12, 12, kPale}, line{4, 10, kPale}, side{12, 12, kPale, 0.8, 0.9}, front_pale{12, 12, kPale, 0.95, 0.95}, square{1, 10, kPale, 0.95, 0.95}, riser{1, 10, kPale, 0.6}, black{0, 10, Matter::kRough, 0.35, 0.9};
    constexpr int kEdges = 5, kFine = 2;
    constexpr double kBack = 1.2;
    const double front = top_line(20.9), corner = top_line(17.6), steps = top_line(9.4);
    add_steps(to, steps, pale, riser, black);
    // Its foot, from the left over the front to the right, and its top
    const Dot foot[kEdges + 1] = {{0.5, kBack}, {0.5, 26.6}, {6.4, 31.6}, {25.6, 31.6}, {31.5, 26.6}, {31.5, kBack}},
              top[kEdges + 1] = {{3, kBack}, {3, corner}, {7, front}, {25, front}, {29, corner}, {29, kBack}};
    to.mantle(kEdges * kFine, 4, side, [&](double across, double above) {
        const int edge = std::min(static_cast<int>(across * kEdges), kEdges - 1);
        const double part = across * kEdges - edge;
        const auto at = [&](const Dot(&dots)[kEdges + 1]) { return Dot{dots[edge].x + (dots[edge + 1].x - dots[edge].x) * part, dots[edge].y + (dots[edge + 1].y - dots[edge].y) * part}; };
        const Dot low = at(foot), high = at(top);
        return Vector{low.x + (high.x - low.x) * above, low.y + (high.y - low.y) * above, (kHigh - 0.4) * above};
    });
    // Two arms beside the steps, and before them the slab that carries it
    on_both_sides([&](const auto& x) {
        const Sides arm = sides_of(x, 2.6, kLeft - 0.9);
        to.block({arm.from, kBack, kHigh - 3}, {arm.until, steps + 1, kHigh}, 0.7, pale);
    });
    to.plate({{2.6, steps}, {29.4, steps}, {29.4, corner + 0.2}, {25.2, front + 0.5}, {6.8, front + 0.5}, {2.6, corner + 0.2}}, {16, 18}, kHigh - 1.4, kHigh, 0.7, pale);
    const double z = kHigh + 0.1, high = top_line(4.5);
    to.rod({{{7.2, high, z}, 0.4}, {{4.6, high, z}, 0.5}, {{4.5, top_line(12), z}, 0.55}, {{4.5, top_line(17), z}, 0.55}, {{7.4, top_line(19.8), z}, 0.55}, {{16, top_line(20), z}, 0.55}, {{24.6, top_line(19.8), z}, 0.55},
            {{27.5, top_line(17), z}, 0.55}, {{27.5, top_line(12), z}, 0.55}, {{27.4, high, z}, 0.5}, {{24.8, high, z}, 0.4}}, line);
    // Its front, as it is drawn. For an eye that goes around it, it lies on the front itself, which is steeper and so has longer rows, and its arms have walls.
    const bool is_around = AllAround::is_on();
    constexpr double kTop = kHigh - 0.4, kFirst = 21;
    const double leans = std::atan2(foot[2].y - top[2].y, kTop), longer = is_around ? kTop / std::cos(leans) / (31.6 - kFirst) : 1;
    Modeller seen = is_around ? to.leaning({0, front, kTop}, leans) : as_drawn(to);
    const auto at = [&](double row) { return is_around ? (row - kFirst) * longer : row; };
    if (is_around) {
        to.tapered({0.7, kBack, 7.4, steps + 4, 0}, {3.1, kBack, 7.4, steps + 4, kHigh - 1}, 0.3, side);
        to.tapered({24.6, kBack, 31.3, steps + 4, 0}, {24.6, kBack, 28.9, steps + 4, kHigh - 1}, 0.3, side);
    }
    seen.block({6.1, at(21.2), -0.4}, {25.9, at(31.3), 0.8}, 0.7, front_pale);
    seen.block({7.8, at(22.2), 0.5}, {24.2, at(29.9), 0.9}, 0.1, black);
    for (int row = 0; row < 4; row++) {
        const bool is_between = row % 2 == 1;
        for (int i = 0; i < (is_between ? 4 : 3); i++) {
            const double x = 10.8 + i * 4 - (is_between ? 2 : 0), y = 23.3 + row * 1.5;
            seen.block({x, at(y), 0.7}, {x + 2.4, at(y + 1.2), 1.4}, 0.3, square);
        }
    }
}

// A chest of dark steel. A black horseshoe lies around the pale dish that a rod is held over, and in its front shine five blue lights.
void add_charger(Modeller& to) {
    const Paint iron = painted(PaintBox::kDullSteel, Matter::kSteel, 0.7), casing = painted(PaintBox::kDullSteel, Matter::kSteel, 0.74, 0.6), black{0, 31, Matter::kRough, 0.35, 0.9}, edge{1, 2, Matter::kSteel, 0.8}, white{6, 3, Matter::kSteel, 0.95};
    const Paint dish{12, 14, Matter::kSteel, 0.8}, tread{12, 4, Matter::kSteel, 0.7}, riser{10, 3, Matter::kSteel, 0.4}, blue{9, 23, Matter::kRough, 0.8}, lamp = painted(PaintBox::kPaleGlass, Matter::kFire);
    constexpr double kBack = 1.2, kCore = kHigh - 2.8;
    const double steps = top_line(9.6), corner = top_line(17.4), front = top_line(20.6), before = top_line(22.4);
    // Its parts are plates on a black body. What one sees between them is the horseshoe.
    if (AllAround::is_on()) {
        // Its steps go down to the floor between them, and its flanks have plates as well.
        for (const auto& [from, until] : {std::pair{0.9, kLeft - 1.4}, {kRight + 1.4, 31.1}}) to.block({from, kBack, 0}, {until, before + 1.4, kCore}, 0.4, black);
        to.block({0.9, steps, 0}, {31.1, before + 1.4, kCore}, 0.4, black);
        for (const double x : {0.9, 31.1}) {
            for (const auto& [from, until] : {std::pair{kBack + 0.8, top_line(8.6)}, {top_line(10.4), top_line(16.4)}, {top_line(18), before}}) to.block({x - 0.8, from, 1.4}, {x + 0.8, until, kCore - 1.8}, 0.7, casing);
        }
    } else {
        to.block({0.9, kBack, 0}, {31.1, 30.4, 4}, 0.4, black);
        to.block({0.9, kBack, 3}, {31.1, before + 1.4, kCore}, 0.4, black);
    }
    add_steps(to, steps, tread, riser, black);
    on_both_sides([&](const auto& x) {
        // Its sides are three thick shells behind each other. The last one is the front corner.
        const Sides shell = sides_of(x, 0.5, 3.2), rim = sides_of(x, 0.7, 3), arm = sides_of(x, 5.7, kLeft - 0.9), block = sides_of(x, 5.8, kLeft - 1);
        to.block({shell.from, kBack, kCore - 1.2}, {shell.until, top_line(8.6), kHigh - 0.6}, 0.9, casing);
        to.block({rim.from, kBack + 0.2, kHigh - 1.4}, {rim.until, top_line(3.6), kHigh}, 0.6, edge);
        to.block({shell.from, top_line(10.4), kCore - 1.2}, {shell.until, top_line(16.4), kHigh - 0.6}, 0.9, casing);
        // Beside the steps the part inside of the horseshoe goes on to its back.
        to.block({arm.from, kBack, kCore - 0.6}, {arm.until, steps + 1, kHigh}, 0.7, iron);
        to.block({block.from, kBack + 0.3, kHigh - 0.6}, {block.until, top_line(5.6), kHigh + 0.9}, 0.5, white);
    });
    to.plate({{5.7, steps}, {26.3, steps}, {26.3, corner}, {24.2, front}, {7.8, front}, {5.7, corner}}, {16, 17}, kCore - 0.6, kHigh, 0.9, iron);
    const auto oval_at = [](double in) { return rounded(6.9 + in, top_line(11.2) + in, 25.1 - in, top_line(19) - in, 3.6 - in * 0.6); };
    const Dot middle{16, top_line(15.1)};
    to.plate(oval_at(0), middle, kHigh - 0.4, kHigh + 0.9, 0.6, white);
    to.plate(oval_at(1.3), middle, kHigh + 0.5, kHigh + 0.95, 0.2, dish, -0.7);
    // Its front, as it is drawn: a broad foot whose corners are braced with rods
    Modeller seen = as_statue(to, before + 1.4, 31.8);
    const Outline face = {{5, 23}, {27, 23}, {31, 26}, {31.3, 31.4}, {0.7, 31.4}, {1, 26}};
    on_both_sides([&](const auto& x) {
        const Sides shell = sides_of(x, 0.6, 3.7);
        seen.block({shell.from, 19.2, -3}, {shell.until, 25, -0.4}, 1, casing);
    });
    seen.plate(face, {16, 27}, -0.3, 0.4, 0.7, iron);
    on_both_sides([&](const auto& x) {
        seen.rod({{{x(5.5), 21.2, 0.1}, 0.55}, {{x(5.3), 22.8, 0.5}, 0.6}, {{x(2.3), 25.8, 0.5}, 0.6}, {{x(1.5), 28.8, 0.4}, 0.55}}, edge);
        seen.ball({x(5), 29, 0.6}, {1, 1, 0.7}, edge);
    });
    seen.plate({{5.6, 20.6}, {26.4, 20.6}, {25.3, 26.6}, {6.7, 26.6}}, {16, 24}, -1, 0.7, 0.3, black);
    seen.block({7.9, 22.9, 0.4}, {24.1, 27, 1.4}, 0.4, blue);
    for (int i = 0; i < 5; i++) {
        const double x = 8.95 + i * 3;
        seen.block({x, 23.8, 1.1}, {x + 2.1, 26.1, 1.6}, 0.15, black);
        seen.block({x, 23.8, 1.3}, {x + 2.1, 25.1, 2}, 0.4, lamp);
    }
    seen.block({7.4, 26.9, 0.2}, {24.6, 27.9, 1}, 0.4, edge);
    seen.ball({16, 28.9, 0.5}, {1, 0.7, 0.6}, edge);
    // Notches between its feet
    for (const double x : {3.6, 8.5, 12.5, 16.0, 19.5, 23.5, 28.4}) seen.block({x - 0.5, 30.1, 0}, {x + 0.5, 31.8, 0.6}, 0.1, black);
}

}  // namespace

Model find_station_model(int column) {
    constexpr int kBasin = 28, kKinstone = 32, kCharger = 36;
    return column == kBasin ? add_fairy_basin : column == kKinstone ? add_kinstone_pedestal : column == kCharger ? add_charger : nullptr;
}

}  // namespace beyond
