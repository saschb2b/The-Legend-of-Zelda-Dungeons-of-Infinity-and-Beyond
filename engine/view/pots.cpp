#include "view/pots.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/paint_box.h"
#include "view/painted_shaders.h"
#include "view/props.h"
#include "view/thing_shapes.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;

// The rows of its faces, as places on its line. A field that has an end between two of them has the colour of the middle.
constexpr double kFine[] = {0, 1.9, 3.55, PotLine::kTeeth, PotLine::kGaps, PotLine::kBelt, PotLine::kLip, 11.9, 13.1, PotLine::kTop, PotLine::kMouth, 16.8, PotLine::kBlack, 21.4, 25.4};
constexpr double kCoarse[] = {0, 3.6, 6.2, PotLine::kBelt, PotLine::kLip, 12.8, PotLine::kMouth, PotLine::kBlack};

PaintBox::Colour colour_at(double way) {
    return way < (PotLine::kTeeth + PotLine::kGaps) / 2 ? PaintBox::kPotBelly : way < PotLine::kBelt ? PaintBox::kPotBelt : way < PotLine::kLip ? PaintBox::kPotNeck : way < PotLine::kMouth ? PaintBox::kPotGold : PaintBox::kPotInside;
}

}  // namespace

ShapeMaker::Spot in_colour(const ShapeMaker& make, PaintBox::Colour colour) {
    const Modeller::Paint paint = painted(colour, Matter::kClay);
    return make.on_canvas(paint.column, paint.row + Modeller::kPlain);
}

