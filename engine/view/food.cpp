#include "view/food.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace beyond::food {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

double mix(double a, double b, double t) { return a + (b - a) * t; }

// A place of a square net that is pressed into a round (C. Fong, Analytical Methods for Squaring the Disc, 2014: the elliptical grid mapping), and the
// square of its way from the middle. The rim is at 1. With `box` it stays more of a square.
struct Spread {
    double x, y, far;
};
Spread spread(double across, double below, double box = 0) {
    const double u = across * 2 - 1, v = below * 2 - 1;
    return {u * mix(std::sqrt(1 - v * v / 2), 1, box), v * mix(std::sqrt(1 - u * u / 2), 1, box), u * u + v * v - u * u * v * v};
}

// What is level is as light as the top of a shape and not as its foot (Modeller::light_of).
Paint level(Paint paint) {
    paint.foot = 1;
    return paint;
}

void add_disc(Modeller& to, const Vector& middle, double wide, double deep, const Paint& paint, int net) {
    to.surface(net, net, level(paint), [&](double across, double below) {
        const Spread on = spread(across, below);
        return Vector{middle.x + on.x * wide, middle.y + on.y * deep, middle.z};
    });
}

// What is round has so many corners. They begin beside the north, and each has its like on the other side.
constexpr int kFarSides = 10;
int sides_of(const Modeller& to, double radius) { return !to.is_fine() ? kFarSides : radius > 2.6 ? 20 : 12; }
double angle_of(int sides, double number) { return 2 * kPi * (number + 0.5) / sides - kPi / 2; }

struct Level {
    double part, z;
};
// Upright or slanting, all the way around: from the upper line to the lower one
void add_ring(Modeller& to, const Vector& foot, double radius, double flat, const Level& upper, const Level& lower, const Paint& paint) {
    const int sides = sides_of(to, radius);
    to.shell(sides, 1, paint, [&](double across, double below) {
        const double angle = angle_of(sides, -across * sides), far = radius * mix(upper.part, lower.part, below);
        return Vector{foot.x + std::cos(angle) * far, foot.y + std::sin(angle) * far * flat, foot.z + mix(upper.z, lower.z, below)};
    });
}
// The same seen from the middle
void add_hollow(Modeller& to, const Vector& foot, double radius, double flat, const Level& upper, const Level& lower, const Paint& paint) {
    const int sides = sides_of(to, radius);
    to.shell(sides, 1, paint, [&](double across, double below) {
        const double angle = angle_of(sides, across * sides), far = radius * mix(upper.part, lower.part, below);
        return Vector{foot.x + std::cos(angle) * far, foot.y + std::sin(angle) * far * flat, foot.z + mix(upper.z, lower.z, below)};
    });
}
// Level, with the corners of the wall that it ends at
void add_flat(Modeller& to, const Vector& middle, double radius, double flat, int sides, const Paint& paint) {
    const int rows = sides / 2 - 1;
    to.surface(1, rows, level(paint), [&](double across, double below) {
        const double row = below * rows, angle = angle_of(sides, across > 0.5 ? row : sides - 1 - row);
        return Vector{middle.x + std::cos(angle) * radius, middle.y + std::sin(angle) * radius * flat, middle.z};
    });
}
// The same without what is closer to its middle than `inner`, from one angle to another
void add_flat_ring(Modeller& to, const Vector& middle, double outer, double inner, double flat, double from, double till, int steps, const Paint& paint) {
    to.surface(steps, 1, level(paint), [&](double across, double below) {
        const double angle = mix(from, till, across), far = mix(outer, inner, below);
        return Vector{middle.x + std::cos(angle) * far, middle.y + std::sin(angle) * far * flat, middle.z};
    });
}

void add_leaf(Modeller& to, const Vector& at, double turn, double size, double lift, const Paint& paint) {
    const Vector along{std::cos(turn), std::sin(turn), 0}, aside{along.y, -along.x, 0};
    const double half = 0.34 * size;
    if (!to.is_fine()) {
        to.surface(1, 1, paint, [&](double across, double below) {
            const double far = across + below - 1, side = across - below;  // its tip, both sides, its root
            return at + along * (-far * size * 0.62) + aside * (side * half * 1.25) + Vector{0, 0, lift * (1 - far * far)};
        });
        return;
    }
    to.surface(1, 2, paint, [&](double across, double below) {
        const double wide = below < 0.25 ? 0.22 : below > 0.75 ? 0.30 : 1;
        return at + along * ((below - 0.5) * size) + aside * ((across * 2 - 1) * half * wide) + Vector{0, 0, below < 0.25 || below > 0.75 ? 0 : lift};
    });
}

