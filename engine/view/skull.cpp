#include "view/skull.h"

#include <algorithm>
#include <cmath>

#include "view/vector.h"

namespace beyond {

namespace {

using Spot = ShapeMaker::Spot;
using Bent = ShapeMaker::Bent;
constexpr double kPi = 3.14159265358979323846;
constexpr Matter::Kind kBone = Matter::kBone;
constexpr Spot kGolden = {8.5, 2.5}, kBrown = {8.5, 1.5}, kWhite = {7.5, 3.5}, kDark = {5.5, 6.5};

double mix(double from, double to, double part) { return from + (to - from) * part; }
double softly(double part) { part = std::clamp(part, 0.0, 1.0); return part * part * (3 - 2 * part); }

// A part of its face, round or longer than high. Everything on it is given as one sees it from the front: x to the right and y up from the middle of its
// face, in pixels, and z out of that.
struct Field {
    double x, y, wide, high;
    double sinks = 0;   // so much lower is its outer side, for each pixel
    double narrow = 0;  // so much of its width is missing above, and is there in addition below
    // 0 in its middle and 1 at its edge
    double far(double at_x, double at_y) const {
        const double up = (at_y - y + sinks * (at_x - x)) / high;
        return std::hypot((at_x - x) / (wide * (1 - narrow * std::clamp(up, -1.0, 1.0))), up);
    }
    // 1 in its middle, and at its edge it has gone over into what is around it
    double much(double at_x, double at_y) const { return softly(1 - far(at_x, at_y)); }
    // So far around it and on the way from its middle to its edge
    void place(double around, double part, double& at_x, double& at_y) const {
        const double up = std::sin(around * 2 * kPi) * part;
        at_x = x + std::cos(around * 2 * kPi) * part * wide * (1 - narrow * up);
        at_y = y + up * high - sinks * (at_x - x);
    }
    Field beside() const { return {-x, y, wide, high, -sinks, narrow}; }  // the same on the other side
};
constexpr Field kEye = {2.6, 0.3, 2.2, 2.0, 0.22}, kNose = {0, -2.2, 1.25, 1.3, 0, 0.45}, kBridge = {0, -0.4, 1.0, 1.9}, kCheek = {4.0, -1.8, 2.0, 1.1, 0.2}, kHollow = {3.4, -3.3, 1.5, 1.1},
                kMuzzle = {0, -4.0, 3.4, 2.1}, kForehead = {0, 2.4, 0.75, 0.85, 0, -0.2}, kTemple = {4.0, 2.0, 1.2, 0.5, 0.25}, kTip = {0, -0.75, 0.7, 0.34};
constexpr double kDeepEye = 2.8, kDeepNose = 1.6;

// How far away its outline is, so far around from the right side: round above, broad to its cheeks, and then only as wide as its jaw.
double outline(double angle) {
    const double x = std::cos(angle), y = std::sin(angle);
    const auto is_inside = [&](double far) {
        constexpr double kWide = 5.6, kMiddle = 0.8, kTop = 4.9, kCheeks = 4.1, kJawWide = 3.15, kChin = 5.5;
        const double at_x = std::fabs(x * far), at_y = y * far, up = at_y - kMiddle;
        if (up > 0) return std::hypot(at_x / kWide, up / kTop) < 1;
        return std::pow(at_x / kWide, 2.6) + std::pow(-up / kCheeks, 2.6) < 1 || (at_x < kJawWide && at_y > -kChin);
    };
    double inside = 0, outside = 8;
    for (int i = 0; i < 24; i++) (is_inside((inside + outside) / 2) ? inside : outside) = (inside + outside) / 2;
    return inside;
}

// How much something so far around belongs to its jaw.
double jaw(double angle) { return softly((std::fabs(std::remainder(angle + kPi / 2, 2 * kPi)) - 0.62) / -0.35); }

// How far a place of its face stands out.
double face(double x, double y) {
    constexpr double kDeep = 4.6;
    const double angle = std::atan2(y, x), part = std::min(std::hypot(x, y) / outline(angle), 1.0), side = std::fabs(x);
    double z = kDeep * std::sqrt(1 - std::pow(part, mix(2, 4, jaw(angle))));
    const double edge = softly((1 - part) * 5);
    const double brow = 2.35 - 0.11 * (side - 2.4) * (side - 2.4);  // a ridge over both eyes
    z += edge * (0.8 * std::exp(-(y - brow) * (y - brow) / 0.42) * softly((side - 0.3) / 1.2) * softly((5.6 - side) / 1.4) + 0.5 * kBridge.much(x, y) + 0.9 * kCheek.much(side, y) - 0.8 * kHollow.much(side, y) + 0.7 * kMuzzle.much(x, y));
    z -= edge * (kDeepEye * softly((1 - kEye.far(side, y)) * 1.9) + kDeepNose * softly((1 - kNose.far(x, y)) * 1.9));
    return z;
}

// Its middle is so high over the floor that the back of its head lies on that.
struct Skull {
    static constexpr double kX = 8, kY = -4.9, kBack = 4.2;
    static constexpr double kWide = 1.06, kTall = 0.86;  // The camera shows what looks at it taller than wide.
    double high = 0;

