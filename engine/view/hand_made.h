// The tools with which everything is made that hangs on the walls of the houses (house_things.h, house_trades.h). All places are in pixels from the middle of the crown of a
// wall: to the right, down and out of it.
#pragma once

#include <cmath>
#include <initializer_list>

#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/vector.h"

namespace beyond {

struct HandMade {
    using Paint = Modeller::Paint;
    using Box = PaintBox;
    static constexpr double kPi = 3.14159265358979;

    Modeller& to;
    const bool fine;  // false: fewer faces for the lighter qualities

    static Paint wood(Box::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 1); }
    static Paint cloth(Box::Colour colour, double light = 1) { return painted(colour, Matter::kCloth, light, 0.9); }
    static Paint clay(Box::Colour colour, double light = 1) { return painted(colour, Matter::kClay, light, 0.9); }
    static Paint iron(double light = 1) { return painted(Box::kDarkIron, Matter::kIron, light, 0.9); }
    double edge(double round) const { return fine ? round : 0; }  // On a small screen it would be narrower than a point of that.

    void nail(double x, double y) const { to.rod({{{x, y, -0.5}, 0.42}, {{x, y - 0.2, 2.1}, 0.42}}, iron()); }
    void peg(double x, double y) const { to.rod({{{x, y, 1}, 0.62}, {{x, y - 0.9, 3.6}, 0.5}}, wood(Box::kUmber, 1.1)); }
    // A board with pegs in it
    void pegs(double left, double right, double y, std::initializer_list<double> places) const {
        to.block({left, y - 1.5, 0}, {right, y + 1.5, 1.3}, edge(0.45), wood(Box::kSpice, 0.62));
        for (const double x : places) peg(x, y);
    }
    // One on two brackets, for what stands on it
    void shelf(double half, double y, double deep) const {
        for (const double x : {-half + 3, half - 3}) to.rod({{{x, y + 4.2, 0.4}, 0.5}, {{x, y + 1.4, deep - 1.2}, 0.45}}, wood(Box::kUmber, 1));
        to.block({-half, y, 0}, {half, y + 1.4, deep}, edge(0.4), wood(Box::kSpice, 0.74));
    }
    // What a wheel or a lathe has made: at so many heights over its foot it is so wide, from above to below, and from front to back `flat` of that.
    struct Turn {
        double wide, up;
    };
    void turned(double x, double foot, double z, std::initializer_list<Turn> turns, const Paint& paint, double flat = 0.9) const {
        const int around = fine ? 14 : 7;
        for (const Turn* upper = turns.begin(); upper + 1 < turns.end(); upper++) {
            to.surface(around, 1, paint, [&](double across, double below) {
                const Turn& here = below < 0.5 ? upper[0] : upper[1];
                const double angle = 2 * kPi * across;
                return Vector{x - here.wide * std::sin(angle), foot - here.up, z + here.wide * flat * std::cos(angle)};
            });
        }
    }
    // A flat ring that one sees from before, from its outer edge to its inner one. `bends(angle)` moves the outer one out.
    template <typename Bends>
    void ring(double x, double y, double outer, double z_outer, double inner, double z_inner, const Paint& paint, double tall, Bends&& bends) const {
        to.surface(fine ? 22 : 10, 1, paint, [&](double across, double below) {
            const double angle = 2 * kPi * across, part = below < 0.5 ? inner : outer;
            return Vector{x - part * std::sin(angle), y + part * tall * std::cos(angle), (below < 0.5 ? z_inner : z_outer) + (part > inner ? bends(angle) : 0)};
        });
    }
    void ring(double x, double y, double outer, double z_outer, double inner, double z_inner, const Paint& paint) const {
        ring(x, y, outer, z_outer, inner, z_inner, paint, 1, [](double) { return 0.0; });
    }
    // A cord or a rope along a line, `on(part)` from 0 to 1
    template <typename On>
    void cord(int steps, double thick, const Paint& paint, On&& on) const {
        std::vector<Modeller::Knot> knots;
        const int count = fine ? steps : std::max(steps / 2, 2);
        for (int i = 0; i <= count; i++) knots.push_back({on(static_cast<double>(i) / count), thick});
        to.rod(knots, paint);
    }
    // Cloth that hangs in folds which get deeper on their way down, dark between them. `sides(below)` has where it is on the left and on the right.
    template <typename Sides>
    void hanging(double high, double low, double folds, double deep, const Paint& paint, Sides&& sides, double out = 1.0) const {
        const int columns = std::max(static_cast<int>(folds * (fine ? 9 : 4)), fine ? 8 : 4), rows = fine ? 8 : 4;
        to.lit_surface(columns, rows, paint, false, [&](int column, int row) {
            const double across = static_cast<double>(column) / columns, below = static_cast<double>(row) / rows;
            const Dot here = sides(below);
            const double fold = std::fabs(std::sin(kPi * (0.5 + across * folds + 0.06 * std::sin(below * 5 + 1)))), much = 0.25 + 0.75 * below;
            return Modeller::Lit{{here.x + (here.y - here.x) * across, high + (low - high) * below + (row == rows ? 0.4 * (1 - fold) : 0), out + deep * much * fold}, 1 - 0.5 * much * (1 - fold)};
        });
    }
    // A flat piece of something, so far before the wall
    void piece(double left, double top, double right, double bottom, double z, const Paint& paint) const {
        to.surface(1, 1, paint, [&](double across, double below) { return Vector{left + (right - left) * across, top + (bottom - top) * below, z}; });
    }
    // Four strips of wood around it
    void frame(double left, double top, double right, double bottom, double wide, const Paint& paint) const {
        to.block({left - wide, top - wide, 0}, {right + wide, top, 1.5}, edge(0.35), paint);
        to.block({left - wide, bottom, 0}, {right + wide, bottom + wide, 1.5}, edge(0.35), paint);
        to.block({left - wide, top - 0.2, 0}, {left, bottom + 0.2, 1.3}, edge(0.35), paint);
        to.block({right, top - 0.2, 0}, {right + wide, bottom + 0.2, 1.3}, edge(0.35), paint);
    }
};

}  // namespace beyond
