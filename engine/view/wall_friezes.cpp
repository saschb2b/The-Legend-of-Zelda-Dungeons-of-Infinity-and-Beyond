// The crown of the sewers and of the ruins: blocks between two raised edges, each with a square eye and a boss on either side of it. All of it
// is cut out of the stone, so it is there in every quality.
#include <array>
#include <cmath>

#include "view/chance.h"
#include "view/wall_courses.h"

namespace beyond {

namespace {

constexpr double kWide = 16, kHigh = 7;  // of a block in the game's drawing, in its pixels
constexpr int kAround = 8;

// On the front of a block: to the right of its middle, and over its foot
struct Dot { double x, y; };
struct Ring { std::array<Dot, kAround> dots; double out, open; };

// A rectangle whose corners are cut off
Ring ring(const Dot& middle, double wide, double high, double cut, double out, double open) {
    const double across = wide - cut, up = high - cut;
    const auto at = [&](double x, double y) { return Dot{middle.x + x, middle.y + y}; };
    return {{at(-across, -high), at(across, -high), at(wide, -up), at(wide, up), at(across, high), at(-across, high), at(-wide, up), at(-wide, -up)}, out, open};
}

}  // namespace

void WallCourses::add_eyed(const Run& run, const WallCourse& course, const Place& place, double lit, std::vector<Corner>& corners) const {
    constexpr double kHidden = -0.3;  // what looks away from us so far is never seen
    const double wide = place.to - place.from, slope = std::hypot(run.lean, run.high), ahead = run.high / slope, raised = run.lean / slope;
    Stone::Colour tones[kTones];
    for (int tone = 0; tone < kTones; tone++) tones[tone] = colour_of(run, place.from + wide / 2, tone);

    const auto node = [&](const Dot& dot, double out, double open) {
        const double part = run.risen(course.low + (course.high - course.low) * dot.y / kHigh), along = dot.x / kWide + 0.5, more = (course.out + out) * ahead;
        Node made;
        made.back = run.lean * part - more;
        made.z = run.high * part + (course.out + out) * raised;
        // At the ends of a wall it goes along with what it meets there.
        const double first = place.first ? run.begins(run.other * part - more, made.z) - place.from : 0, last = place.last ? run.ends(run.other * part - more, made.z) - place.to : 0;
        made.along = place.from + wide * along + first * (1 - along) + last * along;
        made.open = open * (run.part == WallPart::kLow ? 0.62 + 0.38 * part : 0.50 + 0.50 * std::sqrt(part));
        made.across = along;
        made.up = 0.5 * dot.y / kHigh;
        return made;
    };
    const auto add_face = [&](Node (&around)[4], int tone) {
        const auto spot = [](const Node& at) { return Vector{at.along, -at.back, at.z}; };
        Vector faces = unit(cross(spot(around[2]) - spot(around[0]), spot(around[3]) - spot(around[1])));
        if (faces.y * ahead + faces.z * raised < 0) faces = faces * -1.0;
        const double south = run.way == kSouth ? faces.y : run.way == kNorth ? -faces.y : faces.x;
        if (south * 0.56 + faces.z * 0.83 < kHidden) return;
        for (Node& at : around) {
            at.normal = faces;
            corners.push_back(corner(run, tones[tone], lit, at, true));
        }
    };
    const auto add_sides = [&](const Ring& low, const Ring& high, int tone, int lost) {
        for (size_t i = 0; i < kAround; i++) {
            const size_t next = (i + 1) % kAround;
            if (static_cast<int>(i / 2) == lost) continue;
            Node around[4] = {node(low.dots[i], low.out, low.open), node(low.dots[next], low.out, low.open), node(high.dots[next], high.out, high.open), node(high.dots[i], high.out, high.open)};
            add_face(around, tone);
        }
    };
    const auto add_front = [&](const Ring& of, int tone) {
        for (size_t i = 1; i + 2 < kAround; i += 2) {
            Node around[4] = {node(of.dots[0], of.out, of.open), node(of.dots[i], of.out, of.open), node(of.dots[i + 1], of.out, of.open), node(of.dots[i + 2], of.out, of.open)};
            add_face(around, tone);
        }
    };
    const auto add_slab = [&](double left, double foot, double right, double top, double soft, double out, int side, int front) {
        const Dot corners_of[4] = {{left, foot}, {right, foot}, {right, top}, {left, top}}, inner[4] = {{left + soft, foot + soft}, {right - soft, foot + soft}, {right - soft, top - soft}, {left + soft, top - soft}};
        for (size_t i = 0; i < 4 && out > 0; i++) {
            const size_t next = (i + 1) % 4;
            Node around[4] = {node(corners_of[i], 0, 0.45), node(corners_of[next], 0, 0.45), node(inner[next], out, 1), node(inner[i], out, 1)};
            add_face(around, side);
        }
        Node around[4] = {node(inner[0], out, 1), node(inner[1], out, 1), node(inner[2], out, 1), node(inner[3], out, 1)};
        add_face(around, front);
    };

    // The ground, which lies in the shade of the edge above
    Node ground[4] = {node({-kWide / 2, 0}, 0, 0.7), node({kWide / 2, 0}, 0, 0.7), node({kWide / 2, kHigh}, 0, 0.25), node({-kWide / 2, kHigh}, 0, 0.25)};
    add_face(ground, 1);
    add_slab(-4.4, 0, 4.4, 1.1, 0.25, 0.9, 1, 2);
    for (const double side : {-1.0, 1.0}) {
        add_slab(side * 4.7 - 0.95, 2.7, side * 4.7 + 0.95, 5.3, 0.4, 0.9, 1, 2);
        add_slab(side * 6.85 - 1.05, 0.1, side * 6.85 + 1.05, kHigh, 0.45, 1.5, 1, 3);
    }
    // Some of the eyes have lost a piece.
    const int lost = chance(place.number, place.seed, 62) < course.cut.broken ? static_cast<int>(chance(place.number, place.seed, 63) * 3.99) : -1;
    const Dot middle{0, 4};
    const Ring foot = ring(middle, 3.2, 2.75, 1.0, 0, 0.5), outer = ring(middle, 2.75, 2.35, 0.9, 1.6, 1), inner = ring(middle, 1.6, 1.3, 0.35, 1.6, 1), bottom = ring(middle, 1.25, 1.0, 0.2, 0.2, 0.4);
    add_sides(foot, outer, 2, lost);
    add_front(bottom, 1);
    add_sides(bottom, inner, 1, lost);
    add_sides(inner, outer, 3, lost);
}

}  // namespace beyond
