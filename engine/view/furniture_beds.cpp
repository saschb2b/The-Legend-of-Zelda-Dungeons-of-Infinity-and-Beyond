#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/furniture.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

Paint wood(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light); }
// On these large plain faces the weave runs with the ticking (body_shaders.h).
constexpr uint8_t kFineWeave = 128;
Paint cloth(PaintBox::Colour colour, double light = 1, double foot = 0.85) { return painted(colour, Matter::kCloth, light, foot, kFineWeave); }

// Two posts with round heads, and between them a low arch of boards
void add_head(Modeller& to) {
    constexpr double kY = 6.6, kHigh = 24;
    const Paint board = wood(Box::kDark, 1.05), light = wood(Box::kBrown, 1.05), shade = wood(Box::kUmber, 1.05);
    Modeller front = to.upright({16, kY + 0.6, 0});
    Outline outline{{-13.4, -3}, {-13.4, 7 - kHigh}, {-9.4, 5.4 - kHigh}, {-7.6, 2 - kHigh}, {-5, -kHigh}, {5, -kHigh}, {7.6, 2 - kHigh}, {9.4, 5.4 - kHigh}, {13.4, 7 - kHigh}, {13.4, -3}};
    front.plate(outline, {0, 9 - kHigh}, -1.6, 0.4, 0.6, board);
    front.rod({{{-9.6, 5.2 - kHigh, 0}, 0.8}, {{-7.4, 1.8 - kHigh, 0}, 1}, {{-4.8, 0.2 - kHigh, 0}, 1.1}, {{4.8, 0.2 - kHigh, 0}, 1.1}, {{7.4, 1.8 - kHigh, 0}, 1}, {{9.6, 5.2 - kHigh, 0}, 0.8}}, light);
    front.block({-8, 5.4 - kHigh, 0.2}, {8, 7 - kHigh, 0.7}, 0.2, shade);
    for (const double x : {-12.6, 12.6}) {
        if (!to.is_fine()) {
            to.turned(16 + x, kY + 0.4, {{1.8, 0}, {1.8, 13}, {1.4, 14.2}, {2.86, 17.4}, {2.3, 19.8}, {0.01, 20.95}}, board);
            continue;
        }
        to.turned(16 + x, kY + 0.4, {{1.9, 0}, {1.52, 12.2}, {2.16, 13}, {1.52, 14.2},
                                     {2.6, 15.6}, {2.9, 17.4}, {2.44, 19.5}, {1.5, 20.48}, {0.01, 20.95}}, board);
    }
}
// A plain board on two feet, with a light band along it
void add_end(Modeller& to) {
    constexpr double kY = 46.4, kHigh = 12.4;
    Modeller front = to.upright({16, kY, 0});
    for (const double x : {-12.4, 12.4}) front.block({x - 2.4, -5, -1.8}, {x + 2.4, 0, 0.2}, 0.7, wood(Box::kUmber, 1.05));
    front.block({-15, 1 - kHigh, -2}, {15, -3.2, 0.2}, 0.8, wood(Box::kUmber, 1.15));
    front.block({-15.2, -kHigh, -2.2}, {15.2, 5 - kHigh, 0.5}, 0.9, wood(Box::kDark, 1.05));
    front.rod({{{-13.4, 2 - kHigh, 0.4}, 0.75}, {{13.4, 2 - kHigh, 0.4}, 0.75}}, wood(Box::kBrown, 1.1));
}

// A long hollow in the ticking, between firmer rolls at the two sides.
double mattress(double x, double y) {
    const double hollow = std::exp(-0.022 * x * x - 0.008 * (y - 28) * (y - 28));
    return 12.7 - 1.6 * hollow - 0.8 * std::pow(x / 13.5, 8);
}

