#include "view/snow_globes.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "view/all_around.h"
#include "view/arcade_joinery.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/props.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
constexpr double kPi = 3.14159265358979323846;

// The colour of one pixel of its picture. None of them may belong to a black line: those are taken out (outlines.h).
Paint pixel(int column, int row, Matter::Kind matter, double light = 1, double foot = 0.75, uint8_t flags = 0) { return {column + 0.5, row + 0.5, matter, light, foot, flags}; }

// --- The ball --------------------------------------------------------------------------------------------------------

constexpr double kX = kGlobeMiddle.x, kY = kGlobeMiddle.y, kHigh = kGlobeMiddle.z, kRadius = 6.15;
constexpr double kInside = 5.8, kSnow = -3.6;  // the snow lies up to there, from the middle

// A place on the glass as one sees it: so far from its middle to the right and up in the picture, and on its near or its far side.
Vector on_glass(double angle, double far, bool near) {
    const double x = std::cos(angle) * far, up = std::sin(angle) * far, out = std::sqrt(std::max(kRadius * kRadius - far * far, 0.0)) * (near ? 1 : -1);
    return {kX + x, kY - up * kTowardsZ + out * kTowardsY, kHigh + up * kTowardsY + out * kTowardsZ};
}

// Faces that only make darker what is behind them, or brighter in a colour.
class Glass {
public:
    Glass(const SolidPlace& place, bool fine, std::vector<Corner>& to) : place_(place), fine_(fine), to_(to) {}

    struct Ring {
        double far, strong;
    };
    // Rings from the outermost to the innermost, between two angles, and as strong as `much` says there. Without a colour they make darker.
    template <typename Much>
    void add(const std::vector<Ring>& rings, bool near, double from, double till, int pieces, const Paint* colour, Much&& much) {
        for (size_t i = 0; i + 1 < rings.size(); i++) {
            for (int piece = 0; piece < pieces; piece++) {
                for (int corner = 0; corner < 4; corner++) {
                    const Ring& ring = rings[i + static_cast<size_t>(corner / 2)];
                    const double part = static_cast<double>(piece + corner % 2) / pieces, angle = from + (till - from) * part;
                    put(on_glass(angle, ring.far, near), 0, 0, ring.strong * much(angle, part), colour);
                }
            }
        }
    }
    void add_around(const std::vector<Ring>& rings, bool near, const Paint* colour) {
        // From the left over the top, as the hands of a clock go
        add(rings, near, kPi, -kPi, fine_ ? 24 : 16, colour, [&](double angle, double) { return colour && near ? 0.78 + 0.22 * std::cos(2 * angle + kPi / 2) : 1.0; });
    }
    // Clear glass in the light, a little darker where the ball curves under the snow.
    void add_ball() {
        const int pieces = fine_ ? 24 : 16, rows = pieces / 2;
        for (int row = 0; row < rows; row++) {
            for (int piece = 0; piece < pieces; piece++) {
                for (int corner = 0; corner < 4; corner++) {
                    const double turn = 2 * kPi * (piece + corner % 2) / pieces, up = kPi * ((row + corner / 2) / static_cast<double>(rows) - 0.5);
                    put({kX + std::cos(turn) * std::cos(up) * kRadius, kY + std::sin(turn) * std::cos(up) * kRadius, kHigh + std::sin(up) * kRadius}, 0, 0, 0.11 - 0.07 * std::sin(up), nullptr);
                }
            }
        }
    }
    // Soft shade on the snow below what stands there
    void add_shade(const Vector& at, double wide, double deep, double strong) {
        constexpr Ring kRings[] = {{1, 0}, {0.75, 0.4}, {0.4, 1}, {0, 1}};
        const int pieces = fine_ ? 16 : 10;
        for (size_t i = 0; i + 1 < std::size(kRings); i++) {
            for (int piece = 0; piece < pieces; piece++) {
                for (int corner = 0; corner < 4; corner++) {
                    const Ring& ring = kRings[i + static_cast<size_t>(corner / 2)];
                    const double angle = 2 * kPi * (piece + corner % 2) / pieces;
                    put({at.x - std::cos(angle) * wide * ring.far, at.y - std::sin(angle) * deep * ring.far, at.z}, 0, 0, ring.strong * strong, nullptr);
                }
            }
        }
    }
    // A round one that is soft at its edge
    void add_dot(const Vector& at, double size, double strong, const Paint& colour) {
        for (int corner = 0; corner < 4; corner++) {
            const double across = corner % 2 ? 1 : -1, up = corner / 2 ? -1 : 1;
            put({at.x + across * size, at.y - up * size * kTowardsZ, at.z + up * size * kTowardsY}, across, up, strong, &colour);
        }
    }

private:
    void put(const Vector& at, double across, double up, double strong, const Paint* colour) {
        const int kind = static_cast<int>(Matter::kShade) | (colour ? kGleams : 0);
        const Paint paint = colour ? *colour : painted(PaintBox::kBlack, Matter::kShade);
        const bool is_own = paint.column < Props::kOnCanvas;
        to_.push_back({static_cast<float>(place_.x + at.x), static_cast<float>(place_.y + at.y), static_cast<float>(place_.z + at.z), body_colour(across, up, 255 * std::clamp(strong, 0.0, 1.0), kind),
                       static_cast<float>(paint.column + (is_own ? place_.u : 0)), static_cast<float>(paint.row + (is_own ? place_.v : 0) + Modeller::kPlain)});
    }