// A round slice that leans in the sauce and shows its face
void add_coin(Modeller& to, const Vector& at, double radius, double high, const Dot& lean, const Paint& side, const Paint& face, const Paint& core) {
    const Vector out = unit({lean.x, lean.y, 1}), right = unit(cross({0, 1, 0}, out)), down = cross(out, right);
    Modeller on = to.set(at, right, down, out);
    if (!to.is_fine()) return add_disc(on, {0, 0, 0.1}, radius * 0.95, radius * 0.95, face, 2);
    constexpr int kSides = 12;
    add_ring(on, {0, 0, 0}, radius, 1, {0.94, high}, {1, 0}, side);
    add_flat_ring(on, {0, 0, high}, radius * 0.94, radius * 0.40, 1, angle_of(kSides, 0), angle_of(kSides, kSides), kSides, face);
    add_flat(on, {0, 0, high}, radius * 0.40, 1, kSides, core);
}

// Bent a little, with one half of it above the sauce. Fire has drawn dark lines across it.
void add_sausage(Modeller& to, const Vector& at, double turn, double size, const Paint& paint, const Paint& seared) {
    const Vector along{std::cos(turn), std::sin(turn), 0}, aside{-along.y, along.x, 0};
    const double half = 3.1 * size, thick = 1.12 * size;
    const auto place = [&](double t, double around, double much) {
        const double far = t * 2 - 1, r = thick * std::sqrt(std::max(1 - std::pow(std::fabs(far), 5), 0.05)) * much, angle = kPi * around;
        return at + along * (far * half) + aside * (0.55 * size * (1 - far * far) - std::cos(angle) * r) + Vector{0, 0, std::sin(angle) * r * 0.95};
    };
    const bool fine = to.is_fine();
    to.shell(fine ? 7 : 4, fine ? 4 : 2, paint, [&](double across, double below) { return place(across, below, 1); });
    if (!fine) return;
    for (const double from : {0.22, 0.44, 0.66}) to.surface(1, 2, seared, [&](double across, double below) { return place(from + 0.075 * across + 0.05 * below, 0.24 + 0.46 * below, 1.02); });
}

void add_onion(Modeller& to, const Vector& at, double turn, double size, const Paint& paint) {
    const int sides = to.is_fine() ? 10 : 7;
    const double radius = 1.35 * size, thick = 0.42 * size;
    to.surface(sides, to.is_fine() ? 2 : 1, paint, [&](double across, double below) {
        const double angle = 2 * kPi * across + turn, far = radius - thick * below, up = 0.32 * size * (below > 0.25 && below < 0.75 ? 1 : 0.35);
        return at + Vector{std::cos(angle) * far, std::sin(angle) * far * 0.9, up};
    });
}

// One or two lines that lie on each other: a rasher in waves, and the fat in it
void add_bacon(Modeller& to, const Vector& at, double turn, double size, const Paint& meat, const Paint& fat) {
    const Vector along{std::cos(turn), std::sin(turn), 0}, aside{-along.y, along.x, 0};
    const int steps = to.is_fine() ? 8 : 3;
    const auto strip = [&](double from, double till, double up, const Paint& paint) {
        to.surface(steps, 1, paint, [&](double across, double below) {
            return at + along * ((across * 2 - 1) * 2.9 * size) + aside * mix(from, till, below) + Vector{0, 0, up + 0.35 + 0.3 * std::sin(across * 3 * 2 * kPi)};
        });
    };
    strip(-0.95 * size, 0.95 * size, 0, meat);
    strip(-0.28 * size, 0.18 * size, 0.04, fat);
    if (to.is_fine()) strip(0.62 * size, 0.97 * size, 0.04, fat);
}

