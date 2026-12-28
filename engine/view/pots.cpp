#include "view/pots.h"

#include <algorithm>
#include <iterator>

#include "view/pot_paint.h"
#include "view/props.h"
#include "view/thing_shapes.h"

namespace beyond {

namespace {

// The rows of its faces, as places on its line. Up to the first one below its tongues it is raw, up to its lip it shines most, and the lip less than that: the game
// has no light on it.
constexpr double kFine[] = {0, 0.76, 2.2, 3.84, 5.9, 7.5, 9.1, PotLine::kNeck, 12.23, 13.2, PotLine::kTop, 15.4, 17.0, 20.5, 24.3};
constexpr double kCoarse[] = {0, 3.84, 6.9, 9.4, 11.4, 13.2, 15.2, 17.0};

}  // namespace

void add_pot(ShapeMaker& make, const PotForm& form, bool fine) {
    const double* const ways = fine ? kFine : kCoarse;
    const int count = static_cast<int>(fine ? std::size(kFine) : std::size(kCoarse)), sides = fine ? PotForm::kSides : PotForm::kSides / 2;
    struct Knot {
        ShapeMaker::Pin pin;
        ShapeMaker::Vector faces;
    };
    const auto knot = [&](int side, double way, double shown) {
        const double angle = static_cast<double>(side) / sides;
        PotForm::Spot spot = form.at(angle, way);
        if (shown > way) spot.light = form.at(angle, shown).light;
        const PotPaint::Place shows = PotPaint::wall(form.number, angle, shown);
        return Knot{{{kPotX + spot.at.x, kPotY + spot.at.y, spot.at.z}, {Props::kOnCanvas + shows.u, shows.v}, spot.light}, {spot.faces.x, spot.faces.y, spot.faces.z}};
    };
    const auto face = [&](const Knot& a, const Knot& b, const Knot& c, const Knot& d, bool inside) {
        make.panel({a.pin, b.pin, c.pin, d.pin}, {a.faces, b.faces, c.faces, d.faces}, Matter::kClay, inside);
    };
    for (int row = 0; row + 1 < count; row++) {
        const bool inside = ways[row] > PotLine::kTop - 0.01;
        const double low = ways[row], high = ways[row + 1];
        for (int side = 0; side < sides; side++) face(knot(side, high, high), knot(side + 1, high, high), knot(side + 1, low, low), knot(side, low, low), inside);
    }
    // Its foot, and the bottom that one sees through its mouth. That is dark, although the coarse one is not deep.
    constexpr double kDark = 22;
    for (const bool below : {true, false}) {
        const double way = below ? ways[0] : ways[count - 1];
        const auto level = [&](int side) {
            Knot made = knot(side, way, below ? way : std::max(way, kDark));
            made.faces = {0, 0, below ? -1.0 : 1.0};
            return made;
        };
        for (int i = 0; i + 1 < sides / 2; i++) {
            const Knot near[] = {level(i), level(i + 1)}, far[] = {level(sides - 1 - i), level(sides - 2 - i)};
            if (below) face(near[0], near[1], far[1], far[0], true);
            else face(near[1], near[0], far[0], far[1], true);
        }
    }
    make.add_foot(kPotX, kPotY, 6.4, 5.4, true);
}

void add_pot(const SolidPlace& place, const PotForm& form, bool fine, ShapeFaces& to) {
    ShapeMaker make(place, fine ? kFineShapes : kCoarseShapes, to);
    add_pot(make, form, fine);
    make.finish();
}

}  // namespace beyond