    const SolidPlace& place_;
    const bool fine_;
    std::vector<Corner>& to_;
};

// What is in there leans back, for the camera looks down on it and the game shows it from the front.
Modeller inside(const Modeller& to, double lean, double size) {
    return to.laid({kX, kY + 1.1, kHigh + kSnow + 0.6}, {0, std::cos(lean), std::sin(lean)}, {0, -std::sin(lean), std::cos(lean)}).sized({0, 0, 0}, size);
}

void add_silver_foot(Modeller& to) {
    const Paint silver = pixel(7, 11, Matter::kSteel, 0.95);
    // Today one never sees the ball from behind. That is there for its shadow.
    if (!AllAround::is_on()) to.surface(1, 1, silver, [](double across, double below) { return Vector{kX + 5 - 10 * across, kY - 1, 12.4 - 11 * below}; });
    to.turned(kX, kY, {{4.3, 0}, {4.4, 0.3}, {4.4, 0.9}, {3.7, 1.3}, {3.3, 1.9}, {3.6, 2.6}}, silver);
}

// Up to the glass in the lower part of the ball
void add_snow(Modeller& to) {
    const Paint snow = pixel(7, 10, Matter::kCloth, 0.86, 0.62);
    const auto wide = [](double z) { return std::sqrt(kInside * kInside - z * z); };
    to.turned(kX, kY, {{wide(-5.4), kHigh - 5.4}, {wide(-4.9), kHigh - 4.9}, {wide(-4.2), kHigh - 4.2}, {wide(kSnow), kHigh + kSnow}, {3.7, kHigh + kSnow + 0.35}, {2.0, kHigh + kSnow + 0.7}, {0.01, kHigh + kSnow + 0.8}}, snow);
}

// Two balls of snow with a black hat, a golden nose, buttons of coal and two twigs. As in the game he looks a little to the left.
void add_snowman(Modeller& to) {
    const Paint snow = pixel(7, 10, Matter::kCloth, 1, 0.55), coal = painted(PaintBox::kBlack, Matter::kClay, 1.1), gold = pixel(7, 5, Matter::kClay), twig = pixel(4, 7, Matter::kWood);
    const bool fine = to.is_fine();
    for (const double side : {-1.0, 1.0}) {
        to.rod({{{side * 1.6, 0.2, 2.1}, 0.34}, {{side * 3.0, 0.5, 2.7}, 0.3}, {{side * 4.1, 0.6, 3.7}, 0.2}}, twig);
        if (fine) to.rod({{{side * 3.2, 0.5, 2.9}, 0.22}, {{side * 4.3, 0.6, 2.9}, 0.12}}, twig);
    }
    to.ball({0, 0, 1.6}, {2.4, 2.3, 2.1}, snow);
    for (const double z : {1.1, 2.3}) to.ball({-0.45, 2.05 - 0.3 * std::fabs(z - 1.5), z + 0.35}, {0.42, 0.42, 0.42}, coal);
    to.ball({0, 0, 4.3}, {1.65, 1.6, 1.5}, snow);
    to.rod({{{-0.35, 1.3, 4.1}, 0.44}, {{-0.75, 2.7, 3.9}, 0.12}}, gold);
    to.turned(0, 0, {{1.9, 5.15}, {2.1, 5.35}, {2.0, 5.6}, {1.2, 5.7}}, coal);
    to.turned(0, 0, {{1.25, 5.6}, {1.2, 6.9}, {1.0, 7.15}, {0.01, 7.2}}, coal);
}