void add_morsel(Modeller& to, const Vector& at, const Morsel& own, int number) {
    const double size = own.size, turn = own.turn * kPi / 180, light = 0.94 + 0.05 * (number * 5 % 4);
    const auto of = [&](PaintBox::Colour colour, Matter::Kind matter = Matter::kGlaze, double foot = 0.5) { return painted(colour, matter, light, foot); };
    const auto lump = [&](const Vector& half, double box, const Paint& paint) { add_lump(to, at, half * size, turn, box, paint); };
    const auto beside = [&](double along, double aside, double up = 0) { return at + Vector{(std::cos(turn) * along - std::sin(turn) * aside) * size, (std::sin(turn) * along + std::cos(turn) * aside) * size, up}; };
    switch (own.kind) {
        case Kind::kMeat: return lump({1.6, 1.25, 1.2}, 0.55, of(tone::kRoast));
        case Kind::kPotato: return lump({1.35, 1.12, 0.95}, 0.8, of(tone::kPotato, Matter::kClay, 0.72));
        case Kind::kCarrot: {
            constexpr double kLeans = 0.32;  // on its lower edge
            return add_coin(to, at + Vector{0, 0, 1.3 * size * kLeans - 0.08}, 1.3 * size, 0.7 * size, {std::cos(turn) * kLeans, std::sin(turn) * kLeans}, of(tone::kCarrotSkin, Matter::kFigure), of(tone::kCarrot, Matter::kFigure), of(tone::kCarrotCore, Matter::kFigure));
        }
        case Kind::kBean: return lump({1.05, 0.7, 0.62}, 0.1, of(tone::kBean));
        case Kind::kPea: return lump({0.72, 0.72, 0.7}, 0, of(tone::kGreen, Matter::kClay, 0.6));
        case Kind::kCorn: return lump({0.66, 0.55, 0.55}, 0.4, of(tone::kCorn, Matter::kClay, 0.6));
        case Kind::kChickpea: return lump({0.82, 0.76, 0.72}, 0, of(tone::kPotato, Matter::kClay, 0.6));
        case Kind::kLeaf: return add_leaf(to, at + Vector{0, 0, 0.25}, turn, 1.9 * size, 0.3, of(number % 2 ? tone::kGreen : tone::kDarkGreen, Matter::kLeaves, 0.8));
        case Kind::kHerbs:
            // A little heap of them. The light ones come last and lie on top.
            for (int i = 0; i < (to.is_fine() ? 7 : 3); i++) {
                const double angle = turn + i * 2.4, far = (i < 4 ? 0.62 : 0.25) * size;
                add_leaf(to, at + Vector{std::cos(angle) * far, std::sin(angle) * far * 0.9, 0.35 + 0.16 * i}, angle, 1.7 * size, 0.28, of(i % 3 == 1 ? tone::kDarkGreen : tone::kGreen, Matter::kLeaves, 0.85));
            }
            return;
        case Kind::kOnion: return add_onion(to, at, turn, size, of(tone::kOnion, Matter::kGlaze, 0.7));
        case Kind::kPepper: return lump({1.5, 0.55, 0.5}, 0.3, of(tone::kPepper, Matter::kClay, 0.7));
        case Kind::kSausage: return add_sausage(to, at, turn, size, of(tone::kSausage, Matter::kGlaze, 0.45), of(tone::kSeared, Matter::kGlaze, 1));
        case Kind::kMushroom:
            add_lump(to, beside(0.9, 0), Vector{0.95, 0.42, 0.42} * size, turn, 0.6, of(tone::kCrumb, Matter::kClay, 0.7));
            return add_lump(to, beside(-0.45, 0), Vector{0.85, 1.45, 0.62} * size, turn, 0.1, of(tone::kMushroom, Matter::kClay, 0.6));
        case Kind::kEgg:
            add_lump(to, at, Vector{2.6, 2.25, 0.34} * size, turn, 0.15, of(tone::kEggWhite, Matter::kGlaze, 0.86));
            return add_lump(to, beside(0.2, -0.1, 0.24), Vector{1.12, 1.08, 0.78} * size, turn, 0, of(tone::kYolk, Matter::kGlaze, 0.75));
        case Kind::kBacon: return add_bacon(to, at, turn, size, of(tone::kBacon, Matter::kGlaze, 0.6), of(tone::kFat, Matter::kGlaze, 0.7));
    }
}

}  // namespace