// Four short creases meet where the thread pulls the stuffing together. The corners are pinched into the seam.
void add_pillow(Modeller& to, double x) {
    constexpr double kY = 14.25;
    const auto place = [=](double u, double v) {
        const double r = u * u + v * v, across = u * u * u * u, down = v * v * v * v;
        const double diagonal = std::abs(u) - std::abs(v);
        const double tuck = 1.17 * std::exp(-13 * r) + 1.89 * std::exp(-63 * diagonal * diagonal - 4.1 * r);
        const double full = std::sqrt(std::max(0.0, (1 - across) * (1 - down)));
        const double pinch = across * down;
        return Vector{x + 8.65 * u * (1 - 0.19 * down + 0.055 * pinch) - 0.39 * v,
                      kY + 5.37 * v * (1 - 0.25 * across + 0.065 * pinch) + 0.21 * u,
                      14.46 + full * (4.72 - 0.68 * r - tuck) + 0.88 * pinch - 0.45 * v};
    };
    const int n = to.is_fine() ? 16 : 10;
    for (int side = 0; side < 4; side++) {
        to.surface(n, 1, cloth(Box::kGreyLinen, 0.95, 0.59), [&](double along, double up) {
            const double a = 2 * along - 1;
            const Vector edge = side == 0 ? place(a, -1) : side == 1 ? place(1, a) : side == 2 ? place(-a, 1) : place(-1, -a);
            if (up > 0) return edge;
            const double at = x + (edge.x - x) * 0.83, y = kY + (edge.y - kY) * 0.83;
            return Vector{at, y, mattress(at - 16, y) - 0.12};
        });
    }
    to.surface(n, n, cloth(Box::kLinen, 1.11, 0.68), [&](double across, double below) { return place(across * 2 - 1, below * 2 - 1); });
}

// Two rows of pockets, filled a little unevenly. The seams are in the cloth itself.
struct Quilt {
    double start, phase;
    static constexpr double kFoot = 44.12, kHalf = 12.62;

    double head(double u) const { return start - 1.8 * std::cos(u * 3.1) + 0.52 * std::sin(u * 6 + phase); }
    double turn(double u) const { return head(u) + 6.8 + 0.55 * std::sin(u * 7 - phase); }

    Vector top(double u, double t, bool linen) const {
        const double x = kHalf * u, y = linen ? head(u) + (turn(u) - head(u)) * t : turn(u) + (kFoot - turn(u)) * t;
        const double flutes = 0.39 * std::sin(0.54 * x + 0.23 * y + phase) + 0.35 * std::cos(0.34 * x - 0.43 * y);
        const double pocket = std::abs(std::sin(2 * kPi * u));
        const double row = std::abs(std::sin(2 * kPi * t));
        const double filling = linen ? (3.4 - 1.48 * u * u + flutes) * std::sin(kPi * t) : (1.42 + 0.46 * pocket) * row;
        const double depth = 2.82 + 1.25 * pocket + filling + flutes - (linen ? 0 : 1.68 * std::pow(t, 8));
        return {16 + x, y, mattress(x, y) + depth};
    }

    Vector side(double sign, double t, double drop, bool linen) const {
        Vector p = top(sign, t, linen);
        const double wave = std::sin(p.y * 0.87 + phase + sign) + 0.4 * std::sin(p.y * 1.79 + sign);
        p.x += sign * ((3.28 + wave * 0.53) * std::sin(drop * 1.95));
        p.z += (6.2 + 0.94 * wave + 0.39 * sign - p.z) * (1 - std::cos(drop * kPi / 2));
        return p;
    }
};

