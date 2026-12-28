#include <algorithm>
#include <cmath>

#include "view/food.h"

// Bread and cake.

namespace beyond::food {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

double mix(double a, double b, double t) { return a + (b - a) * t; }

}  // namespace

Outline slice_of_loaf(double wide, double high, int dots) {
    // Round above, and with a foot that is a little narrower
    Outline all;
    const int round = dots - 2;
    for (int i = 0; i < round; i++) {
        const double angle = kPi * (0.5 - (i + 0.5) / round) * 1.12;
        const double side = std::sin(angle), up = std::cos(angle);
        all.push_back({-side * wide, -(up * 0.62 + 0.38 * 0.5) * high});
    }
    std::rotate(all.begin(), all.begin() + round / 2, all.end());
    all.insert(all.begin() + round / 2, {wide * 0.86, high * 0.42});
    all.insert(all.begin() + round / 2 + 1, {-wide * 0.86, high * 0.42});
    return all;
}

void add_loaf(Modeller& to, const Vector& at, double wide, double long_, double high, double turn) {
    const Vector along{std::cos(turn), std::sin(turn), 0}, aside{along.y, -along.x, 0};  // to the end that has been cut, and to its right as one looks from there
    const bool fine = to.is_fine();
    const Paint crust = painted(tone::kCrust, Matter::kClay, 1, 0.5), baked = painted(tone::kBaked, Matter::kClay, 1, 0.8), crumb = painted(tone::kCrumb, Matter::kFigure, 1.05, 0.9);
    // `back`: 0 at the cut, and 1 at the round end
    const auto place = [&](double back, double around, double much) {
        const double round = back < 0.45 ? 1 : std::sqrt(std::max(1 - std::pow((back - 0.45) / 0.55, 2.4), 0.03)), angle = kPi * around;
        const double side = -std::cos(angle), up = std::pow(std::sin(angle), 0.72);
        return at + along * (-back * long_) + aside * (side * wide * round * much) + Vector{0, 0, up * high * (0.35 + 0.65 * round) * much};
    };
    to.shell(fine ? 6 : 4, fine ? 6 : 3, crust, [&](double across, double below) { return place(below, 1 - across, 1); });
    if (fine) {
        for (const double back : {0.20, 0.42, 0.64}) {
            to.surface(3, 1, painted(Box::kPalePumpkin, Matter::kClay, 1.05, 0.9), [&](double across, double below) { return place(back + 0.10 * (across - 0.5) + 0.07 * below, 0.74 - 0.48 * across, 1.02); });
        }
    }
    // Where it has been cut: the crust around the crumb
    constexpr double kCrumb = 0.84, kUnder = (1 - kCrumb) / 2;
    const auto line = [&](double across, bool inner) {
        Vector on = place(0, across, inner ? kCrumb : 1);
        if (inner) on.z = std::max(on.z, at.z + kUnder * high);
        return on;
    };
    to.shell(fine ? 6 : 3, 1, baked, [&](double across, double below) { return line(across, below > 0.5); });
    to.shell(1, 1, baked, [&](double across, double below) { return line(across, below < 0.5); });
    to.shell(fine ? 6 : 3, 1, crumb, [&](double across, double below) {
        Vector on = line(across, true);
        on.z = mix(on.z, at.z + kUnder * high, below);
        return on;
    });
}

// Somebody may have `bitten` into it. Then the crust is gone at one corner.
void add_bread_slice(Modeller& to, const Vector& at, double turn, double size, bool bitten) {
    Outline slice = slice_of_loaf(2, 2, to.is_fine() ? 14 : 8);
    if (bitten) {
        constexpr Dot kBite{1.9, -1.5};
        constexpr double kWide = 1.35;
        for (Dot& dot : slice) {
            const double far = std::hypot(dot.x - kBite.x, dot.y - kBite.y);
            if (far < kWide) dot = {kBite.x + (dot.x - kBite.x) * kWide / std::max(far, 0.1), kBite.y + (dot.y - kBite.y) * kWide / std::max(far, 0.1)};
        }
    }
    add_cut(to, turned(slice, {at.x, at.y}, turn, size), {at.x, at.y}, at.z, at.z + 0.62, 0.30, {painted(tone::kCrust, Matter::kClay, 0.95), painted(tone::kBaked, Matter::kClay), painted(tone::kCrumb, Matter::kFigure, 1.05)});
}

