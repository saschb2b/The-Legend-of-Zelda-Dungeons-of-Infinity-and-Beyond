#include <algorithm>
#include <cmath>

#include "view/food.h"

// What lies on plates, boards and cloths: things that one knows by their outline alone.

namespace beyond::food {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

Paint glazed(PaintBox::Colour colour, double light = 1, double foot = 0.7) { return painted(colour, Matter::kGlaze, light, foot); }
Paint baked(PaintBox::Colour colour, double light = 1, double foot = 0.7) { return painted(colour, Matter::kClay, light, foot); }
Paint of_bone() { return painted(tone::kCrumb, Matter::kBone, 1.02); }

double mix_of(double a, double b, double t) { return a + (b - a) * t; }

// Around it, on the ground: `far` along the way it points to, `side` to the right of that, and `up`
struct Lies {
    Vector at, along, aside;
    double size;
    Lies(const Vector& where, double turn, double how_large) : at(where), along{std::cos(turn), std::sin(turn), 0}, aside{-along.y, along.x, 0}, size(how_large) {}
    Vector on(double far, double side, double up) const { return at + along * (far * size) + aside * (side * size) + Vector{0, 0, up * size}; }
};

}  // namespace

void add_jug(Modeller& to, const Vector& foot, double radius, double high, const Paint& clay, PaintBox::Colour milk) {
    const auto at = [&](double out, double up) { return Vector{foot.x + radius * out, foot.y + radius * 0.25, foot.z + high * up}; };
    add_stick(to, {{at(0.66, 0.88), radius * 0.16}, {at(1.24, 0.86), radius * 0.17}, {at(1.56, 0.62), radius * 0.17}, {at(1.40, 0.34), radius * 0.17}, {at(0.93, 0.22), radius * 0.15}}, clay, Ends::kNone);
    to.turned(foot.x, foot.y, {{radius * 0.62, foot.z + high * 0.98}, {radius * 0.56, foot.z + high * 0.80}}, glazed(Box::kDark, 0.8));
    add_sauce(to, {{foot.x, foot.y, foot.z + high * 0.84}, radius * 0.58, 1}, milk);
    to.turned(foot.x, foot.y, {{radius * 0.62, foot.z}, {radius, foot.z + high * 0.30}, {radius * 0.92, foot.z + high * 0.55}, {radius * 0.62, foot.z + high * 0.80}, {radius * 0.72, foot.z + high}, {radius * 0.62, foot.z + high * 0.98}}, clay);
}

// It has begun to melt.
void add_butter(Modeller& to, const Vector& at, double turn, double size) {
    add_lump(to, at, Vector{0.98, 0.88, 0.10} * size, turn, 0.2, glazed(Box::kYolk, 1.05, 0.95));
    add_lump(to, at + Vector{0.05, -0.05, 0.06} * size, Vector{0.55, 0.45, 0.42} * size, turn, 0.9, glazed(Box::kFlesh, 1.06, 0.9));
}

void add_drumstick(Modeller& to, const Vector& at, double turn, double size, bool eaten) {
    const Lies lies(at, turn, size);
    add_stick(to, {{lies.on(eaten ? 0.1 : 1.4, 0, 0.58), 0.40 * size}, {lies.on(3, 0, 0.62), 0.38 * size}}, of_bone(), Ends::kNone);
    for (const double side : {-0.46, 0.46}) add_lump(to, lies.on(3.3, side, 0.30), Vector{0.60, 0.54, 0.66} * size, turn, 0.4, of_bone());
    if (eaten) return add_lump(to, lies.on(-0.7, 0, 0), Vector{0.9, 0.7, 0.9} * size, turn, 0.2, glazed(tone::kRoast, 1, 0.5));
    const bool fine = to.is_fine();
    to.shell(fine ? 7 : 4, fine ? 5 : 3, glazed(tone::kCrust, 1.02, 0.45), [&](double across, double below) {
        const double far = across * 2 - 1, thick = 1.75 * std::sqrt(std::max(1 - far * far, 0.0)) * (1 - 0.42 * across), angle = kPi * below;
        return lies.on(-0.7 + far * 2.3, -std::cos(angle) * thick, std::sin(angle) * thick * 1.05);
    });
}