void add_covers(Modeller& to, const Quilt& quilt) {
    const int columns = to.is_fine() ? 24 : 12, bends = to.is_fine() ? 4 : 3;
    for (bool linen : {false, true}) {
        const int strips = linen ? (to.is_fine() ? 6 : 4) : (to.is_fine() ? 12 : 6);
        const Paint colour = linen ? cloth(Box::kLinen, 1.13, 0.59) : cloth(Box::kSky, 1.19, 0.43);
        for (double sign : {-1.0, 1.0}) {
            const Paint side = linen ? cloth(Box::kLinen, 0.93, 0.54) : cloth(Box::kSky, 0.91, 0.49);
            to.shell(bends, 1, side, [&](double across, double in) {
                Vector p = quilt.side(sign, linen ? 0 : 1, (sign < 0) == linen ? across : 1 - across, linen);
                p.x += (16 + sign * Quilt::kHalf - p.x) * in;
                p.z += (std::min(p.z, mattress(Quilt::kHalf, p.y)) - p.z) * in;
                return p;
            });
            // A hem turns under the hanging side, just clear of the bed rail.
            to.shell(1, strips, side, [&](double across, double below) {
                Vector p = quilt.side(sign, below, 1, linen);
                const double in = sign > 0 ? across : 1 - across;
                p.x += (16 + sign * 14 - p.x) * in;
                p.z += in * 0.64;
                return p;
            });
        }
        // Continue each row around both shoulders. The turn and the top share the same normal.
        const int width = columns + 2 * bends;
        to.shell(width, strips, colour, [&](double across, double below) {
            const double at = across * width - bends;
            if (at < 0) return quilt.side(-1, below, -at / bends, linen);
            if (at > columns) return quilt.side(1, below, (at - columns) / bends, linen);
            return quilt.top(2 * at / columns - 1, below, linen);
        });
    }
    // The white roll curls back under itself. At the far end the blue goes down behind the footboard and up to it, or a line of the mattress would shine there.
    for (bool head : {true, false}) {
        to.shell(columns, head ? 3 : 2, head ? cloth(Box::kLinen, 0.87, 0.46) : cloth(Box::kSea), [&](double across, double below) {
            const double u = (head ? -1 : 1) * (2 * across - 1);
            Vector p = quilt.top(u, head ? 0 : 1, head);
            p.z += (mattress(u * Quilt::kHalf, p.y) - p.z) * below;
            p.y += (head ? -1.08 : 0.16) * std::sin(below * kPi) * (1 - std::pow(u, 6)) + (head ? 0 : 0.32) * below;
            return p;
        });
    }
}

void add_bed(Modeller& to, double turned_down, int seed) {
    add_head(to);
    to.block({2, 8, 3.2}, {30, 44.4, 7.6}, 0.7, wood(Box::kUmber, 1.12));
    to.block({1.8, 8.6, 7.6}, {30.2, 44.4, 10.1}, 0.28, cloth(Box::kGreyLinen));
    to.surface(to.is_fine() ? 10 : 6, 4, cloth(Box::kLinen, 0.99, 0.78), [](double across, double below) {
        const double u = across * 2 - 1, y = 8.6 + 35.8 * below;
        return Vector{16 + 14.2 * u, y, mattress(13.5 * u, y) - 1.8 * std::pow(u, 16)};
    });
    add_pillow(to, 15.6 + 0.8 * chance(seed, 0, 191));
    add_covers(to, {turned_down, 6 * chance(seed, 1, 192)});
    add_end(to);
}
void add_made_bed(Modeller& to, int seed) { add_bed(to, 23.0, seed); }
void add_turned_down_bed(Modeller& to, int seed) { add_bed(to, 28.9, seed); }

// The long rose pillow is pinched at its seam. It has settled in the middle where a head lay.
void bolster(Modeller& to) {
    constexpr double kSeam = 8.19;
    const auto place = [](double u, double v) {
        const double a = u * u, b = v * v, edge = std::sqrt(std::max(0.0, (1 - a * a) * (1 - b * b)));
        const double dent = 1.18 * std::exp(-11 * a - 3.2 * b);
        const double creases = 0.54 * std::cos(u * 8 + 0.41 * v) * (0.46 + b);
        return Vector{16.12 + 11.73 * u * (1 - 0.09 * b) + 0.14 * v, 9.18 + 4.12 * v * (1 - 0.24 * a) - 0.29 * u,
                      kSeam + edge * (3.17 + creases - dent) + 0.37 * a * b - 0.19 * v};
    };
    const int wide = to.is_fine() ? 14 : 8, deep = to.is_fine() ? 8 : 4;
    for (int i = 0; i < 4; i++) {
        to.shell(i % 2 == 0 ? wide : deep, 1, cloth(Box::kDarkRosy, 1.06), [&](double along, double up) {
            const double a = 2 * along - 1;
            const Vector edge = i == 0 ? place(a, -1) : i == 1 ? place(1, a) : i == 2 ? place(-a, 1) : place(-1, -a);
            if (up > 0) return edge;
            return Vector{16 + 0.9 * (edge.x - 16), 9 + 0.85 * (edge.y - 9), 7.11};
        });
    }
    to.surface(wide, deep, cloth(Box::kRosy, 1.13), [&](double u, double v) { return place(2 * u - 1, 2 * v - 1); });
}