// Two layers with jam between them, icing that has run down its side, and berries. `from` and `till` say where a piece of it has gone, as the hands of a clock go
// from the east. One looks into it there, so that is best in the south.
void add_cake(Modeller& to, const Vector& at, double radius, double high, double from, double till, const Cake& cake) {
    const bool fine = to.is_fine();
    const Paint sponge = painted(cake.sponge, Matter::kFigure, 0.98, 0.72), jam = painted(cake.filling, Matter::kGlaze, 1, 1), icing = painted(cake.icing, Matter::kGlaze, 1, 0.94), crust = painted(tone::kCrust, Matter::kClay, 1.05, 0.7);
    const double goes = 2 * kPi - (till - from);
    const auto place = [&](double part, double much, double z) {
        const double angle = till + goes * part;
        return at + Vector{std::cos(angle) * radius * much, std::sin(angle) * radius * much, z};
    };
    const int around = std::max(static_cast<int>(std::lround((fine ? 22 : 9) * goes / (2 * kPi))), 2);
    // Both faces of the cut, from its top to its foot
    for (const double part : {0.0, 1.0}) {
        if (till <= from) break;
        const auto layer = [&](double upper, double lower, const Paint& paint) {
            to.shell(1, 1, paint, [&](double across, double below) { return place(part, mix(0.06, 1, part > 0.5 ? across : 1 - across), high * mix(upper, lower, below)); });
        };
        // The icing stands out over the sponge and is thicker towards the middle.
        to.shell(1, 1, icing, [&](double across, double below) {
            const double out = part > 0.5 ? across : 1 - across;
            return place(part, mix(0.06, 1.035, out), below > 0.5 ? high * 0.9 : high + mix(0.12, 0, out));
        });
        layer(0.90, 0.58, sponge), layer(0.58, 0.40, jam), layer(0.40, 0, sponge);
    }
    // They do not quite meet in the middle: a narrow edge closes the cake there.
    if (till > from) to.shell(1, 1, sponge, [&](double across, double below) { return place(across, 0.06, high * (1 - below)); });
    // Its side from the west over the south to the east: the icing hangs over the sponge
    to.shell(around, 1, crust, [&](double across, double below) { return place(1 - across, mix(1, 0.97, below), high * mix(0.9, 0, below)); });
    to.shell(around * (fine ? 2 : 1), 1, icing, [&](double across, double below) {
        const double runs = 0.24 + 0.14 * std::sin(across * 57) + 0.08 * std::sin(across * 31 + 1);
        return place(1 - across, 1.035, high * (1 - below * runs));
    });
    to.surface(around, fine ? 2 : 1, icing, [&](double across, double below) {
        const double much = mix(1.035, 0.07, below);
        return place(across, much, high + (below > 0.25 ? 0.12 : 0));
    });
    const double hole = radius * 0.07;  // in the middle of that
    to.surface(1, 1, icing, [&](double across, double below) { return at + Vector{(across * 2 - 1) * hole, (below * 2 - 1) * hole, high + 0.07}; });
    const int berries = fine ? 8 : 6;
    for (int i = 0; i < berries; i++) {
        // From the far side to the near one
        const int number = i % 2 ? berries - 1 - i / 2 : i / 2;
        const double angle = -kPi / 2 + (i % 2 ? -1 : 1) * 2 * kPi * (i / 2 + 0.5) / berries;
        static_cast<void>(number);
        const double turned_on = std::fmod(angle - from + 6 * kPi, 2 * kPi);
        if (turned_on < till - from) continue;
        const Vector on = at + Vector{std::cos(angle) * radius * 0.76, std::sin(angle) * radius * 0.76, high + 0.08};
        add_lump(to, on, {0.86, 0.78, 0.95}, angle, 0, painted(cake.berry, Matter::kGlaze, 1.05, 0.6));
    }
}