void add_pot(ShapeMaker& make, const PotForm& form, bool fine) {
    const double* const ways = fine ? kFine : kCoarse;
    const int count = static_cast<int>(fine ? std::size(kFine) : std::size(kCoarse)), sides = fine ? PotForm::kSides : PotForm::kSides / 2;
    struct Knot {
        ShapeMaker::Pin pin;
        ShapeMaker::Vector faces;
    };
    const auto knot = [&](int side, double way, double middle) {
        const PotForm::Spot spot = form.at(static_cast<double>(side) / sides, way);
        return Knot{{{kPotX + spot.at.x, kPotY + spot.at.y, spot.at.z}, in_colour(make, colour_at(middle)), spot.light}, {spot.faces.x, spot.faces.y, spot.faces.z}};
    };
    const auto face = [&](const Knot& a, const Knot& b, const Knot& c, const Knot& d, bool inside) {
        make.panel({a.pin, b.pin, c.pin, d.pin}, {a.faces, b.faces, c.faces, d.faces}, Matter::kClay, inside);
    };
    for (int row = 0; row + 1 < count; row++) {
        const bool inside = ways[row] > PotLine::kTop - 0.01;
        const double low = ways[row], high = ways[row + 1], middle = (low + high) / 2;
        for (int side = 0; side < sides; side++) face(knot(side, high, middle), knot(side + 1, high, middle), knot(side + 1, low, middle), knot(side, low, middle), inside);
    }
    // Its foot, and the bottom that one sees through its mouth. That is dark, although the coarse one is not deep.
    for (const bool below : {true, false}) {
        const double way = below ? ways[0] : ways[count - 1];
        const auto level = [&](int side) {
            Knot made = knot(side, way, way);
            made.faces = {0, 0, below ? -1.0 : 1.0};
            if (!below) made.pin.light = 0;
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

std::vector<Corner> paint_pot(const Vector& to_eye, double strays, bool fine) {
    // Its rows: up its ball to its neck, over its lip, and down into its mouth. There it is a straight hole, as one sees no more of it anyway.
    // Near to its outline the shader moves them to it, and there has to be one wherever that is. So from each to the next it turns as much, about 24 and 36 degrees.
    constexpr double kBallFine[] = {0, 2.65, 4.10, 5.40, 7.05, 8.60, 9.96}, kLipFine[] = {9.96, 11.50, 12.05, 12.65, 13.25, 14.10, 15.10, 15.84};
    constexpr double kBallCoarse[] = {0, 3.90, 6.65, PotLine::kBelt}, kLipCoarse[] = {PotLine::kBelt, 12.20, 13.35, 15.84};
    const int whole = fine ? PaintedPart::kWhole : PaintedPart::kFewRows;
    struct Rung {
        double wide, high, out, up, way;
    };
    struct Face {
        Corner corners[4];
        double near, facing;
    };
    const auto at = [](double way) {
        const PotLine::Spot spot = PotLine::at(way);
        return Rung{spot.wide, spot.high, spot.out, spot.up, way};
    };
    const bool is_around = length(to_eye) == 0;
    const Vector eye = is_around ? Vector{0, 0, 1} : unit(to_eye);
    std::vector<Corner> all;
    std::vector<Face> faces;
    const auto corner = [whole](const Rung& rung, double eighth) {
        const double to = eighth * kPi / 4, across = std::sin(to), down = std::cos(to);
        const auto part = [](double value) { return static_cast<uint32_t>(std::lround(127.5 + 127.5 * value)); };
        const uint32_t faces_there = part(across * rung.out) | part(down * rung.out) << 8 | part(rung.up) << 16;
        return Corner{static_cast<float>(kPotX + across * rung.wide), static_cast<float>(kPotY + down * rung.wide), static_cast<float>(rung.high),
                      faces_there | static_cast<uint32_t>(PaintedPart::alpha(PaintedPart::kWall, whole)) << 24, static_cast<float>(eighth), static_cast<float>(rung.way)};
    };
    // Between two of them, the lower one of the outside first
    const auto band = [&](const Rung& low, const Rung& high, int sides) {
        for (int side = 0; side < sides; side++) {
            const double left = 8.0 * side / sides, right = 8.0 * (side + 1) / sides, middle = (left + right) / 2 * kPi / 4;
            Face& face = faces.emplace_back(Face{{corner(high, left), corner(high, right), corner(low, left), corner(low, right)}, 0, 1});
            if (is_around) continue;
            const Vector out = unit(Vector{std::sin(middle) * (high.high - low.high), std::cos(middle) * (high.high - low.high), low.wide - high.wide});
            const double wide = (low.wide + high.wide) / 2;
            face.near = dot(Vector{std::sin(middle) * wide, std::cos(middle) * wide, (low.high + high.high) / 2}, eye);
            face.facing = dot(out, eye);
        }
    };
    // The furthest first
    const auto put = [&] {
        std::stable_sort(faces.begin(), faces.end(), [](const Face& a, const Face& b) { return a.near < b.near; });
        for (const Face& face : faces) {
            if (face.facing > -strays) all.insert(all.end(), std::begin(face.corners), std::end(face.corners));
        }
        faces.clear();
    };
    const int sides = fine ? 24 : 12, inside = fine ? 14 : 5;
    const auto add_ball = [&] {
        const double* const ways = fine ? kBallFine : kBallCoarse;
        const size_t count = fine ? std::size(kBallFine) : std::size(kBallCoarse);
        for (size_t i = 0; i + 1 < count; i++) band(at(ways[i]), at(ways[i + 1]), sides);
        put();
    };
    const auto add_lip = [&] {
        // Its upper end is hidden below the gold, which has more corners.
        const Rung from{fine ? 2.40 : 2.9, 9.60, -1, 0, PotLine::kMouth + 0.3}, to{2.35, 6.10, -1, 0, PotLine::kBlack};
        band(from, to, inside);
        const Rung bottom{to.wide, to.high, 0, 1, PotLine::kBlack + 3}, middle{0, to.high, 0, 1, PotLine::kBlack + 3};
        for (int side = 0; side < inside; side += 2) {
            const double part = 8.0 / inside;
            const Corner end = corner(middle, part * side);
            faces.push_back(Face{{end, corner(bottom, part * std::min(side + 2, inside)), corner(bottom, part * side), corner(bottom, part * (side + 1))}, -100, eye.z});
        }
        put();
        const double* const ways = fine ? kLipFine : kLipCoarse;
        const size_t count = fine ? std::size(kLipFine) : std::size(kLipCoarse);
        for (size_t i = 0; i + 1 < count; i++) band(at(ways[i]), at(ways[i + 1]), sides);
        put();
    };
    if (eye.z < 0) add_lip(), add_ball();
    else add_ball(), add_lip();
    // Its foot, for whom it shows that
    if (is_around || eye.z < 0) {
        const Rung foot = at(0);  // It faces as the edge of the ball does there, so both move the same way.
        for (int side = 0; side + 2 < sides; side += 2) {
            const double part = 8.0 / sides;
            faces.push_back(Face{{corner(foot, 0), corner(foot, part * (side + 1)), corner(foot, part * std::min(side + 3, sides)), corner(foot, part * (side + 2))}, 0, 1});
        }
        put();
    }
    return all;
}

}  // namespace beyond