// One skin, down to the mattress. The rows gather at the edges so the wool rounds over
// without a seam. The short curls belong to the nap, except where they break the outline.
void sheepskin(Modeller& to, int seed) {
    Paint wool = cloth(Box::kLinen, 1.05, 0.53);
    wool.row -= 0.25;  // distinguishes the nap from the linen thread in body_shaders.h
    const double phase = chance(seed, 0, 291) * 2 * kPi;
    to.surface(to.is_fine() ? 20 : 12, to.is_fine() ? 18 : 10, wool, [&](double across, double below) {
        const double u = std::sin(2.6 * (across - 0.5)) / std::sin(1.3);
        const double v = std::sin(2.6 * (below - 0.5)) / std::sin(1.3);
        const double a = std::pow(u, 6), b = std::pow(v, 6);
        const double wide = u * (13.51 + 0.96 * v * v - 1.84 * b);
        const double deep = v * (10.36 + 0.89 * u * u - 1.75 * a);
        const double angle = std::atan2(deep, wide);
        const double curl = 0.043 * std::sin(12 * angle + phase) + 0.027 * std::sin(17 * angle - phase);
        const double outline = 1 + curl * (a + b - a * b);
        const double x = wide * outline, y = deep * outline;
        const double part = x - 1.32 - 0.29 * y - 0.65 * std::cos(y * 0.36);
        const double hollow = 0.87 * std::exp(-0.094 * part * part - 0.019 * y * y);
        const double full = std::sqrt(std::max(0.0, (1 - a) * (1 - b)));
        const double wave = 0.34 * std::sin(0.47 * x + 0.18 * y + phase) + 0.23 * std::cos(0.51 * y - 0.16 * x);
        return Vector{15.87 + x + 0.32 * v, 27.1 + y + x * 0.067, 7.07 + full * (3.97 + wave - hollow)};
    });
}

void add_low_bed(Modeller& to, int seed) {
    const Paint board = wood(Box::kOchre, 1.05), light = wood(Box::kHoney, 0.95);
    to.block({0.8, 4.54, 0}, {31.2, 36.6, 3.4}, 0.8, wood(Box::kUmber));
    to.block({0.6, 0.8, 0}, {31.4, 4.54, 9}, 0.78, board);
    to.rod({{{1.6, 2.4, 8.8}, 0.9}, {{30.4, 2.4, 8.8}, 0.9}}, light);
    for (double x : {0.5, 28.9}) to.block({x, 4.54, 3.4}, {x + 2.6, 36.6, 6.14}, 0.54, board);
    to.block({2.95, 4.68, 3.4}, {29.05, 36.6, 7.15}, 1.17, cloth(Box::kDarkRosy, 1.06));
    to.block({0.5, 36.6, 0}, {31.5, 39, 6.6}, 0.9, board);
    bolster(to);
    // The fold of linen lies below the pillow and under the wool.
    to.surface(to.is_fine() ? 12 : 6, 5, cloth(Box::kRosy, 1.07), [](double across, double down) {
        const double u = 2 * across - 1, wave = 0.38 * std::sin(7.43 * u) + 0.34 * u;
        return Vector{16 + 13.15 * u, 13.26 + 6.56 * down + wave, 7.12 + (1.57 + wave - 0.6 * u * u) * std::sin(kPi * down)};
    });
    sheepskin(to, seed);
}

constexpr VillageBody kBeds[] = {{50, 80, add_made_bed, 16, 28, 17.5, 20, false}, {54, 80, add_turned_down_bed, 16, 28, 17.5, 20, false}, {58, 80, add_low_bed, 16, 20.6, 17.5, 19.4, false}};

}  // namespace

const VillageBody* find_bed(int column, int row) {
    for (const VillageBody& bed : kBeds) {
        if (bed.column == column && bed.row == row) return &bed;
    }
    return nullptr;
}

}  // namespace beyond