// A piece of the same, whose tip points to where `turn` says. It has been eaten up to `left` of its length.
void add_cake_slice(Modeller& to, const Vector& at, double long_, double high, double turn, double left, const Cake& cake) {
    const bool fine = to.is_fine();
    const Paint sponge = painted(cake.sponge, Matter::kFigure, 0.98, 0.72), jam = painted(cake.filling, Matter::kGlaze, 1, 1), icing = painted(cake.icing, Matter::kGlaze, 1, 0.94);
    constexpr double kHalf = 0.40;  // of its angle
    const Vector along{std::cos(turn), std::sin(turn), 0}, aside{-along.y, along.x, 0};
    // `far`: 0 at its broad end, and 1 at the tip
    const auto place = [&](double far, double side, double z) { return at + along * ((far - 0.5) * long_) + aside * (side * (1 - far) * long_ * kHalf) + Vector{0, 0, z}; };
    const double tip = std::min(left, 0.94);
    const auto wall = [&](double far0, double side0, double far1, double side1) {
        const auto band = [&](double upper, double lower, const Paint& paint) {
            to.shell(1, 1, paint, [&](double across, double below) { return place(mix(far0, far1, across), mix(side0, side1, across), high * mix(upper, lower, below)); });
        };
        band(1, 0.86, icing);
        if (fine) band(0.86, 0.58, sponge), band(0.58, 0.40, jam), band(0.40, 0, sponge);
        else band(0.86, 0, sponge);
    };
    wall(0, -1, 0, 1);
    wall(tip, -1, 0, -1);
    wall(0, 1, tip, 1);
    wall(tip, 1, tip, -1);
    to.surface(1, 1, icing, [&](double across, double below) { return place(mix(0, tip, below), across * 2 - 1, high); });
    if (left > 0.4) add_lump(to, place(0.24, 0, high), {0.8, 0.74, 0.85}, turn, 0, painted(cake.berry, Matter::kGlaze, 1.05, 0.6));
}

// With pieces of chocolate. Somebody may have bitten into it from `bite`, which counts from its middle.
void add_biscuit(Modeller& to, const Vector& at, double size, const Dot& bite) {
    Outline round;
    const int dots = to.is_fine() ? 14 : 8;
    for (int i = 0; i < dots; i++) {
        const double angle = 2 * kPi * (i + 0.5) / dots - kPi / 2, wide = 0.75 * size;
        Dot dot{std::cos(angle) * size, std::sin(angle) * size * 0.96};
        const double far = std::hypot(dot.x - bite.x * size, dot.y - bite.y * size);
        if (far < wide) dot = {bite.x * size + (dot.x - bite.x * size) * wide / std::max(far, 0.1), bite.y * size + (dot.y - bite.y * size) * wide / std::max(far, 0.1)};
        round.push_back({at.x + dot.x, at.y + dot.y});
    }
    const Paint crust = painted(tone::kCrust, Matter::kClay);
    add_cut(to, round, {at.x, at.y}, at.z, at.z + 0.55, 0.2, {painted(tone::kBaked, Matter::kClay), crust, painted(PaintBox::kHoney, Matter::kClay, 1.02)});
    if (!to.is_fine()) return;
    for (const Dot& on : {Dot{-0.35, -0.3}, Dot{0.3, 0.35}, Dot{-0.2, 0.4}, Dot{0.1, -0.05}}) {
        const double along = std::cos(on.x * 9), down = std::sin(on.x * 9);  // no two of them lie alike
        to.surface(1, 2, painted(PaintBox::kUmber, Matter::kGlaze, 1, 0.8), [&](double across, double below) {
            const double x = (across - 0.5) * 0.50, y = (below - 0.5) * 0.46;
            return Vector{at.x + on.x * size + x * along - y * down, at.y + on.y * size + x * down + y * along, at.z + (below > 0.25 && below < 0.75 ? 0.70 : 0.56)};
        });
    }
}

// Out of the pan: golden, with a brown rim and dark blisters
void add_pancake(Modeller& to, const Vector& at, double radius, double high) {
    Outline round;
    const int dots = to.is_fine() ? 18 : 10;
    for (int i = 0; i < dots; i++) {
        const double angle = 2 * kPi * (i + 0.5) / dots - kPi / 2, wide = radius * (1 + 0.03 * std::sin(angle * 3 + 1));
        round.push_back({at.x + std::cos(angle) * wide, at.y + std::sin(angle) * wide * 0.96});
    }
    add_cut(to, round, {at.x, at.y}, at.z, at.z + high, 0.16 * radius, {painted(PaintBox::kFlesh, Matter::kClay, 1), painted(tone::kCrust, Matter::kClay, 0.95), painted(PaintBox::kPalePumpkin, Matter::kClay, 1)});
    if (!to.is_fine()) return;
    for (const Dot& on : {Dot{-0.44, -0.30}, Dot{0.10, -0.56}, Dot{0.52, 0.16}, Dot{-0.52, 0.28}, Dot{-0.06, 0.60}, Dot{0.40, -0.34}}) {
        add_lump(to, {at.x + on.x * radius, at.y + on.y * radius, at.z + high + 0.02}, {0.62, 0.42, 0.05}, on.x * 5, 0, painted(tone::kCrust, Matter::kClay, 1, 1));
    }
}

}  // namespace beyond::food
