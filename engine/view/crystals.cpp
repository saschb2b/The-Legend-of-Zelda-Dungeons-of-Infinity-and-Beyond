#include "view/crystals.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/gleams.h"
#include "view/models.h"
#include "view/pieces.h"
#include "view/prop_builder.h"
#include "view/relief.h"
#include "view/rocks.h"

namespace beyond {

namespace {

using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

// Those of the first two rows stand in the upper two of the sheet.
PaintBox::Colour colour_of(const Small& small) {
    const bool upper = small.row < 82;
    switch (small.column) {
        case 119: return upper ? Box::kGarnet : Box::kEmerald;
        case 120: case 121: return upper ? Box::kRuby : Box::kQuartz;
        case 122: case 123: return upper ? Box::kAmethyst : Box::kGarnet;
        case 124: case 125: return upper ? Box::kTopaz : Box::kSapphire;
        default: return upper ? Box::kJade : Box::kOre;
    }
}

void add_point(Modeller& to, const Vector& foot, const Crystal& crystal, const Vector& slope) {
    const bool exposed = slope.x != 0 || slope.y != 0;
    // Where several points share a ledge their feet narrow into the rock.
    const double taper = exposed ? 0.40 : 0.14;
    const double radius = crystal.radius, shoulder = crystal.high * crystal.shoulder;
    const auto lean = [&](double z) { return Vector{foot.x + crystal.lean_x * z / crystal.high, foot.y + crystal.lean_y * z / crystal.high, foot.z + z}; };
    const auto around = [&](double angle, double z, double wide) {
        const Vector middle = lean(z);
        const Vector out{std::cos(angle) * wide, std::sin(angle) * wide * 0.9, 0};
        return Vector{middle.x + out.x, middle.y + out.y, middle.z + (exposed ? (1 - z / shoulder) * (dot(out, slope) - radius * 0.15) : 0)};
    };
    // Its point does not lie over its middle.
    Vector point = lean(crystal.high);
    point.x += radius * 0.30;
    // Only an eye that goes around it sees those behind. The middle one is the last, so it lies over the edges of the other two. One is in the light and one in the shade.
    for (const int side : {3, 2, -2, -1, 1, 0}) {
        if (std::abs(side) > 1 && !AllAround::is_on()) continue;
        const double from = kPi * (0.5 - side / 3.0) + kPi / 6 + crystal.turned, till = from - kPi / 3;
        const Modeller::Paint paint = painted(crystal.colour, Matter::kCrystal, side ? (side < 0 ? 0.92 : 0.34) : 0.60, 0.5);
        to.surface(1, to.is_fine() && !exposed ? 2 : 1, paint, [&](double across, double below) { return around(across < 0.5 ? from : till, shoulder * (1 - below), radius * (1 - taper * below)); });
        const Modeller::Paint tip = painted(side < 0 ? crystal.tip : crystal.colour, Matter::kCrystal, side ? (side < 0 ? 1.0 : 0.50) : 0.82, 0.8);
        to.surface(1, 1, tip, [&](double across, double below) { return below < 0.5 ? point : around(across < 0.5 ? from : till, shoulder, radius); });
    }
    if (exposed) {
        // The rock covers only part of the hexagon. Join opposite corners to close it in two faces.
        const auto base = [&](int corner) { return around(kPi * (2 - corner) / 3 + crystal.turned, 0, radius * (1 - taper)); };
        for (const int first : {0, 3}) {
            to.surface(1, 1, painted(crystal.colour, Matter::kCrystal, 0.34), [&](double across, double below) {
                return base(first + (below == 0 ? (across == 0 ? 0 : 1) : (across == 0 ? 3 : 2)));
            });
        }
    }
    if (!to.is_fine() || radius < 1.3) return;
    // The edge between its light side and the middle one. It is as narrow as a cut one, so a lamp shows on it.
    const double edge = kPi * (0.5 + 1 / 6.0) + crystal.turned;
    to.surface(1, 1, painted(crystal.colour, Matter::kCrystal, 0.92, 0.3), [&](double across, double below) {
        const Vector at = around(edge, shoulder * (1 - 0.8 * below), radius * (1.02 - (exposed ? taper * 0.8 : 0.11) * below));
        return Vector{at.x + (across - 0.5) * 0.34, at.y + 0.05, at.z};
    });
}

}  // namespace

void add_crystal(Modeller& to, const Vector& foot, const Crystal& crystal) {
    add_point(to, foot, crystal, {});
}

void add_small_crystal(Modeller& to, const Small& small, int seed) {
    const auto own = [&](int which) { return chance(seed, which, 231); };
    const double wide = small.right - small.left, high = small.bottom - small.top, radius = wide * 0.36;
    const PaintBox::Colour colour = colour_of(small);
    const double lean = (own(0) - 0.5) * 2.4;
    if (wide > 8) {
        // Many of them have come up together.
        const int count = to.is_fine() ? 9 : 5;
        for (int i = 0; i < count; i++) {
            const double side = (i * 2.4 - 1.2 * (count - 1)) / count, row = i % 3 - 1.0, size = 0.7 + 0.5 * own(i + 3);
            add_crystal(to, {side * wide * 0.36, (row - 1.4) * 2.2, 0}, {1.7 * size, 7.4 * size, side * 2, row * 0.6, colour});
        }
        return;
    }
    if (to.is_fine() && wide > 3) {
        add_crystal(to, {-radius * 1.05, -radius * 0.9, 0}, {radius * 0.55, high * 0.62, -1.4, -0.4, colour});
        if (own(1) < 0.6) add_crystal(to, {radius * 1.1, -radius * 0.7, 0}, {radius * 0.48, high * 0.50, 1.3, -0.2, colour});
    }
    add_crystal(to, {0, -radius * 0.8, 0}, {radius, high * 1.25, lean, -0.6, colour});
    if (to.is_fine() && wide > 4) add_crystal(to, {radius * (own(2) < 0.5 ? -0.9 : 0.9), radius * 0.2, 0}, {radius * 0.42, high * 0.42, own(2) < 0.5 ? -1.2 : 1.2, 0.8, colour});
}

void add_grown_crystals(Modeller& to, const Small& small, const Vector& along, const Vector& facing, int seed) {
    const auto own = [&](int which) { return chance(seed, which, 233); };
    const double wide = small.right - small.left, high = 3.8 + 1.30 * (small.bottom - small.top), radius = std::min(1.2 + 0.18 * wide, 2.4);
    const PaintBox::Colour colour = colour_of(small);
    // Seen from above, one that came towards the viewer would show nothing but its point, so all of them go up more than out.
    const auto grow = [&](double aside, double out, double size, double thick, double lean) {
        const Vector from = along * (aside * radius) + facing * out, to_point = along * (lean * high * size) + facing * (0.10 * high * size);
        const Vector slope = AllAround::is_on() ? facing * 0.25 + along * (0.18 * aside) : Vector{};
        add_point(to, {from.x, from.y, from.z - 1.5}, {radius * thick, high * size + 1.5, to_point.x, to_point.y, colour, 0.5 * (own(static_cast<int>(aside * 7) + 20) - 0.5)}, slope);
    };
    // The rock that holds them stands out a little.
    const auto bump = [&](double aside, double out, double down, double size, int which) {
        const Vector middle = along * aside + facing * out;
        add_wall_rock(to, facing, {middle.x, middle.y, middle.z - down}, {size * (0.5 + 0.7 * std::fabs(along.x)), size * (0.5 + 0.7 * std::fabs(along.y)), size * 1.3},
                      painted(Box::kUmber, Matter::kRough, 0.95, 0.6), seed + which);
    };
    // One is by far the tallest. A few small ones lean away from it, so that the game's three stones are still three.
    const double hand = own(5) < 0.5 ? -1 : 1;
    if (to.is_fine()) bump(-1.5 * radius, 0.4, 2.0, radius * 0.9, 0);
    grow(1.05 * hand, 0.4, 0.46 + 0.16 * own(8), 0.68, hand * (0.16 + 0.20 * own(4)));
    grow(-0.10 * hand, 0.7, 1, 1, hand * (0.10 - 0.22 * own(3)));
    if (to.is_fine() && own(1) < 0.7) grow(-1.0 * hand, 1.0, 0.36 + 0.16 * own(9), 0.56, -hand * (0.14 + 0.22 * own(7)));
    bump(-radius * 0.95, 1.5, 2.2, radius * 0.86, 1);
    bump(radius * 0.85, 1.7, 2.4, radius * 0.95, 2);
}

void add_rock_crystals(PropBuilder& to, const std::vector<RockCrystal>& crystals, const Relief& relief, double x, double y) {
    std::vector<Corner> gleams[2];
    for (const RockCrystal& crystal : crystals) {
        const Small& small = *crystal.small;
        const double middle = (small.left + small.right) / 2.0, u = x + crystal.column * kTile + (crystal.mirrored ? kTile - middle : middle),
                     v = y + crystal.row * kTile + small.bottom - 1;
        Walls::Place foot, beside, above;
        if (!relief.find_place(u, v, crystal.lower, foot)) foot = {u, v, crystal.lower ? kLowerFloor : 0};
        // The surface around it, by the places a little further to the east and to the north. Nobody sees one that faces away.
        Vector along{1, 0, 0}, facing{0, 1, 0};
        if (relief.find_place(u + 1.5, v, crystal.lower, beside) && relief.find_place(u, v - 1.5, crystal.lower, above)) {
            const Vector here{foot.x, foot.y, foot.z}, right = Vector{beside.x, beside.y, beside.z} - here, up = Vector{above.x, above.y, above.z} - here;
            Vector out = unit(cross(right, up));
            if (out.y * 0.559 + out.z * 0.829 < 0) out = out * -1;
            if (length(right) > 0.2 && length(up) > 0.2 && std::hypot(out.x, out.y) > 0.3) {
                const double flat = std::hypot(out.x, out.y);
                facing = {out.x / flat, out.y / flat, 0};
                along = {facing.y, -facing.x, 0};
            }
        }
        // Their light lies on the rock around them, flat on the wall behind them.
        const double wide = 9.0 + 1.1 * (small.right - small.left), high = 12.0 + 1.4 * (small.bottom - small.top);
        add_gleam(gleams[crystal.lower], Vector{foot.x, foot.y, foot.z + 0.45 * high} + facing * 0.3, along * wide, facing * (-0.22 * high) + Vector{0, 0, high}, colour_of(small), 0.16);
        std::vector<Corner> corners;
        Modeller model(space_on_floor(foot.x, foot.y, foot.z, 0, 0), to.is_fine(), corners);
        add_grown_crystals(model, small, along, facing, static_cast<int>(chance(static_cast<int>(u), static_cast<int>(v), 234) * 4096));
        to.add_body({crystal.lower ? Props::kHungLower : Props::kHungUpper, to.row_of(v), PropBuilder::kBodyTurn, v, u}, corners);
    }
    // All of that comes before the first of them, or it would lie over those that stand behind.
    for (const bool lower : {true, false}) to.add_body({lower ? Props::kHungLower : Props::kHungUpper, 0, PropBuilder::kSideTurn, 0, 0}, gleams[lower]);
}

}  // namespace beyond
