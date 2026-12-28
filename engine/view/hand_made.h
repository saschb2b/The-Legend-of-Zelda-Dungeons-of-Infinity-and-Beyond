// The tools with which things are made that hang on the walls of the houses (house_things.h). All places are in pixels from the middle of the crown of a wall: to the
// right, down and out of it.
#pragma once

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <vector>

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
    static Paint iron(double light = 1) { return painted(Box::kDarkIron, Matter::kIron, light, 0.9); }
    double edge(double round) const { return fine ? round : 0; }  // On a small screen it would be narrower than a point of that.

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
    // A cord or a handle along a line, `on(part)` from 0 to 1
    template <typename On>
    void cord(int steps, double thick, const Paint& paint, On&& on) const {
        std::vector<Modeller::Knot> knots;
        const int count = fine ? steps : std::max(steps / 2, 2);
        for (int i = 0; i <= count; i++) knots.push_back({on(static_cast<double>(i) / count), thick});
        to.rod(knots, paint);
    }
};

}  // namespace beyond