// A fir: three skirts of dark green twigs, one above the other, with snow along their edges, and below them a little of its trunk. Between two twigs the
// edge of a skirt is higher and further in.
void add_tree(Modeller& to) {
    struct Skirt {
        double wide, foot, narrow, top;
    };
    constexpr Skirt kSkirts[] = {{3.8, 1.4, 1.0, 4.3}, {2.95, 3.2, 0.7, 5.7}, {2.0, 4.85, 0.02, 7.6}};
    const bool around = AllAround::is_on();
    const int kTwigs = around ? 13 : 7;       // on the side that one sees, so one is in the middle
    const double kFrom = around ? 2 : 1.1;    // of half a circle
    constexpr double kDroop = 0.45;
    const auto green = [](double light) { return painted(PaintBox::kDarkGreen, Matter::kCloth, light, 0.7); };
    const Paint trunk = pixel(7, 9, Matter::kWood), snow = pixel(7, 10, Matter::kCloth, 1, 0.9);
    to.turned(0, 0, {{1.0, -0.5}, {0.85, 2.4}}, trunk);
    for (const Skirt& skirt : kSkirts) {
        const auto tip = [&](double across) { return 0.5 - 0.5 * std::cos(2 * kPi * kTwigs * across); };
        const auto at = [&](double across, double up, double over) {
            const double angle = kPi * (0.5 + kFrom / 2 - kFrom * across), edge = tip(across) * (1 - up) * (around ? 1 : std::max(std::sin(angle), 0.0)), wide = skirt.wide * (0.84 + 0.16 * edge);
            const double far = skirt.narrow + (wide - skirt.narrow) * std::pow(1 - up, 1.25) + over;
            return Vector{std::cos(angle) * far, std::sin(angle) * far, skirt.foot + (skirt.top - skirt.foot) * up - kDroop * edge};
        };
        constexpr double kShade = 0.45, kBeyond = 0.03;  // from there on it lies in the shade of the next one, and so far over its edge lies the snow
        to.surface(2 * kTwigs, 1, green(0.60), [&](double across, double below) { return at(across, 1 - (1 - kShade) * below, 0); });
        to.surface(2 * kTwigs, 1, green(0.94), [&](double across, double below) { return at(across, kShade * (1 - below), 0); });
        to.surface(2 * kTwigs, 1, snow, [&](double across, double below) { return at(across, (0.03 + 0.17 * tip(across)) * (1 - below) - kBeyond * below, 0.06); });
    }
    to.ball({0, 0, 7.45}, {0.4, 0.4, 0.45}, snow);
}

// What the near side of the glass adds.
void add_light(Glass& glass) {
    const Paint pale = pixel(2, 5, Matter::kShade), white = pixel(7, 10, Matter::kShade);
    if (AllAround::is_on()) glass.add_around({{kRadius, 0.10}, {5.9, 0.05}, {5.6, 0}}, true, nullptr);
    else {
        glass.add_around({{kRadius, 0.26}, {5.7, 0.12}, {5.2, 0}}, true, nullptr);
        glass.add_around({{kRadius, 0.04}, {5.75, 0.12}, {5.2, 0.05}, {4.3, 0}}, true, &pale);
    }
    // The light of a window at its upper left, and what comes back from below
    const auto ends = [](double, double part) { return std::min({1.0, part * 4, (1 - part) * 4}); };
    glass.add({{5.25, 0}, {4.85, 0.46}, {4.1, 0.28}, {3.7, 0}}, true, kPi * 0.92, kPi * 0.62, 8, &white, ends);
    glass.add({{5.3, 0}, {4.9, 0.19}, {4.5, 0}}, true, -kPi * 0.12, -kPi * 0.36, 6, &white, ends);
    glass.add_dot(on_glass(kPi * 0.59, 4.9, true), 0.65, 0.64, white);
}

void add_globe(Modeller& to, ThingShape shape, Glass* glass) {
    const Paint pale = pixel(2, 5, Matter::kShade);
    const bool around = AllAround::is_on();
    add_silver_foot(to);
    if (glass && !around) {
        glass->add_around({{kRadius, 0.46}, {5.3, 0.40}, {3.2, 0.36}, {0, 0.36}}, false, nullptr);
        glass->add_around({{kRadius, 0.09}, {5.3, 0.07}, {3.2, 0.05}, {0, 0.05}}, false, &pale);
    }
    add_snow(to);
    if (glass) glass->add_shade({kX, kY + (around ? 0 : 1.5), kHigh + kSnow + 0.8}, 3.3, around ? 3.3 : 2.5, 0.42);
    if (shape == ThingShape::kSnowmanGlobe) {
        Modeller in = inside(to, around ? 0 : 0.34, around ? 1.05 : 1.22);
        add_snowman(in);
    } else {
        Modeller in = inside(to, around ? 0 : 0.75, around ? 0.98 : 1.03);
        add_tree(in);
    }
    if (!glass) return;
    if (around) glass->add_ball();
    else add_light(*glass);
}

