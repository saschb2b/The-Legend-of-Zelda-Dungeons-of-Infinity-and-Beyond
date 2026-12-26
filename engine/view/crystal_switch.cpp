#include "view/crystal_switch.h"

#include <cmath>
#include <vector>

#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
constexpr double kPi = 3.14159265358979323846;
constexpr double kX = kSwitchX, kY = kSwitchY;
constexpr double kBall = 5.6, kBallHigh = 7.7;  // half of it, and where its middle is

Paint pixel(double column, double row, Matter::Kind matter, double light = 1, double foot = 0.75) { return {column + 0.5, row + 0.5, matter, light, foot, 0}; }

// A place on the ball, or so far outside of it. It is seen from the south and goes around to the east, and upwards.
Vector on_ball(double around, double up, double out = 0) {
    const double far = (kBall + out) * std::cos(up);
    return {kX + std::sin(around) * far, kY + std::cos(around) * far, kBallHigh + (kBall + out) * std::sin(up)};
}

// Where light comes through it: rings around a place that looks up, one lighter than the one around it, so that it has no edge.
void add_glow(Modeller& to, const Paint& light) {
    const Vector out = unit(Vector{-0.16, 0.42, 0.88}), right = unit(cross(out, {0, 0, 1})), down = cross(out, right);
    const int steps = to.is_fine() ? 4 : 2, pieces = to.is_fine() ? 16 : 8;
    for (int step = 0; step < steps; step++) {
        const double outer = 0.86 - 0.17 * step * 4 / steps, inner = step + 1 < steps ? outer - 0.17 * 4 / steps : 0.0, raised = 0.14;
        Paint paint = light;
        paint.light = paint.foot = 0.62 + 0.38 * (step + 1) / steps;
        to.surface(pieces, 1, paint, [&](double across, double in) {
            const double turn = 2 * kPi * across, far = outer + (inner - outer) * in;
            return Vector{kX, kY, kBallHigh} + unit(out + (right * std::cos(turn) + down * std::sin(turn)) * far) * (kBall + raised);
        });
    }
}

// What shines in it, with a firm edge: an oval on the ball where that looks this way, and half of its size there
void add_gleam(Modeller& to, const Vector& way, double wide, double high, const Paint& paint) {
    const Vector out = unit(way), right = unit(cross(out, {0, 0, 1})), down = cross(out, right);
    to.surface(to.is_fine() ? 12 : 6, 1, paint, [&](double across, double in) {
        const double turn = 2 * kPi * across;
        return Vector{kX, kY, kBallHigh} + unit(out * kBall + (right * (std::cos(turn) * wide) + down * (std::sin(turn) * high)) * (1 - in)) * (kBall + 0.22);
    });
}

}  // namespace

void add_crystal_switch(Modeller& to) {
    const Paint deep = pixel(8, 8, Matter::kCrystal, 0.95, 0.6), light = pixel(7, 5, Matter::kCrystal), white = pixel(3, 3, Matter::kGlaze), gem = pixel(4, 12, Matter::kCrystal);
    const Paint metal = pixel(4, 14, Matter::kSteel), dull = pixel(5, 14, Matter::kSteel), black = painted(PaintBox::kBlack, Matter::kMarble, 1, 0.8);
    const bool fine = to.is_fine();
    // Its foot, and the teeth around it, one light and one dull
    to.turned(kX, kY, {{kSwitchWide, 0}, {kSwitchWide, 1.0}, {6.9, 1.4}}, black);
    const int teeth = fine ? 24 : 12;
    for (int i = 0; i < teeth; i++) {
        to.surface(fine ? 2 : 1, 2, i % 2 ? dull : metal, [&](double across, double above) {
            const double turn = 2 * kPi * (i + 0.5 + (across - 0.5) * 0.9) / teeth, bent = 1 - std::fabs(2 * above - 1), far = 6.9 + 0.5 * bent;
            return Vector{kX - std::sin(turn) * far, kY - std::cos(turn) * far, 2.9 - 1.7 * above};
        });
    }
    // The face goes up to the ball and around it, and three prongs hold that. What is behind the ball comes first, because it hides most of that.
    const auto add_collar = [&](double from, const std::vector<Dot>& rings) {
        const int rows = static_cast<int>(rings.size()) - 1;
        to.surface(fine ? 16 : 8, rows, black, [&](double across, double below) {
            const double turn = from + kPi * across;
            const Dot& ring = rings[static_cast<size_t>(std::lround(below * rows))];
            return Vector{kX + std::sin(turn) * ring.x, kY + std::cos(turn) * ring.x, ring.y};
        });
    };
    const auto add_prong = [&](double around) {
        to.rod({{on_ball(around, -0.15, 0.7), 0.9}, {on_ball(around, 0.1, 0.65), 0.9}, {on_ball(around, 0.4, 0.5), 0.85}, {on_ball(around, 0.75, 0.3), 0.6}, {on_ball(around, 0.98, 0.1), 0.2}}, white);
    };
    add_collar(kPi / 2, {{4.9, 6.2}, {5.2, 6.7}, {5.7, 6.5}, {6.3, 5.6}, {6.9, 4.2}, {7.1, 3.2}, {6.8, 2.8}});
    add_prong(kPi);
    to.ball({kX, kY, kBallHigh}, {kBall, kBall, kBall}, deep);
    add_glow(to, light);
    add_gleam(to, {-0.27, 0.16, 0.95}, 1.35, 0.95, white);
    add_gleam(to, {-0.45, 0.61, 0.65}, 0.5, 0.5, white);
    add_collar(-kPi / 2, {{5.4, 6.6}, {5.7, 6.5}, {6.3, 5.6}, {6.9, 4.2}, {7.1, 3.2}, {6.8, 2.8}});
    // Two horns, two eyes and a nose
    for (const double side : {-1.0, 1.0}) {
        add_prong(side * kPi / 2);
        to.rod({{{kX + side * 6.6, kY + 1.8, 4.6}, 0.8}, {{kX + side * 7.2, kY + 1.9, 5.2}, 0.85}, {{kX + side * 7.6, kY + 2.0, 6.5}, 0.65}, {{kX + side * 7.9, kY + 2.0, 8.6}, 0}}, metal);
        to.ball({kX + side * 3.1, kY + 5.9, 4.3}, {1.35, 0.8, 0.85}, gem);
    }
    to.ball({kX, kY + 6.5, 4.6}, {0.9, 0.7, 1.2}, white);
}

}  // namespace beyond
