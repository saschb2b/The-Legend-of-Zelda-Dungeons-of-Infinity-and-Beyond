// The two pedestals that Link climbs from behind: that of a Kinstone, and the machine that charges rods.
#include <algorithm>
#include <cmath>
#include <utility>

#include "view/all_around.h"
#include "view/models.h"
#include "view/models_parts.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kHigh = 13.2;             // where whatever lies on them has its place (kPieceTable)
constexpr double kLeft = 8.4, kRight = 23.6;  // between them are the steps

double top_line(double row) { return drawn_line(row, kHigh); }

// Three of them behind it, the highest one last. They are flat, so that one sees from the front that there are some, and between them and the arms
// beside them it is dark.
void add_steps(Modeller& to, double front, const Paint& tread, const Paint& riser, const Paint& dark) {
    constexpr int kSteps = 3;
    constexpr double kBack = 1.4, kRise = 1.4;
    const double deep = (front - kBack) / kSteps;
    if (AllAround::is_on()) {
        // Whoever stands behind it sees how high it is. So there they go up from the floor (Props::find_spot lifts who climbs them).
        for (int i = 0; i < kSteps; i++) {
            const double far = kBack + i * deep, high = (kHigh - 0.2) * (i + 1) / kSteps;
            to.block({kLeft - 1.4, far + 0.5, 0}, {kRight + 1.4, front + 0.6, high - 0.7}, 0.3, riser);
            to.block({kLeft - 1.2, far, high - 1.3}, {kRight + 1.2, far + deep + 1, high}, 0.5, tread);
        }
        return;
    }
    to.block({kLeft - 1.4, kBack - 0.6, 0}, {kRight + 1.4, front + 0.6, kHigh - kSteps * kRise - 1.6}, 0.3, dark);
    for (int i = 0; i < kSteps; i++) {
        const double far = kBack + i * deep, high = kHigh - 0.2 - (kSteps - i) * kRise + 0.6;
        to.block({kLeft, far, 0}, {kRight, far + deep + 0.4, high - 0.5}, 0.3, riser);
        to.block({kLeft + 0.3, far + 0.9, high - 1}, {kRight - 0.3, far + deep + 0.2, high}, 0.5, tread);
    }
}

// The same on the left and on the right
template <typename Add>
void on_both_sides(Add&& add) {
    for (const bool right : {false, true}) add([right](double x) { return right ? 32 - x : x; });
}

// A block between a place on its left and one on its right, whichever of them comes first
struct Sides {
    double from, until;
};
template <typename Place>
Sides sides_of(Place&& x, double one, double other) { return {std::min(x(one), x(other)), std::max(x(one), x(other))}; }

// Keep one normal over a cut and light the whole stone continuously across adjacent cuts.
void facet(Modeller& to, const Vector (&points)[4], Paint paint) {
    const Vector way = cross(points[2] - points[0], points[3] - points[1]);
    Modeller::Skin corners[4];
    for (int i = 0; i < 4; i++) {
        corners[i].at = points[i];
        corners[i].facing = way;
    }
    paint.foot = 1;
    to.face(corners, paint);
}