// Each sinks from under the glass down to the snow, sways a little, and is only seen on the way.
void add_flakes(const SolidPlace& place, std::vector<Corner>& to) {
    constexpr double kAcross[kFlakes] = {-3.9, 1.4, 4.1, -1.7, 2.9, -0.2}, kNear = 0.62;
    const Paint white = pixel(7, 10, Matter::kShade);
    Glass glass(place, true, to);
    for (int step = 0; step < kFlakeSteps; step++) {
        for (int i = 0; i < kFlakes; i++) {
            const double part = std::fmod(static_cast<double>(step) / kFlakeSteps + i * 0.618, 1.0), across = kAcross[i] + 0.4 * std::sin(2 * kPi * (part + i * 0.37));
            const double from = std::sqrt(5.4 * 5.4 - across * across), up = from + (-1.6 - 0.35 * i - from) * part, far = std::hypot(across, up);
            const Vector outer = on_glass(std::atan2(up, across), far, true), middle{kX + across, kY - up * kTowardsZ, kHigh + up * kTowardsY};
            glass.add_dot(middle + (outer - middle) * kNear, 0.5, 0.85 * std::min({1.0, part * 7, (1 - part) * 7}), white);
        }
    }
}

// --- Its stand -------------------------------------------------------------------------------------------------------

// Of golden brown wood in a light frame, with two studs and a clasp of gold where the ball was, and a golden plate on its front. It is as low as
// that of a pot, for one walks over it.
void add_stand(Modeller& to) {
    constexpr double kTop = 2;
    const Dot middle{8, -8};
    const auto paint = [](int column, int row, Matter::Kind matter, double light = 1) { return pixel(column, row, matter, light, 0.7, kLies); };
    const Paint wood = paint(8, 3, Matter::kVarnish), dark = paint(8, 3, Matter::kVarnish, 0.72), frame = paint(1, 5, Matter::kPlaster, 0.70), edge = paint(8, 12, Matter::kPlaster, 0.75), gold = paint(8, 9, Matter::kGold, 1.2);
    to.plate(rounded(0.6, -15.4, 15.4, -0.6, 2.6), middle, 0, kTop - 0.3, 1.2, dark);
    Modeller front = to.upright({0, -0.75, kTop});
    if (to.is_fine()) front.block({2.2, 0.75, 0}, {13.8, 1.75, 0.35}, 0.15, wood);
    front.block({6, 0.6, 0.1}, {10, 1.7, 0.6}, 0.2, gold);
    for (const double x : {3.4, 12.6}) front.ball({x, 1.3, 0.35}, {0.4, 0.4, 0.25}, gold, to.is_fine() ? Modeller::kStud : Modeller::kWhole);
    to.inlaid().plate(rounded(1.2, -14.8, 14.8, -1.5, 2.2), middle, kTop - 0.6, kTop - 0.1, 0.4, edge);
    to.inlaid().plate(rounded(1.6, -14.4, 14.4, -1.9, 2.0), middle, kTop - 0.3, kTop + 0.1, 0.35, frame);
    to.inlaid().plate(rounded(3.3, -13, 12.7, -3.4, 1.8), middle, kTop, kTop + 0.12, 0.12, dark);
    to.inlaid().plate(rounded(3.6, -12.7, 12.4, -3.7, 1.6), middle, kTop, kTop + 0.2, 0.2, wood);
    for (const double x : {5.5, 10.5}) to.turned(x, -10.5, {{0.7, kTop + 0.1}, {0.65, kTop + 0.4}, {0.4, kTop + 0.6}, {0.01, kTop + 0.65}}, gold);
    to.inlaid().plate({{7, -6.2}, {9, -6.2}, {10, -3.9}, {6, -3.9}}, {8, -5}, kTop, kTop + 0.45, 0.2, gold);
}

}  // namespace

void add_snow_globe(ThingShape shape, const SolidPlace& place, bool fine, ShapeFaces& to) {
    const auto foot = [&](double x, double y, double wide, double deep, bool round) { to.feet.push_back({place.x + x, place.y + y, place.z, wide, deep, round}); };
    const auto maker = [&](bool is_fine, std::vector<Corner>& corners) { return Modeller(space_on_floor(place.x, place.y, place.z, place.u, place.v), is_fine, corners); };
    if (shape == ThingShape::kGlobeStand) {
        Modeller stand = maker(fine, to.seen);
        add_stand(stand);
        finish_joinery({}, to);
        // Around it, for it would lie in the shade of its own foot.
        constexpr double kBeside = 8, kDark = 1.5;
        for (const int side : {-1, 1}) {
            foot(8 + side * kBeside, -8, kDark, 7.4 + kDark, false);
            foot(8, -8 + side * (kBeside - 0.4), 7.4 + kDark, kDark, false);
        }
        return;
    }
    Glass glass(place, fine, to.seen);
    Modeller seen = maker(fine, to.seen);
    add_globe(seen, shape, &glass);
    ShapeFaces rough;
    Modeller lighter = maker(false, rough.seen);
    add_globe(lighter, shape, nullptr);
    finish_joinery(rough, to);
    add_flakes(place, to.flakes);
    if (AllAround::is_on()) {
        Glass lit(place, fine, to.flakes);
        add_light(lit);
    }
    foot(kX, kY, 5, 4.4, true);
}

}  // namespace beyond