void add_lump(Modeller& to, const Vector& at, const Vector& size, double turn, double box, const Paint& paint) {
    const int net = !to.is_fine() ? 2 : std::max(size.x, size.y) > 1.1 ? 4 : 3;
    const double along = std::cos(turn), down = std::sin(turn), steep = 1 + 1.8 * box;
    to.shell(net, net, paint, [&](double across, double below) {
        const Spread on = spread(across, below, box);
        const double x = on.x * size.x, y = on.y * size.y;
        const bool is_corner = std::fabs(across - 0.5) > 0.49 && std::fabs(below - 0.5) > 0.49;  // Its face must not lie on what is below it.
        return at + Vector{x * along - y * down, x * down + y * along, is_corner ? 0.06 : size.z * std::sqrt(std::max(1 - std::pow(on.far, steep), 0.0))};
    });
}

Vessel add_bowl(Modeller& to, const Vector& foot, double radius, double high, const Ware& ware, double flat) {
    // The eye of the game sees a height 0.559 and a depth 0.829 times as large. What lies in the bowl comes later than its rim, so it is only as wide as the
    // rim in the south lets one see.
    constexpr double kRim = 0.86, kBelow = 0.55;
    const double sauce = high - kBelow, wide = kRim - (kBelow + 0.1) * 0.559 / 0.829 / (radius * flat);
    add_hollow(to, foot, radius, flat, {kRim, high + 0.1}, {wide - 0.02, sauce - 0.1}, ware.inside);
    if (to.is_fine()) add_ring(to, foot, radius, flat, {0.90, high * 0.48}, {0.58, 0}, ware.outside);
    add_ring(to, foot, radius, flat, {1, high - 0.12}, to.is_fine() ? Level{0.90, high * 0.48} : Level{std::min(0.62, 1 - 1.06 * high / radius), 0}, ware.outside);
    add_ring(to, foot, radius, flat, {kRim, high + 0.1}, {1, high - 0.12}, ware.rim);
    return {{foot.x, foot.y, foot.z + sauce}, radius * wide, flat};
}

Vessel add_plate(Modeller& to, const Vector& foot, double radius, const Ware& ware, double flat, const Flat& on) {
    constexpr double kHigh = 1.3, kDeep = 0.62;
    const int sides = sides_of(to, radius);
    const Vector middle = foot + Vector{0, 0, kDeep};
    add_ring(to, foot, radius, flat, {1, kHigh}, {std::min(on.wide - 0.06, 0.80), 0}, ware.outside);
    add_ring(to, foot, radius, flat, {0.93, kHigh + 0.12}, {1, kHigh}, ware.rim);
    add_hollow(to, foot, radius, flat, {0.93, kHigh + 0.12}, {on.wide, kDeep}, ware.inside);
    if (on.hidden <= 0) add_flat(to, middle, radius * on.wide, flat, sides, ware.inside);
    else add_flat_ring(to, middle, radius * on.wide, on.hidden, flat, angle_of(sides, 0), angle_of(sides, sides), sides, ware.inside);
    if (on.till > on.from) add_flat_ring(to, middle, on.hidden, 0.05, flat, on.from, on.till, std::max(static_cast<int>(std::lround((on.till - on.from) * sides / (2 * kPi))), 1), ware.inside);
    return {{foot.x, foot.y, foot.z + kDeep + 0.05}, radius * on.wide, flat};
}