    Vector place(double x, double y, double z) const { return Vector{kX, kY, high} + Vector{kWide, 0, 0} * x + Vector{0, -kTowardsZ, kTowardsY} * (y * kTall) + Vector{0, kTowardsY, kTowardsZ} * z; }
    // On its surface: so far around, and so far from the middle of its face over its outline (0.5) to the back of its head.
    Vector skin(double around, double over) const {
        const double angle = around * 2 * kPi, turn = over * kPi, far = std::sin(turn) * outline(angle), x = std::cos(angle) * far, y = std::sin(angle) * far;
        return place(x, y, over < 0.5 ? face(x, y) : kBack * mix(1, 0.35, jaw(angle)) * std::cos(turn));
    }
    static ShapeMaker::Vector to(const Vector& at) { return {at.x, at.y, at.z}; }
};

}  // namespace

void add_skull(ShapeMaker& make) {
    const bool fine = make.detail() > 2;
    const int around = fine ? 36 : 16, over = fine ? 22 : 10;
    Skull skull;
    double lowest = 0;
    for (int i = 0; i < around * over; i++) lowest = std::min(lowest, skull.skin(static_cast<double>(i % around) / around, static_cast<double>(i / around) / over).z);
    skull.high = -lowest;
    const auto light_at = [&](double x, double y, double z) {
        const double side = std::fabs(x);
        const double hidden = std::max({0.92 * softly((1 - kEye.far(side, y)) * 2.2), 0.9 * softly((1 - kNose.far(x, y)) * 2.2), 0.4 * kHollow.much(side, y)});
        return mix(0.55, 1, softly(z / 5)) * (1 - hidden);
    };
    make.bend(around, over, kBone, kGolden, 0, [&](double a, double b) {
        // From the back of its head to the middle of its face
        const double part = 1 - b, angle = a * 2 * kPi, far = std::sin(part * kPi) * outline(angle);
        const Vector at = skull.skin(a, part);
        return Bent{Skull::to(at), part < 0.5 ? light_at(std::cos(angle) * far, std::sin(angle) * far, at.z) : mix(0.5, 1, softly(at.z / 5))};
    });
    // What has another colour lies on it.
    const auto patch = [&](const Field& where, double size, const Spot& shows, double raised) {
        make.bend(fine ? 14 : 8, fine ? 2 : 1, kBone, shows, 1, [&](double a, double b) {
            double x = 0, y = 0;
            where.place(a, size * (1 - b), x, y);
            const Vector at = skull.place(x, y, face(x, y) + raised);
            return Bent{Skull::to(at), shows.row == kDark.row ? 0.8 : light_at(x, y, at.z)};
        });
    };
    for (const Field& eye : {kEye, kEye.beside()}) patch(eye, 0.72, kDark, 0.05);
    patch(kNose, 0.7, kDark, 0.05);
    for (const Field& light : {kForehead, kTip}) patch(light, 1, kWhite, 0.07);
    for (const Field& temple : {kTemple, kTemple.beside()}) patch(temple, 1, kWhite, 0.07);
    // A seam goes over its crown from one temple to the other, and another one around the back of its head. Both lie behind what one sees from the front:
    // so thin a line would only flicker along its outline there.
    if (fine) {
        const auto seam = [&](double from, double to, double back) {
            constexpr int kTeeth = 22;
            make.bend(kTeeth, 1, kBone, kBrown, 1, [&](double a, double b) {
                const double at_side = mix(from, to, a), zigzag = std::lround(a * kTeeth) % 2 ? 0.012 : -0.012;
                const Vector at = skull.skin(at_side, back + zigzag - (b - 0.5) * 0.017), out = unit(at - skull.place(0, 0, 0));
                return Bent{Skull::to(at + out * 0.05), 0.8};
            });
        };
        seam(0.07, 0.43, 0.62);
        seam(0.04, 0.46, 0.8);
    }
    // Its teeth stand in a row, with dark gaps between them.
    constexpr double kGums = -4.5, kEnds = -6.0;
    make.bend(fine ? 8 : 4, 1, kBone, kDark, 1, [&](double a, double b) {
        const double x = mix(-2.7, 2.7, a), y = mix(kEnds + 0.4, kGums, b);
        return Bent{Skull::to(skull.place(x, y, face(x, std::max(y, -5.0)) + 0.1)), 0.7};
    });
    for (const double middle : {-2.05, -0.7, 0.7, 2.05}) {
        make.bend(fine ? 6 : 4, fine ? 3 : 2, kBone, kGolden, 2, [&](double a, double b) {
            // Its root goes into the jaw
            const double angle = (1 - a) * kPi, root = softly((b - 0.4) / 0.6), wide = 0.6 * (b < 0.25 ? 0.8 : 1), x = middle + std::cos(angle) * wide, y = mix(kEnds, kGums + 0.25, b);
            const double out = 0.12 + std::sin(angle) * mix(b < 0.25 ? 0.35 : 0.5, 0.05, root);
            return Bent{Skull::to(skull.place(x, y, mix(face(middle, -4.9), face(x, y), root) + out)), mix(0.78, 1, b)};
        });
    }
    make.add_foot(Skull::kX, Skull::kY, 6, 5, true);
}

}  // namespace beyond