// The same slope on the front and sides. The inscription is cut into the grey of the stone.
void add_kinstone_pedestal(Modeller& to) {
    const Paint top{12, 12, Matter::kStone}, edge{4, 10, Matter::kMarble}, grey{1, 10, Matter::kStone},
                lip{12, 12, Matter::kMarble}, shade{1, 10, Matter::kStone, 0.6}, cut{6, 24, Matter::kRough, 0.44};
    constexpr double back = 1.2, steps = 13.2, front = 27.7, corner = 24.3;
    const double base = to.is_fine() ? 0.6 : 0, high = kHigh - base;
    // The top turns round the three treads. The back is open only between the two stair cheeks.
    constexpr Dot low[] = {{0.5, back}, {0.5, 27.2}, {7.5, 31.6}, {24.5, 31.6}, {31.5, 27.2}, {31.5, back}};
    constexpr Dot upper[] = {{4.5, back}, {4.5, corner}, {7.5, front}, {24.5, front}, {27.5, corner}, {27.5, back}};
    for (int i = 0; i < 5; i++) {
        const Dot a = low[i], b = low[i + 1], c = upper[i + 1], d = upper[i];
        if (base > 0) facet(to, {{a.x, a.y, 0}, {a.x, a.y, base}, {b.x, b.y, base}, {b.x, b.y, 0}}, shade);
        if (i != 2) facet(to, {{a.x, a.y, base}, {d.x, d.y, kHigh}, {c.x, c.y, kHigh}, {b.x, b.y, base}}, grey);
    }
    const auto flat = [&](double l, double r, double y, double end, double z) {
        facet(to, {{l, y, z}, {r, y, z}, {r, end, z}, {l, end, z}}, top);
    };
    for (int i = 0; i < 3; i++) {
        const double y = back + i * 4, z = kHigh * i / 3, next = kHigh * (i + 1) / 3;
        facet(to, {{kLeft, y, z}, {kRight, y, z}, {kRight, y, next}, {kLeft, y, next}}, shade);
        // The narrow worn nose of each tread separates it from the tread behind.
        facet(to, {{kLeft, y, next}, {kRight, y, next}, {kRight, y + 0.6, next}, {kLeft, y + 0.6, next}}, shade);
        flat(kLeft, kRight, y + 0.6, y + 4, next);
        if (i == 2) continue;
        facet(to, {{kLeft, y, next}, {kLeft, y + 4, next}, {kLeft, y + 4, kHigh}, {kLeft, y, kHigh}}, cut);
        facet(to, {{kRight, y, kHigh}, {kRight, y + 4, kHigh}, {kRight, y + 4, next}, {kRight, y, next}}, cut);
    }
    for (int i : {0, 5}) {
        const double x = i ? kRight : kLeft;
        const Vector a{low[i].x, back, 0}, b{x, back, 0}, c{x, back, kHigh}, d{upper[i].x, back, kHigh};
        if (i) facet(to, {b, a, d, c}, grey);
        else facet(to, {a, b, c, d}, grey);
    }
    // A rubbed bead ends on either side of the notch.
    constexpr Dot outside[] = {{8, 3.5}, {5.4, 3.5}, {5.4, 23.8}, {8.1, 26.7}, {23.9, 26.7}, {26.6, 23.8}, {26.6, 3.5}, {24, 3.5}};
    constexpr Dot inside[] = {{8, 4.7}, {6.6, 4.7}, {6.6, 23.4}, {8.6, 25.5}, {23.4, 25.5}, {25.4, 23.4}, {25.4, 4.7}, {24, 4.7}};
    const auto bead = [&](int i, double t) {
        return Vector{outside[i].x * (1 - t) + inside[i].x * t, outside[i].y * (1 - t) + inside[i].y * t, kHigh + 1.8 * t * (1 - t)};
    };
    // The top stops at the bead on both sides. The return at each end is a rounded cap.
    constexpr Dot border[] = {{kLeft, back}, {4.5, back}, {4.5, corner}, {7.5, front}, {24.5, front}, {27.5, corner}, {27.5, back}, {kRight, back}};
    const auto at = [](Dot p) { return Vector{p.x, p.y, kHigh}; };
    for (int i = 0; i < 7; i++) {
        facet(to, {at(border[i]), bead(i, 0), bead(i + 1, 0), at(border[i + 1])}, top);
        const int strips = to.is_fine() ? 4 : 2;
        for (int j = 0; j < strips; j++) {
            const double a = static_cast<double>(j) / strips, b = static_cast<double>(j + 1) / strips;
            facet(to, {bead(i, a), bead(i, b), bead(i + 1, b), bead(i + 1, a)}, edge);
        }
    }
    for (int i : {0, 7}) {
        const double x = i ? kRight : kLeft;
        const Vector a = at(border[i]), b = bead(i, 0), c = bead(i, 1), d{x, 4.7, kHigh};
        if (i) {
            facet(to, {a, d, c, b}, top);
        } else {
            facet(to, {a, b, c, d}, top);
        }
        const int strips = to.is_fine() ? 4 : 2;
        for (int j = 0; j < strips / 2; j++) {
            const double u = static_cast<double>(j) / strips, v = static_cast<double>(j + 1) / strips;
            if (i) facet(to, {bead(i, u), bead(i, 1 - u), bead(i, 1 - v), bead(i, v)}, edge);
            else facet(to, {bead(i, 1 - u), bead(i, u), bead(i, v), bead(i, 1 - v)}, edge);
        }
    }
    flat(6.6, kLeft, 4.7, steps, kHigh);
    flat(kRight, 25.4, 4.7, steps, kHigh);
    flat(6.6, 25.4, steps, 23.4, kHigh);
    facet(to, {bead(2, 1), bead(5, 1), bead(4, 1), bead(3, 1)}, top);
    Modeller face = to.laid({0, front, kHigh}, {0, 3.9 / high, -1}, {0, 1, 3.9 / high});
    const auto field = [&](double l, double r, double y, double end, double from, double until, const Paint& colour) {
        facet(face, {{l, y, from}, {r, y, from}, {r, end, until}, {l, end, until}}, colour);
    };
    field(7.5, 24.5, 0, 2, 0, 0, grey);
    field(7.5, 24.5, 10.6, high, 0, 0, grey);
    field(7.5, 8.3, 2, 10.6, 0, 0, grey);
    field(23.7, 24.5, 2, 10.6, 0, 0, grey);
    constexpr double inset = -0.5;
    facet(face, {{8.3, 2, 0}, {23.7, 2, 0}, {23, 2.8, inset}, {9, 2.8, inset}}, cut);
    facet(face, {{8.3, 2, 0}, {9, 2.8, inset}, {9, 10, inset}, {8.3, 10.6, 0}}, shade);
    facet(face, {{23, 2.8, inset}, {23.7, 2, 0}, {23.7, 10.6, 0}, {23, 10, inset}}, shade);
    facet(face, {{9, 10, inset}, {23, 10, inset}, {23.7, 10.6, 0}, {8.3, 10.6, 0}}, lip);
    // Two lines of seven strokes, staggered four and three. The lower bank of each cut catches the light.
    for (int row = 0; row < 2; row++) {
        const double first = 2.8 + row * 3.6;
        for (int i = 0; i < 7; i++) {
            const double x = 9 + i * 2, y = first + 0.51 + (i % 2) * 0.96;
            if (!to.is_fine()) {
                // In the distance the two banks meet flush with the ground of the inscription.
                field(x, x + 2, first, y, inset, inset, grey);
                field(x, x + 2, y, y + 0.91, inset, inset, cut);
                field(x, x + 2, y + 0.91, y + 1.62, inset, inset, lip);
                field(x, x + 2, y + 1.62, first + 3.6, inset, inset, grey);
                continue;
            }
            // Each end runs out into the stone. The middle of the stroke has a flat bottom.
            field(x, x + 2, first, y, inset, inset, grey);
            field(x, x + 2, y + 1.62, first + 3.6, inset, inset, grey);
            const auto across = [&](int k, bool lower) {
                const double t = k == 1 ? 0.26 : k == 2 ? 0.74 : k / 3.0;
                const bool deep = k == 1 || k == 2;
                return Vector{x + t * 2, y + (lower ? 1.03 : 0.73), inset - (deep ? 0.42 : 0)};
            };
            for (int j = 0; j < 3; j++) {
                const Vector a = across(j, false), b = across(j + 1, false), c = across(j + 1, true), d = across(j, true);
                facet(face, {{a.x, y, inset}, {b.x, y, inset}, b, a}, cut);
                facet(face, {a, b, c, d}, shade);
                facet(face, {d, c, {c.x, y + 1.62, inset}, {d.x, y + 1.62, inset}}, lip);
            }
        }
    }
}