void add_stick(Modeller& to, std::initializer_list<Modeller::Knot> knots, const Paint& paint, Ends closed) {
    const std::vector<Modeller::Knot> all(knots);
    const Vector line = unit(all.back().at - all[0].at), level = std::fabs(line.z) < 0.8 ? Vector{0, 0, 1} : Vector{0, 1, 0};
    const int sides = to.is_fine() ? 6 : 3, rows = static_cast<int>(all.size()) - 1;
    const auto at = [&](int row, double side) {
        const auto i = static_cast<size_t>(row);
        const Vector way = unit(all[std::min(i + 1, all.size() - 1)].at - all[i > 0 ? i - 1 : 0].at), aside = unit(cross(way, level)), other = cross(way, aside);
        const double angle = 2 * kPi * side / sides;
        return all[i].at + (aside * std::cos(angle) + other * std::sin(angle)) * all[i].thick;
    };
    to.shell(sides, rows, paint, [&](double across, double below) { return at(static_cast<int>(std::lround(below * rows)), across * sides); });
    if (!to.is_fine()) return;
    const auto cut = [&](int row, bool is_last) {
        to.shell(1, sides / 2 - 1, paint, [&](double across, double below) {
            const double side = below * (sides / 2 - 1);
            return at(row, (across > 0.5) == is_last ? side : sides - 1 - side);
        });
    };
    if (closed == Ends::kBoth) cut(0, false);
    if (closed != Ends::kNone) cut(rows, true);
}

Vessel add_cup(Modeller& to, const Vector& foot, double radius, double high, const Ware& ware, const Dot& ear) {
    constexpr double kRim = 0.80;
    const auto ear_at = [&](double out, double up) { return foot + Vector{ear.x * radius * out, ear.y * radius * out, high * up}; };
    if (to.is_fine()) add_stick(to, {{ear_at(0.97, 0.82), 0.30}, {ear_at(1.42, 0.82), 0.32}, {ear_at(1.62, 0.56), 0.32}, {ear_at(1.38, 0.30), 0.32}, {ear_at(0.92, 0.22), 0.30}}, ware.outside, Ends::kNone);
    add_hollow(to, foot, radius, 1, {kRim, high + 0.06}, {kRim - 0.06, high - 0.8}, ware.inside);
    add_ring(to, foot, radius, 1, {1, high}, {0.86, 0}, ware.outside);
    add_ring(to, foot, radius, 1, {kRim, high + 0.06}, {1, high}, ware.rim);
    return {{foot.x, foot.y, foot.z + high - 0.7}, radius * kRim, 1};
}

void add_teapot(Modeller& to, const Vector& foot, double radius, double turn, const Ware& ware) {
    const double along = std::cos(turn), down = std::sin(turn);
    const auto at = [&](double out, double up) { return foot + Vector{along * radius * out, down * radius * out, radius * up}; };
    const auto spout = [&] {
        add_stick(to, {{at(0.96, 0.50), radius * 0.26}, {at(1.24, 0.70), radius * 0.21}, {at(1.46, 1.04), radius * 0.16}, {at(1.66, 1.42), radius * 0.13}}, ware.outside, Ends::kNone);
        add_disc(to, at(1.66, 1.42), radius * 0.13, radius * 0.13, painted(Box::kDark, Matter::kGlaze), 2);  // its mouth
    };
    const auto ear = [&] { add_stick(to, {{at(-0.82, 1.18), radius * 0.12}, {at(-1.26, 1.28), radius * 0.13}, {at(-1.54, 1.02), radius * 0.13}, {at(-1.44, 0.62), radius * 0.13}, {at(-0.95, 0.36), radius * 0.12}}, ware.outside, Ends::kNone); };
    // What is behind the pot comes first.
    if (down < 0) spout();
    else ear();
    to.turned(foot.x, foot.y, {{radius * 0.62, foot.z}, {radius * 0.98, foot.z + radius * 0.42}, {radius, foot.z + radius * 0.80}, {radius * 0.80, foot.z + radius * 1.22}, {radius * 0.60, foot.z + radius * 1.36}}, ware.outside);
    to.turned(foot.x, foot.y, {{radius * 0.60, foot.z + radius * 1.36}, {radius * 0.54, foot.z + radius * 1.47}, {radius * 0.17, foot.z + radius * 1.58}}, ware.rim);
    add_lump(to, {foot.x, foot.y, foot.z + radius * 1.57}, {radius * 0.20, radius * 0.20, radius * 0.28}, 0, 0, ware.rim);
    if (down < 0) ear();
    else spout();
}