void add_cob(Modeller& to, const Vector& at, double turn, double size, double left) {
    const bool fine = to.is_fine();
    const Lies lies(at, turn, size);
    constexpr double kLong = 7, kThick = 1.35;
    const auto thick = [](double far) { return kThick * std::sqrt(std::max(1 - std::pow(std::fabs(far * 1.06 - 0.10), 3.0), 0.05)); };  // blunt behind, narrow at the tip
    const auto round = [&](double from, double till, double part, const Paint& paint, int along, double grain) {
        const int around = fine ? 6 : 3;
        to.shell(along, around, paint, [&](double across, double below) {
            const double far = mix_of(from, till, across), angle = kPi * below, wide = thick(far) * part + ((std::lround(across * along) + std::lround(below * around)) % 2 ? grain : 0);
            return lies.on((far - 0.5) * kLong, -std::cos(angle) * wide, std::sin(angle) * wide);
        });
    };
    // Its leaves have been drawn back over the stalk: a dark one between two light ones, and all of them hold the cob.
    constexpr double kFirst = 0.06;
    const auto leaf = [&](double from, double till, const Paint& paint) {
        to.shell(fine ? 4 : 2, fine ? 2 : 1, paint, [&](double across, double below) {
            const double angle = kPi * mix_of(from, till, below), wide = 1.62 * std::pow(std::sin(kPi * (0.04 + 0.60 * across)), 0.8);
            return lies.on(mix_of(-0.92, kFirst - 0.45, across) * kLong, -std::cos(angle) * wide, std::sin(angle) * wide);
        });
    };
    const Paint light = painted(tone::kGreen, Matter::kLeaves, 1, 0.6);
    leaf(0, 0.38, light), leaf(0.38, 0.62, painted(tone::kDarkGreen, Matter::kLeaves, 1.1, 0.8)), leaf(0.62, 1, light);
    if (left < 1) round(left, 1, 0.72, baked(tone::kSponge, 0.95, 0.6), fine ? 4 : 2, 0.05);
    round(kFirst, left, 1, baked(Box::kCandle, 1.06, 0.6), fine ? 9 : 3, fine ? 0.16 : 0);
}

void add_fishbones(Modeller& to, const Vector& at, double turn, double size) {
    const bool fine = to.is_fine();
    const Lies lies(at, turn, size);
    const Paint skin = glazed(Box::kSteelBlue, 1.12, 0.6);
    const int ribs = fine ? 6 : 4;
    for (int i = 0; i < ribs; i++) {
        const double far = -1.5 + 3.3 * i / (ribs - 1), wide = 1.45 * (1 - 0.13 * i);
        to.surface(2, 1, of_bone(), [&](double across, double below) {
            const double side = across * 2 - 1, middle = 1 - std::fabs(side);
            return lies.on(far - 0.55 * middle + 0.45 + (0.5 - below) * 0.36, side * wide, 0.12 + 0.16 * middle);
        });
    }
    add_stick(to, {{lies.on(-2, 0, 0.5), 0.2 * size}, {lies.on(2.2, 0, 0.42), 0.15 * size}}, of_bone(), Ends::kLast);
    // Its head is widest at the gills and ends there.
    to.shell(fine ? 5 : 3, fine ? 3 : 2, skin, [&](double across, double below) {
        const double wide = across > 0.9 ? 0.5 : 1.45 * std::pow(across / 0.8, 0.62), angle = kPi * below;
        return lies.on(-4.6 + 2.6 * across, -std::cos(angle) * wide, std::sin(angle) * wide * 0.6);
    });
    add_lump(to, lies.on(-3.1, 0.1, 0.70), Vector{0.46, 0.46, 0.14} * size, 0, 0.4, glazed(Box::kLinen, 1.05, 1));
    if (fine) add_lump(to, lies.on(-3.1, 0.1, 0.84), Vector{0.21, 0.21, 0.06} * size, 0, 0.4, glazed(Box::kDark, 1, 1));
    for (const double side : {-1.0, 1.0}) {
        to.surface(1, 1, skin, [&](double across, double below) { return lies.on(2.2 + 1.7 * across, side * (0.22 + 1.13 * across) + (below - 0.5) * (0.4 + 0.9 * across), 0.3); });
    }
}

