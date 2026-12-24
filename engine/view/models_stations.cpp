// The two pedestals that Link climbs from behind: that of a Kinstone, and the machine that charges rods.
#include <algorithm>

#include "view/models.h"
#include "view/models_parts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kHigh = 13.2;             // where whatever lies on them has its place (kPieceTable)
constexpr double kLeft = 8.2, kRight = 23.8;  // between them are the steps

// Three of them behind it, the highest one last. They are flat, so that one sees from the front that there are some.
void add_steps(Modeller& to, double front, const Paint& tread) {
    constexpr int kSteps = 3;
    constexpr double kBack = 0.8, kRise = 1.5;
    const double deep = (front - kBack) / kSteps;
    for (int i = 0; i < kSteps; i++) {
        const double far = kBack + i * deep;
        to.block({kLeft, far, 0}, {kRight, far + deep + 0.4, kHigh - 0.4 - (kSteps - i) * kRise + 0.6}, 0.6, tread);
    }
}

// The same on the left and on the right
template <typename Add>
void on_both_sides(Add&& add) {
    for (const bool right : {false, true}) add([right](double x) { return right ? 32 - x : x; }, right);
}

void add_kinstone_pedestal(Modeller& to) {
    const Paint pale{12, 12, Matter::kStone, 0.8}, mid{1, 10, Matter::kStone}, shade{1, 10, Matter::kStone, 0.8}, tread{1, 10, Matter::kStone, 0.7}, black{0, 10};
    constexpr double kBack = 10;
    add_steps(to, kBack, tread);
    // Two arms beside the steps, and before them the block that carries it
    on_both_sides([&](const auto& x, bool) {
        const double from = std::min(x(0.8), x(kLeft)), until = std::max(x(0.8), x(kLeft));
        to.block({from, 1.2, 0}, {until, 13, kHigh - 2}, 1.4, shade);
        to.block({from + 0.6, 1.8, kHigh - 2.4}, {until - 0.6, 13, kHigh}, 0.8, mid);
    });
    const Outline foot = {{0.6, kBack}, {31.4, kBack}, {31.4, 25}, {25.4, 31.2}, {6.6, 31.2}, {0.6, 25}},
                  top = {{1.4, kBack}, {30.6, kBack}, {30.6, 23.6}, {24.8, 29.4}, {7.2, 29.4}, {1.4, 23.6}};
    to.plate(foot, {16, 19}, 0, kHigh - 2, 1.4, shade);
    to.plate(top, {16, 19}, kHigh - 2.4, kHigh, 0.8, mid);
    // A raised edge around the place where it lies
    to.rod({{{4.6, 4.4, kHigh}, 0.34}, {{4.6, 19, kHigh}, 0.42}, {{7.6, 22, kHigh}, 0.42}, {{24.4, 22, kHigh}, 0.42}, {{27.4, 19, kHigh}, 0.42}, {{27.4, 4.4, kHigh}, 0.34}}, pale);
    // The grille in its front
    Modeller front = to.upright({0, 31, kHigh - 2.6});
    front.block({8, 1, -0.6}, {24, 9.4, 0.5}, 0.4, mid);
    front.block({9, 2, 0.2}, {23, 8.4, 0.6}, 0.1, black);
    for (double x = 10.4; x < 23; x += 2.8) front.rod({{{x, 1.8, 0.7}, 0.45}, {{x, 8.6, 0.7}, 0.45}}, shade);
    front.rod({{{9, 5.2, 0.9}, 0.4}, {{23, 5.2, 0.9}, 0.4}}, shade);
}

void add_charger(Modeller& to) {
    const Paint pale{12, 13, Matter::kIron, 0.9}, plate{10, 3, Matter::kIron, 0.9}, grey{2, 2, Matter::kIron, 0.62}, iron{2, 5, Matter::kIron, 0.9}, tread{10, 3, Matter::kIron, 0.75}, black{0, 31, Matter::kIron},
        lamp{9, 24, Matter::kLamp}, ring{8, 23, Matter::kIron};
    constexpr double kBack = 10;
    add_steps(to, kBack, tread);
    to.block({0.6, 9, 0}, {31.4, 31.4, 3}, 1, iron);
    on_both_sides([&](const auto& x, bool) {
        const double from = std::min(x(4.6), x(kLeft)), until = std::max(x(4.6), x(kLeft));
        to.block({from, 1.6, 0}, {until, 14, kHigh - 0.4}, 1.2, iron);
        to.block({from + 0.4, 2, kHigh - 1}, {until - 0.4, 9, kHigh + 0.4}, 0.7, pale);
        // A pipe that comes out of its front and goes in at its back
        to.rod({{{x(2.4), 2.6, 1.8}, 1.7}, {{x(2.4), 2.8, 7}, 1.9}, {{x(2.4), 5.4, 10}, 1.9}, {{x(2.4), 14, 10.6}, 1.9}, {{x(2.4), 23, 9.4}, 1.9}, {{x(2.4), 27, 6}, 1.9}, {{x(2.8), 27.8, 1.8}, 1.7}}, grey);
        for (const double y : {8.0, 19.0}) to.block({x(2.4) - 2.3, y, 7}, {x(2.4) + 2.3, y + 1.8, 12.8}, 1, iron);
    });
    to.block({4.4, kBack, 0}, {27.6, 30, kHigh - 0.6}, 1.4, iron);
    // The dish that a rod is held over
    to.plate(rounded(6.2, 10.6, 25.8, 20.4, 4.4), {16, 15.5}, kHigh - 1, kHigh + 0.2, 0.6, pale);
    to.plate(rounded(7.4, 11.6, 24.6, 19.4, 3.8), {16, 15.5}, kHigh, kHigh + 0.4, 0.3, plate, -0.6);
    Modeller front = to.upright({0, 29.8, kHigh - 2});
    front.block({7, 1, -0.6}, {25, 8.8, 0.6}, 0.6, grey);
    front.block({8, 2, 0.3}, {24, 7.8, 0.7}, 0.1, black);
    for (int i = 0; i < 5; i++) {
        const double x = 9.8 + i * 3.1;
        front.ball({x, 4.9, 0.7}, {1.45, 2.2, 0.8}, ring);
        front.ball({x, 4.9, 1.1}, {0.95, 1.6, 0.8}, lamp);
    }
}

}  // namespace

Model find_station_model(int column) {
    constexpr int kKinstone = 32, kCharger = 36;
    return column == kKinstone ? add_kinstone_pedestal : column == kCharger ? add_charger : nullptr;
}

}  // namespace beyond