// Darker at the rim, where one sees the wall through it, and not as even as glass.
void add_sauce(Modeller& to, const Vessel& in, PaintBox::Colour colour, double light) {
    // Almost level: what leans at the rim would show the light of the windows as a white sickle.
    constexpr double kDark = 0.58, kSinks = 0.03, kWaves = 0.006, kSmall = 3.2;
    if (to.is_fine() && in.radius < kSmall) {
        // So little of it is one round in another.
        constexpr int kSides = 12;
        constexpr double kInner = 0.52;
        to.surface(kSides, 1, painted(colour, Matter::kGlaze, light, kDark), [&](double across, double below) {
            const double angle = angle_of(kSides, across * kSides), far = mix(1, kInner, below);
            return in.at(std::cos(angle) * far, std::sin(angle) * far, kSinks * (below - 1));
        });
        return add_flat(to, in.middle, in.radius * kInner, in.flat, kSides, painted(colour, Matter::kGlaze, light));
    }
    const int net = to.is_fine() ? 6 : 3;
    to.surface(net, net, painted(colour, Matter::kGlaze, light, kDark), [&](double across, double below) {
        const Spread on = spread(across, below);
        // From far away its vessel has fewer corners, and it must not come through between them.
        const double beside = std::remainder(std::atan2(on.y, on.x) - angle_of(kFarSides, 0.5), 2 * kPi / kFarSides), inside = to.is_fine() ? 1 : std::cos(kPi / kFarSides) / std::cos(beside);
        return in.at(on.x * inside, on.y * inside, on.far > 0.99 ? -kSinks : kWaves * std::sin(on.x * 5.1 + on.y * 2.3) * std::cos(on.y * 4.7 - on.x * 1.9));
    });
}

void add_eyes(Modeller& to, const Vessel& in, PaintBox::Colour colour, std::initializer_list<Dot> places) {
    if (!to.is_fine()) return;
    double size = 0.40;
    for (const Dot& on : places) add_lump(to, in.at(on.x, on.y, 0.02), {size, size * 0.94, 0.07}, 0, 0, painted(colour, Matter::kGlaze, 1.05, 0.92)), size = 0.72 - size;
}

void add_swirl(Modeller& to, const Vessel& in, double wide, const Paint& paint) {
    to.surface(to.is_fine() ? 18 : 8, 1, paint, [&](double across, double below) {
        const double angle = 0.6 + across * 9.6, far = 0.74 - 0.60 * across, half = wide * (0.35 + 0.65 * std::sin(kPi * std::min(across * 1.6 + 0.1, 1.0))) / in.radius;
        return in.at(std::cos(angle) * (far - half * (below - 0.5)), std::sin(angle) * (far - half * (below - 0.5)), 0.12);
    });
}

void add_rice(Modeller& to, const Vessel& in, PaintBox::Colour colour) {
    constexpr double kHeap = 0.55, kGrain = 0.24;
    const int net = to.is_fine() ? 9 : 3;
    to.surface(net, net, painted(colour, Matter::kClay, 1, 0.62), [&](double across, double below) {
        const Spread on = spread(across, below);
        const int number = static_cast<int>(std::lround(across * net) * 7 + std::lround(below * net) * 5) % 6;  // no two beside each other are equally high
        return in.at(on.x, on.y, on.far > 0.99 ? -0.1 : kHeap * (1 - on.far) + (to.is_fine() ? kGrain * number / 5.0 : 0));
    });
}

void add_morsels(Modeller& to, const Vessel& in, std::initializer_list<Morsel> all) {
    std::vector<Morsel> order(all);
    std::stable_sort(order.begin(), order.end(), [](const Morsel& a, const Morsel& b) { return a.y < b.y; });
    int number = 0;
    for (const Morsel& one : order) add_morsel(to, in.at(one.x, one.y), one, number++);
}