void add_cheese(Modeller& to, const Vector& at, double turn, double size) {
    constexpr double kHigh = 1.5;
    const Outline wedge{{0.3, -1.5}, {1.9, -0.9}, {2, 1}, {0.4, 1.6}, {-2.4, 0.2}, {-2.4, -0.1}};
    add_cut(to, turned(wedge, {at.x, at.y}, turn, size), {at.x, at.y}, at.z, at.z + kHigh * size, 0, {glazed(Box::kAmber, 1.05), glazed(Box::kYolk), glazed(Box::kFlesh, 1.02)});
    if (!to.is_fine()) return;
    const Lies lies(at, turn, size);
    for (const Dot& hole : {Dot{0.9, -0.3}, Dot{-0.4, 0.2}, Dot{0.9, 0.7}}) add_lump(to, lies.on(hole.x, hole.y, kHigh + 0.02), Vector{0.34, 0.3, 0.05} * size, 0, 0, glazed(Box::kAmber, 0.85, 1));
}

void add_onion(Modeller& to, const Vector& at, double size, bool half) {
    if (!half) {
        to.turned(at.x, at.y, {{0.45 * size, at.z}, {1.15 * size, at.z + 0.45 * size}, {1.36 * size, at.z + 1.15 * size}, {1.05 * size, at.z + 1.85 * size}, {0.30 * size, at.z + 2.3 * size}}, glazed(tone::kCrust, 1.02, 0.5));
        return add_stick(to, {{at + Vector{0, 0, 2.28} * size, 0.28 * size}, {at + Vector{0.25, -0.1, 3.1} * size, 0.13 * size}}, baked(Box::kStraw), Ends::kLast);
    }
    // One looks at its rings, which lie around each other.
    const bool fine = to.is_fine();
    const int dots = fine ? 14 : 8;
    const auto on = [&](double number, double part, double up) {
        const double angle = 2 * kPi * (number + 0.5) / dots - kPi / 2;
        return at + Vector{std::cos(angle) * 1.4 * part, std::sin(angle) * 1.34 * part, up} * size;
    };
    constexpr double kHigh = 0.85;
    to.shell(dots, 1, glazed(tone::kCrust, 0.95, 0.5), [&](double across, double below) { return on(-across * dots, 1, kHigh * (1 - below)); });
    double outer = 1;
    const auto ring = [&](double inner, const Paint& paint) {
        to.surface(dots, 1, paint, [&](double across, double below) { return on(across * dots, mix_of(outer, inner, below), kHigh); });
        outer = inner;
    };
    ring(0.90, glazed(tone::kCrust, 1, 1));
    if (fine) ring(0.72, glazed(tone::kOnion, 1.05, 1)), ring(0.59, glazed(Box::kStraw, 1.08, 1)), ring(0.29, glazed(tone::kOnion, 1.08, 1));
    ring(0.03, glazed(fine ? Box::kStraw : tone::kOnion, 1.08, 1));
}

void add_fork(Modeller& to, const Vector& from, const Vector& till, double wide) {
    const Vector way = till - from, along = unit({way.x, way.y, 0}), aside{along.y, -along.x, 0};
    const Paint steel = painted(Box::kPaleSteel, Matter::kSteel, 0.95);
    add_stick(to, {{from + way * 0.38 + Vector{0, 0, 0.12}, wide * 0.22}, {till, wide * 0.30}}, steel);
    for (const double side : {-0.8, 0.0, 0.8}) {
        to.surface(1, 1, steel, [&](double across, double below) { return from + way * (0.34 * below) + aside * ((side + (across - 0.5) * 0.44) * wide) + Vector{0, 0, 0.12}; });
    }
}

}  // namespace beyond::food