// A chest of dark steel. A black horseshoe lies around the pale dish that a rod is held over, and in its front shine five blue lights.
void add_charger(Modeller& to) {
    const Paint iron = painted(PaintBox::kDullSteel, Matter::kSteel, 0.7), casing = painted(PaintBox::kDullSteel, Matter::kSteel, 0.74, 0.6), black{0, 31, Matter::kRough, 0.35, 0.9}, edge{1, 2, Matter::kSteel, 0.8}, white{6, 3, Matter::kSteel, 0.95};
    const Paint dish{12, 14, Matter::kSteel, 0.8}, tread{12, 4, Matter::kSteel, 0.7}, riser{10, 3, Matter::kSteel, 0.4}, blue{9, 23, Matter::kRough, 0.8}, lamp = painted(PaintBox::kPaleGlass, Matter::kFire);
    constexpr double kBack = 1.2, kCore = kHigh - 2.8;
    const double steps = top_line(9.6), corner = top_line(17.4), front = top_line(20.6), before = top_line(22.4);
    // Its parts are plates on a black body. What one sees between them is the horseshoe.
    if (AllAround::is_on()) {
        // Its steps go down to the floor between them, and its flanks have plates as well.
        for (const auto& [from, until] : {std::pair{0.9, kLeft - 1.4}, {kRight + 1.4, 31.1}}) to.block({from, kBack, 0}, {until, before + 1.4, kCore}, 0.4, black);
        to.block({0.9, steps, 0}, {31.1, before + 1.4, kCore}, 0.4, black);
        for (const double x : {0.9, 31.1}) {
            for (const auto& [from, until] : {std::pair{kBack + 0.8, top_line(8.6)}, {top_line(10.4), top_line(16.4)}, {top_line(18), before}}) to.block({x - 0.8, from, 1.4}, {x + 0.8, until, kCore - 1.8}, 0.7, casing);
        }
    } else {
        to.block({0.9, kBack, 0}, {31.1, 30.4, 4}, 0.4, black);
        to.block({0.9, kBack, 3}, {31.1, before + 1.4, kCore}, 0.4, black);
    }
    add_steps(to, steps, tread, riser, black);
    on_both_sides([&](const auto& x) {
        // Its sides are three thick shells behind each other. The last one is the front corner.
        const Sides shell = sides_of(x, 0.5, 3.2), rim = sides_of(x, 0.7, 3), arm = sides_of(x, 5.7, kLeft - 0.9), block = sides_of(x, 5.8, kLeft - 1);
        to.block({shell.from, kBack, kCore - 1.2}, {shell.until, top_line(8.6), kHigh - 0.6}, 0.9, casing);
        to.block({rim.from, kBack + 0.2, kHigh - 1.4}, {rim.until, top_line(3.6), kHigh}, 0.6, edge);
        to.block({shell.from, top_line(10.4), kCore - 1.2}, {shell.until, top_line(16.4), kHigh - 0.6}, 0.9, casing);
        // Beside the steps the part inside of the horseshoe goes on to its back.
        to.block({arm.from, kBack, kCore - 0.6}, {arm.until, steps + 1, kHigh}, 0.7, iron);
        to.block({block.from, kBack + 0.3, kHigh - 0.6}, {block.until, top_line(5.6), kHigh + 0.9}, 0.5, white);
    });
    to.plate({{5.7, steps}, {26.3, steps}, {26.3, corner}, {24.2, front}, {7.8, front}, {5.7, corner}}, {16, 17}, kCore - 0.6, kHigh, 0.9, iron);
    const auto oval_at = [](double in) { return rounded(6.9 + in, top_line(11.2) + in, 25.1 - in, top_line(19) - in, 3.6 - in * 0.6); };
    const Dot middle{16, top_line(15.1)};
    to.plate(oval_at(0), middle, kHigh - 0.4, kHigh + 0.9, 0.6, white);
    to.plate(oval_at(1.3), middle, kHigh + 0.5, kHigh + 0.95, 0.2, dish, -0.7);
    // Its front, as it is drawn: a broad foot whose corners are braced with rods
    Modeller seen = as_statue(to, before + 1.4, 31.8);
    const Outline face = {{5, 23}, {27, 23}, {31, 26}, {31.3, 31.4}, {0.7, 31.4}, {1, 26}};
    on_both_sides([&](const auto& x) {
        const Sides shell = sides_of(x, 0.6, 3.7);
        seen.block({shell.from, 19.2, -3}, {shell.until, 25, -0.4}, 1, casing);
    });
    seen.plate(face, {16, 27}, -0.3, 0.4, 0.7, iron);
    on_both_sides([&](const auto& x) {
        seen.rod({{{x(5.5), 21.2, 0.1}, 0.55}, {{x(5.3), 22.8, 0.5}, 0.6}, {{x(2.3), 25.8, 0.5}, 0.6}, {{x(1.5), 28.8, 0.4}, 0.55}}, edge);
        seen.ball({x(5), 29, 0.6}, {1, 1, 0.7}, edge);
    });
    seen.plate({{5.6, 20.6}, {26.4, 20.6}, {25.3, 26.6}, {6.7, 26.6}}, {16, 24}, -1, 0.7, 0.3, black);
    seen.block({7.9, 22.9, 0.4}, {24.1, 27, 1.4}, 0.4, blue);
    for (int i = 0; i < 5; i++) {
        const double x = 8.95 + i * 3;
        seen.block({x, 23.8, 1.1}, {x + 2.1, 26.1, 1.6}, 0.15, black);
        seen.block({x, 23.8, 1.3}, {x + 2.1, 25.1, 2}, 0.4, lamp);
    }
    seen.block({7.4, 26.9, 0.2}, {24.6, 27.9, 1}, 0.4, edge);
    seen.ball({16, 28.9, 0.5}, {1, 0.7, 0.6}, edge);
    // Notches between its feet
    for (const double x : {3.6, 8.5, 12.5, 16.0, 19.5, 23.5, 28.4}) seen.block({x - 0.5, 30.1, 0}, {x + 0.5, 31.8, 0.6}, 0.1, black);
}

constexpr int kBasin = 28, kKinstone = 32, kCharger = 36;

}  // namespace

double slender_from(int column, int row) { return row == 0 && column == kBasin ? 7.5 : 0; }

Model find_station_model(int column) {
    return column == kBasin ? add_fairy_basin : column == kKinstone ? add_kinstone_pedestal : column == kCharger ? add_charger : nullptr;
}

}  // namespace beyond