void add_cut(Modeller& to, const Outline& outline, const Dot& middle, double from, double till, double rim, const Skins& skins) {
    const int count = static_cast<int>(outline.size()), rows = count / 2 - 1;
    const auto at = [&](int number, double in, double z) {
        const Dot dot = outline[static_cast<size_t>((number % count + count) % count)];
        const double far = std::max(std::hypot(dot.x - middle.x, dot.y - middle.y), 1e-3), part = std::max(1 - in / far, 0.0);
        return Vector{middle.x + (dot.x - middle.x) * part, middle.y + (dot.y - middle.y) * part, z};
    };
    to.shell(count, 1, skins.side, [&](double across, double below) { return at(count - static_cast<int>(std::lround(across * count)), 0, mix(till, from, below)); });
    // The rim goes around the face. Both lie in one plane and share its line.
    if (rim > 0) to.surface(count, 1, level(skins.rim), [&](double across, double below) { return at(static_cast<int>(std::lround(across * count)), rim * below, till); });
    to.surface(1, rows, level(skins.face), [&](double across, double below) {
        const int row = static_cast<int>(std::lround(below * rows));
        return at(across > 0.5 ? row : count - 1 - row, rim, till);
    });
}

Outline turned(const Outline& outline, const Dot& to, double turn, double size) {
    Outline all;
    const double along = std::cos(turn) * size, down = std::sin(turn) * size;
    for (const Dot& dot : outline) all.push_back({to.x + dot.x * along - dot.y * down, to.y + dot.x * down + dot.y * along});
    // It begins in the north again, between two dots of about the same height.
    const size_t count = all.size();
    size_t first = 0;
    for (size_t i = 0; i < count; i++) {
        if (all[i].y + all[(i + count - 1) % count].y < all[first].y + all[(first + count - 1) % count].y) first = i;
    }
    std::rotate(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(first), all.end());
    return all;
}

void add_crumbs(Modeller& to, std::initializer_list<Vector> places, PaintBox::Colour colour) {
    if (!to.is_fine()) return;
    int number = 0;
    for (const Vector& at : places) {
        const double size = 0.22 + 0.07 * (number * 3 % 4);
        to.surface(2, 1, painted(colour, Matter::kFigure, 1, 0.7), [&](double across, double below) {
            const double side = across * 2 - 1;
            return at + Vector{side * size, (below - 0.5) * size * 1.5, across > 0.25 && across < 0.75 ? size * 0.5 : 0.02};
        });
        number++;
    }
}

void add_cloth(Modeller& to, const Vector& at, const Dot& right, const Dot& down, PaintBox::Colour colour, PaintBox::Colour border, double lift) {
    constexpr double kInner = 0.84;
    const int net = to.is_fine() ? 6 : 2;
    const auto place = [&](double u, double v) {
        const double fold = to.is_fine() ? 0.06 * std::sin(u * 5 + v * 3) * std::cos(v * 4.3 - u) : 0, high = lift + (std::max(std::fabs(u), std::fabs(v)) > 0.99 ? 0.05 : 0.12 + fold);
        return at + Vector{right.x * u + down.x * v, right.y * u + down.y * v, high};
    };
    const auto part = [&](int columns, int rows, PaintBox::Colour own, double left, double top, double wide, double high) {
        to.surface(columns, rows, painted(own, Matter::kCloth, 1.04, 0.86), [&](double across, double below) { return place(left + wide * across, top + high * below); });
    };
    part(net, 1, border, -1, -1, 2, 1 - kInner);
    part(1, net, border, -1, -kInner, 1 - kInner, 2 * kInner);
    part(net, net, colour, -kInner, -kInner, 2 * kInner, 2 * kInner);
    part(1, net, border, kInner, -kInner, 1 - kInner, 2 * kInner);
    part(net, 1, border, -1, kInner, 2, 1 - kInner);
}

void add_spoon(Modeller& to, const Vector& from, const Vector& till, double wide, const Paint& paint) {
    const Vector along = unit({till.x - from.x, till.y - from.y, 0}), aside{along.y, -along.x, 0};
    // The handle begins where the spoon ends.
    const Vector neck = from + along * (wide * 1.42) + Vector{0, 0, 0.36};
    add_stick(to, {{neck, wide * 0.24}, {neck + (till - neck) * 0.5, wide * 0.27}, {till, wide * 0.36}}, paint);
    // One looks into it: a rim that is higher than its middle
    const int net = to.is_fine() ? 4 : 2;
    to.surface(net, net, paint, [&](double across, double below) {
        const Spread on = spread(across, below);
        return from + along * (on.y * wide * 1.35) + aside * (on.x * wide) + Vector{0, 0, 0.32 * on.far + 0.1};
    });
}

}  // namespace beyond::food
