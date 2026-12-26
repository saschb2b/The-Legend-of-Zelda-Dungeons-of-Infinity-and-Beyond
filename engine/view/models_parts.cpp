#include "view/models_parts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

#include "view/all_around.h"
#include "view/models_backs.h"
#include "view/paint_box.h"
#include "view/sculpted.h"

namespace beyond {

using Paint = Modeller::Paint;

namespace {

constexpr double kBack = 0.9775;  // as_drawn: so far a plane leans back that faces the viewer
constexpr double kDrawn = 32, kAbove = 5.5;  // rows of a drawing, and how many of them are seen above the piece's own tiles

}  // namespace

Modeller as_drawn(const Modeller& to) { return to.leaning({0, kDrawn - kDrawn * std::sin(kBack), kDrawn * std::cos(kBack)}, kBack); }

Modeller as_statue(const Modeller& to, double stands, double high) { return AllAround::is_on() ? to.upright({0, stands, high}) : as_drawn(to); }

double panel_back() { return AllAround::is_on() ? -2.4 : -7; }

Modeller other_side(const Modeller& of) { return of.set({kDrawn, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, 0, -1}); }

void add_under(Modeller& to, const Modeller::Level& foot, const Modeller::Level& top, double round, const Paint& paint) {
    if (!AllAround::is_on()) to.tapered(foot, top, round, paint);
}

double drawn_line(double row, double height) { return (row - kAbove + height * 0.559) / 0.829; }

void add_groove(Modeller& to, const std::vector<Dot>& dots, double z, double wide, const Paint& dark, const Paint& light) {
    // A curve through all of them
    std::vector<Dot> all;
    const int last = static_cast<int>(dots.size()) - 1, steps = to.is_fine() && last > 1 ? 3 : 1;
    const auto of = [&](int i) { return dots[static_cast<size_t>(std::clamp(i, 0, last))]; };
    for (int i = 0; i < last; i++) {
        const Dot before = of(i - 1), from = of(i), until = of(i + 1), after = of(i + 2);
        for (int step = 0; step < steps; step++) {
            const double t = static_cast<double>(step) / steps;
            const auto at = [&](double Dot::*part) {
                return (from.*part * 2 + (until.*part - before.*part) * t + (before.*part * 2 - from.*part * 5 + until.*part * 4 - after.*part) * t * t + (from.*part * 3 - before.*part - until.*part * 3 + after.*part) * t * t * t) * 0.5;
            };
            all.push_back({at(&Dot::x), at(&Dot::y)});
        }
    }
    if (all.empty()) return;
    all.push_back(dots.back());
    const int pieces = static_cast<int>(all.size()) - 1;
    const auto strip = [&](double from, double thick, double lift, const Paint& paint) {
        to.surface(pieces, 1, paint, [&](double across, double below) {
            const int i = static_cast<int>(std::lround(across * pieces));
            const Dot &here = all[static_cast<size_t>(i)], &back = all[static_cast<size_t>(std::max(i - 1, 0))], &next = all[static_cast<size_t>(std::min(i + 1, pieces))];
            const double x = next.x - back.x, y = next.y - back.y, size = std::max(std::hypot(x, y), 1e-6);
            // It ends in a point, and its middle is as wide as it gets.
            const double much = thick * (0.35 + 0.65 * std::min(1.0, 4 * std::min(across, 1 - across))), aside = from + (below - 0.5) * much;
            return Vector{here.x - y / size * aside, here.y + x / size * aside, z + lift};
        });
    };
    strip(0, wide, 0.05, dark);
    if (!to.is_fine()) return;
    const bool flips = all.back().x < all.front().x;
    strip((flips ? -1 : 1) * wide * 0.62, wide * 0.4, 0.06, light);
}

void add_two_rods(Modeller& to, std::initializer_list<Modeller::Knot> left, const Paint& paint) {
    std::vector<Modeller::Knot> knots(left);
    to.rod(knots, paint);
    for (Modeller::Knot& knot : knots) knot.at.x = kDrawn - knot.at.x;
    to.rod(knots, paint);
}

void add_two_plates(Modeller& to, const Outline& left, const Dot& middle, double from, double until, double round, const Paint& paint, double bulge) {
    to.plate(left, middle, from, until, round, paint, bulge);
    to.plate(flipped(left, kDrawn / 2), {kDrawn - middle.x, middle.y}, from, until, round, paint, bulge);
}

void add_two_balls(Modeller& to, const Vector& left, const Vector& size, const Paint& paint) {
    to.ball(left, size, paint);
    to.ball({kDrawn - left.x, left.y, left.z}, size, paint);
}

void add_level_turned(Modeller& to, const Vector& from, bool is_east, const std::vector<Modeller::Ring>& rings, const Paint& paint) {
    constexpr double kPi = 3.14159265358979323846;
    const int columns = to.is_fine() ? 16 : 8, rows = static_cast<int>(rings.size()) - 1;
    const double way = is_east ? 1 : -1;
    to.mantle(columns, rows, paint, [&](double across, double above) {
        const Modeller::Ring& ring = rings[static_cast<size_t>(std::lround(above * rows))];
        const double angle = way * (2 * across - 1) * kPi;
        return Vector{from.x + way * ring.z, from.y + std::sin(angle) * ring.radius, from.z + std::cos(angle) * ring.radius};
    });
}

void add_throne(Modeller& to, const ThroneTones& tones, void (*add_back)(Modeller&, const ThroneTones&)) {
    // What it stands on, and the box of the seat
    to.plate(softened({{3, 9}, {29, 9}, {30.4, 25}, {25, 31.8}, {7, 31.8}, {1.6, 25}}), {16, 20}, 0, 3, 0.8, tones.dark);
    to.plate(softened({{4.4, 9}, {27.6, 9}, {28.6, 25}, {24, 31}, {8, 31}, {3.4, 25}}), {16, 20}, 2.8, 5.4, 0.8, tones.olive);
    Modeller back = as_statue(to, kPanelStands, kPanelHigh);
    add_back(back, tones);
    if (AllAround::is_on()) to.block({4.6, 11.4, 5}, {27.4, 17.6, 12.8}, 0.8, tones.olive);
    const auto seat = [](double in) {
        return Outline{{10 + in, 17.4 + in}, {22 - in, 17.4 + in}, {25 - in, 20.4 + in * 0.7}, {25 - in, 27 - in * 0.8}, {21.4 - in * 0.8, 30.8 - in}, {10.6 + in * 0.8, 30.8 - in}, {7 + in, 27 - in * 0.8}, {7 + in, 20.4 + in * 0.7}};
    };
    const Dot middle{16, 24.1};
    to.plate(softened(seat(-0.3)), middle, 5, 7.6, 0.8, tones.gold);
    to.plate(seat(0), middle, 7.2, 10, 1, tones.pale);
    to.plate(seat(1.9), middle, 9.4, 10.2, 0.3, tones.deep);
    to.plate(softened(seat(2.4)), middle, 9.6, 10.6, 0.8, tones.cloth, 1);
    to.cord(softened(seat(2.3)), 10.3, 0.4, tones.fold);
    // A flower with three leaves
    const auto sewn = [&](double x, double row, double thick) { return Modeller::Knot{{x, drawn_line(row, 11.5), 11.4 - std::hypot(x - 16, (row - 20.6) * 1.2) * 0.1}, thick}; };
    for (const double side : {-1.0, 1.0}) {
        to.rod({sewn(16 + side * 3.2, 18.4, 0.3), sewn(16 + side * 2.6, 20.2, 0.62), sewn(16 + side * 1.2, 21.4, 0.62), sewn(16, 22.4, 0.5)}, tones.fold);
    }
    to.rod({sewn(16, 18.8, 0.28), sewn(16, 20.2, 0.6), sewn(16, 23.6, 0.5)}, tones.fold);
    for (const double x : {3.9, 28.1}) {
        to.block({x - 2.4, 20, 2}, {x + 2.4, 28, 7.4}, 0.7, tones.olive);
        to.block({x - 3, 19.4, 6.8}, {x + 3, 29, 9.2}, 0.7, tones.gold);
        to.block({x - 3, 19.2, 8.8}, {x + 3, 29.2, 12.4}, 0.9, tones.pale);
        to.block({x - 1.7, 20.9, 12}, {x + 1.7, 27.4, 12.8}, 0.4, tones.fold);
        to.block({x - 0.9, 21.8, 12.6}, {x + 0.9, 26.5, 13.3}, 0.4, tones.cloth);
    }
}

void add_basin(Modeller& to) {
    // The bowl is lighter than its plate, and its hollow is dark.
    add_basin(to, {{1, 4, Matter::kStone, 1, 0.8}, {1, 2, Matter::kStone, 0.8}, {1, 30, Matter::kStone, 0.8}, {14, 1, Matter::kSteel, 0.92}, {12, 2, Matter::kSteel},
                   {12, 5, Matter::kIron, 1, 0.9}, {13, 13, Matter::kMarble, 0.5}, {7, 19, Matter::kGold}, {6, 19, Matter::kCrystal}, {7, 20, Matter::kCrystal}});
}
void add_basin(Modeller& to, const BasinTones& tones) {
    const Paint &rim = tones.rim, &hollow = tones.hollow, &dark = tones.depth;
    Paint groove = hollow;
    groove.light *= 0.42;
    constexpr double kMiddle = 16, kDown = 16.8;
    to.block({0.5, 5.2, 0}, {31.5, 32, 2}, 0.7, tones.plate);
    to.block({2.2, 7, 1.8}, {29.8, 30.4, 2.8}, 0.5, tones.plate);
    to.cord(rounded(1.1, 5.9, 30.9, 31.3, 0.8), 1.9, 0.5, tones.edge);
    for (const double x : {2.0, 30.0}) to.block({x - 1.6, 29.2, 1.6}, {x + 1.6, 31.9, 2.8}, 0.4, tones.corner);
    // A place on it: so far around from its front, so far out, and so high
    const auto at = [](double turn, double far, double z) { return Vector{kMiddle + std::sin(turn) * far, kDown + std::cos(turn) * far, z}; };
    // Behind its neck two horns point to the corners of the plate.
    for (const double turn : {-2.3, 2.3}) to.rod({{at(turn, 8.6, 13.4), 1.5}, {at(turn, 12, 14.2), 1.3}, {at(turn, 14.8, 15.2), 0.55}}, rim);
    // Its throat gets narrower, with a step, and is black at its end.
    to.turned(kMiddle, kDown, {{8.4, 14.6}, {8, 12}, {6.8, 8}}, hollow);
    to.turned(kMiddle, kDown, {{6.8, 8}, {6.2, 7.2}, {5.8, 7.4}}, groove);
    to.turned(kMiddle, kDown, {{5.8, 7.4}, {5.4, 7.6}, {4.9, 7.2}}, hollow);
    to.turned(kMiddle, kDown, {{4.9, 7.2}, {4.7, 5}, {0.01, 4.8}}, dark);
    // The belly, with a band around it, and the neck above that in its shade
    to.turned(kMiddle, kDown, {{8, 2.4}, {10.6, 2.8}, {12.8, 4}, {13.2, 6}, {13, 8.2}}, tones.bowl);
    to.turned(kMiddle, kDown, {{13, 8}, {11.8, 9.4}, {10.8, 11.2}, {10.4, 13}}, groove);
    to.turned(kMiddle, kDown, {{12.9, 4.6}, {13.9, 5.2}, {14.3, 6.6}, {14, 7.9}, {13.2, 8.7}, {12.2, 8.9}}, rim);
    for (const double turn : {-1.2, 1.2}) to.rod({{at(turn, 13.4, 8), 1}, {at(turn, 11.9, 11), 1.2}, {at(turn, 10.2, 13.8), 1.3}}, rim);
    to.turned(kMiddle, kDown, {{9.6, 12.3}, {10.8, 13}, {11.1, 14.2}, {10.5, 15.3}, {9.4, 15.7}, {8.4, 15.2}, {8.2, 14.4}}, rim);
    for (const double turn : {-0.84, 0.84, 0.0}) {
        to.ball(at(turn, 11.7, 9.8), {2.5, 1.8, 1.8}, tones.setting);
        to.ball(at(turn, 12.4, 10.2), {1.9, 1.5, 1.5}, tones.gem);
        to.ball(at(turn, 13.2, 10.8), {1, 0.8, 0.7}, tones.gleam);
    }
}

void add_boulder(Modeller& to, const BoulderTones& tones) {
    add_under(to, {5, 9, 27, 28, 0}, {7, 9, 25, 20, 9}, 4, tones.mid);
    // An eye that goes around it sees the same stone lie on the floor and rise from there on all sides.
    const bool is_around = AllAround::is_on();
    Modeller on = (is_around ? to : as_drawn(to)).laid({16, is_around ? 1.0 : 0.0, 0}, {0, 1, 0}, {0, 0, 1});
    const double rises = is_around ? 14 : 5.2;
    // The ridges of its left half, and those of its middle. All but the last go around a knot.
    const auto closed = [](std::initializer_list<Dot> dots, double wide) {
        Strokes strokes;
        for (const Dot& dot : dots) strokes.push_back({dot.x, dot.y, wide});
        strokes.push_back(strokes.front());
        return strokes;
    };
    const Strokes brow = closed({{-4.5, 2.6}, {-4.1, 5.4}, {-2.8, 7.4}, {-4.4, 9}, {-6.5, 9.9}, {-8.5, 8.8}, {-8.8, 7.3}, {-6.8, 5}}, 0.3);
    const Strokes eye = closed({{-7, 11}, {-4.6, 12.1}, {-3.3, 14.8}, {-4.6, 17.3}, {-7.2, 18.8}, {-9.4, 17.3}, {-10, 14.5}, {-9.1, 12}}, 0.31);
    const Strokes top = closed({{-1.9, 3.9}, {1.9, 3.9}, {1.7, 5.7}, {0.7, 6.9}, {-0.7, 6.9}, {-1.7, 5.7}}, 0.27);
    const Strokes middle = closed({{-1.9, 8.9}, {1.9, 8.9}, {2.9, 10.6}, {2.7, 12.8}, {1.1, 14.6}, {-1.1, 14.6}, {-2.7, 12.8}, {-2.9, 10.6}}, 0.3);
    const Strokes below = closed({{-1.9, 16.1}, {1.9, 16.1}, {3.1, 17.4}, {4.4, 19}, {5.1, 21.1}, {3.6, 22.3}, {-3.6, 22.3}, {-5.1, 21.1}, {-4.4, 19}, {-3.1, 17.4}}, 0.31);
    const Strokes leg{{-5, 21.4, 0.28}, {-5.6, 23.4, 0.31}, {-6.3, 25, 0.28}, {-6.6, 26.8, 0.12}};
    // Half of it, at each row of the drawing: broad shoulders, a waist, and two feet with a third one between them, on which it stands
    const auto wide = [](double y) {
        const auto lobe = [&](double middle_y, double tall, double half, double corner) { return half * std::pow(std::max(1 - std::pow(std::fabs(y - middle_y) / tall, corner), 0.0), 0.3); };
        return std::max({lobe(8.6, 8.6, 15.6, 2.6), lobe(20.4, 7.9, 15.8, 3.4), y > 20 ? lobe(20, 11, 7.8, 5) : 0.0});
    };
    struct Knot {
        double x, y, wide, tall, out;
    };
    constexpr Knot kKnots[] = {{-6.2, 7, 2.7, 3, 1}, {-6.8, 14.8, 3, 3.5, 1.3}, {0, 5.3, 1.7, 1.2, 0.8}, {0, 11.6, 2.6, 2.6, 1.3}, {0, 19.4, 4.4, 3, 1.2}};
    const auto high = [&](double x, double y) {
        const double left = -std::fabs(x), side = std::min(-left / std::max(wide(y), 0.1), 1.0), end = std::min(std::fabs(y - 15.4) / 15.2, 1.0);
        double out = rises * std::sqrt(std::max((1 - side * side * side) * (1 - end * end * end * end), 0.0)) - 1;
        // Its lobes have grown into each other. Between them it is deep.
        const auto crease = [&](const Dot& from, const Dot& until, double much, double thick) {
            const double across = until.x - from.x, down = until.y - from.y, part = std::clamp(((left - from.x) * across + (y - from.y) * down) / (across * across + down * down), 0.0, 1.0);
            const double far = std::hypot(left - from.x - across * part, y - from.y - down * part) / thick;
            return far < 1 ? much * (1 - far * far) * (1 - far * far) : 0;
        };
        out -= crease({-10.6, 10.6}, {-16.4, 13}, 3, 2.4) + crease({-7.8, 21.6}, {-9.6, 29}, 3.2, 2.4) + crease({-2.6, 7}, {-3.2, 11.4}, 1, 1.6) + crease({-2.8, 14.6}, {-4.8, 19.6}, 1, 1.6);
        for (const Knot& knot : kKnots) {
            const double across = (left - knot.x) / knot.wide, down = (y - knot.y) / knot.tall, far = across * across + down * down;
            if (far < 1.4) out += knot.out * (far < 0.6 ? 1 : (1.4 - far) / 0.8);
        }
        return std::max(out, -1.0);
    };
    const int columns = on.is_fine() ? 30 : 12, rows = (on.is_fine() ? 28 : 10) + (is_around ? 2 : 0);
    on.surface(columns, rows, tones.mid, [&](double across, double down) {
        // On the floor its upper and its lower end go down to that, too.
        const bool is_end = is_around && (down <= 0 || down >= 1);
        const double part = is_around ? std::clamp((down * rows - 1) / (rows - 2), 0.0, 1.0) : down;
        const double row = 0.4 + 29.8 * part, x = (across * 2 - 1) * wide(row), y = row + 1.4 * swell(x, row, 3, 3);
        return Vector{x, y, is_end ? -1 : high(x, y)};
    });
    Sculpted stone(on, high);
    stone.two_insides(brow, {-6.2, 7.4}, tones.light);
    stone.two_insides(eye, {-6.8, 14.8}, tones.light);
    stone.inside(top, {0, 5.3}, tones.light);
    stone.inside(middle, {0, 11.6}, tones.light);
    stone.inside(below, {0, 19.6}, tones.light);
    for (const Strokes& strokes : {brow, eye, leg}) stone.two_worn_lines(strokes, tones.vein);
    // A dull edge runs over each of its four lobes.
    stone.two_worn_lines({{-9.2, 5.8, 0.2}, {-10.2, 7.8, 0.6}, {-13.2, 10.2, 0.2}}, tones.light);
    stone.two_worn_lines({{-7.4, 19.6, 0.2}, {-10.4, 20, 0.7}, {-14, 22.2, 0.2}}, tones.light);
    for (const Strokes& strokes : {top, middle, below}) stone.worn_line(strokes, tones.vein);
    // Its pits are hardly darker than what is around them. As black holes they would be the eyes and the snout of a pig.
    stone.two_patches({-6.6, 15}, 0.6, 0.6, tones.mid);
    stone.two_patches({-1.5, 20.2}, 0.5, 0.5, tones.mid);
    stone.patch({0, 27}, 0.9, 0.7, tones.dark);
}

void add_pedestal(Modeller& to) {
    const Paint stone{5, 1, Matter::kMarble, 0.92}, line{3, 1, Matter::kMarble, 0.96}, frame{3, 1, Matter::kStone}, side{1, 1, Matter::kStone}, dark{0, 0, Matter::kStone}, gem{14, 27, Matter::kCrystal}, shine{15, 27, Matter::kCrystal};
    // Its frame is as high as a step, and what stands in it a little higher.
    to.block({0.3, 4.6, 0}, {31.7, 32, 2.2}, 0.7, side);
    to.block({1, 5.2, 2}, {31, 31.2, 8}, 0.7, side);
    for (const double x : {0.6, 28.4}) to.block({x, 4.8, 6.4}, {x + 3, 31.4, 9}, 0.8, frame);
    to.block({3.6, 5.2, 7.4}, {28.4, 28.8, 8.6}, 0.3, dark);
    to.tapered({4.2, 5.2, 27.8, 28.8, 8}, {4.4, 5.2, 27.6, 28.4, kPedestalHigh}, 1, stone);
    const auto at = [](double x, double row) { return Dot{x, 5.6 + (row - 1) * 1.035}; };
    // The line around it steps in at its sides, above and below.
    Outline around;
    for (const Dot& dot : {Dot{6.5, 9.5}, {6.5, 3.5}, {9.5, 3.5}, {10.5, 4.5}, {21.5, 4.5}, {22.5, 3.5}, {25.5, 3.5}, {25.5, 9.5}, {24.5, 10.5}, {24.5, 13.5}, {25.5, 14.5}, {25.5, 20.5}, {22.5, 20.5}, {21.5, 19.5}, {10.5, 19.5},
                           {9.5, 20.5}, {6.5, 20.5}, {6.5, 14.5}, {7.5, 13.5}, {7.5, 10.5}}) around.push_back(at(dot.x, dot.y));
    to.cord(around, kPedestalHigh, 0.46, line);
    const auto dot = [&](double x, double row, double size) {
        const Dot middle = at(x, row);
        to.plate(rounded(middle.x - size, middle.y - size, middle.x + size, middle.y + size, size * 0.6), middle, kPedestalHigh - 0.3, kPedestalHigh + 0.22, 0.2, line);
    };
    for (const double side_of : {-1.0, 1.0}) {
        dot(16 + side_of * 4, 11, 1.05);
        dot(16 + side_of * 2, 14, 1.05);
        for (const Dot& small : {Dot{6.5, 8.5}, {1.5, 8.5}, {6.5, 14.5}, {6.5, 17.5}}) dot(16 + side_of * small.x, small.y, 0.62);
    }
    // Its front: two panels, and between them the gem in its niche
    Modeller front = to.upright({0, 31.2, 9});
    for (const double side_of : {-1.0, 1.0}) {
        front.block({side_of < 0 ? 2.6 : 22.8, 3.4, -1}, {side_of < 0 ? 9.2 : 29.4, 7.4, 0.5}, 0.5, frame);
        front.rod({{{16 + side_of * 13.6, 1.6, 0.3}, 0.42}, {{16 + side_of * 7.6, 2, 0.4}, 0.42}, {{16 + side_of * 6.6, 4, 0.6}, 0.5}, {{16 + side_of * 5.6, 8.3, 0.7}, 0.6}}, frame);
    }
    front.plate(softened({{10.8, 9}, {11.4, 3.4}, {13, 1.4}, {19, 1.4}, {20.6, 3.4}, {21.2, 9}}, 1), {16, 5}, -0.6, 0.8, 0.5, stone);
    front.plate(softened({{12.4, 9}, {12.8, 4.4}, {14, 3}, {18, 3}, {19.2, 4.4}, {19.6, 9}}, 1), {16, 6}, 0.7, 0.9, 0.1, dark);
    front.ball({16, 6, 0.5}, {2.2, 2.5, 1.4}, gem);
    front.ball({15.4, 4.9, 1.4}, {0.8, 0.8, 0.5}, shine);
}

void add_carved_table(Modeller& to, const TableTones& tones) {
    constexpr double kTop = 10.9, kFirst = 5.6, kBoard = 6.45;
    for (const double x : {4.6, 27.4}) {
        for (const double y : {9.0, 29.0}) to.tapered({x - 1.6, y - 1.6, x + 1.6, y + 1.6, 0}, {x - 2.4, y - 2.4, x + 2.4, y + 2.4, 4.4}, 0.6, tones.groove);
    }
    to.block({1.4, 6.4, 3.8}, {30.6, 30.8, 8.8}, 0.7, tones.dark);
    to.block({0.8, 5.8, 7.4}, {31.2, 31.6, 9.4}, 0.6, tones.groove);
    // What is carved into each of the four boards is the same on both sides of its middle.
    const std::vector<std::vector<Dot>> kWaves = {{{1.4, 0.8}, {1.2, 2.8}}, {{4.5, 0.4}, {4.4, 2.2}, {3.4, 3.8}, {1.4, 5.7}}, {{6.8, 2.8}, {6.4, 4.5}, {4.8, 5.8}}, {{7.5, 0.4}, {7.8, 2}, {9.6, 2.6}, {11.3, 4}, {11.2, 5.4}, {9.4, 6}},
                                                 {{12.4, 0.5}, {11.2, 1.8}, {9.8, 2.5}}, {{16, 2.2}, {14.2, 3.2}, {15.9, 4.3}}, {{15.9, 4.5}, {14.2, 5.3}, {13.2, 6}}};
    for (int i = 0; i < 4; i++) {
        const double y = kFirst + i * kBoard;
        to.block({0.5, y, 8.8}, {31.5, y + kBoard, kTop}, 0.5, tones.wood);
        to.rod({{{1, y + kBoard - 0.5, kTop - 0.1}, 0.42}, {{31, y + kBoard - 0.5, kTop - 0.1}, 0.42}}, tones.light);
        for (const double side : {-1.0, 1.0}) {
            for (const std::vector<Dot>& wave : kWaves) {
                std::vector<Dot> dots;
                for (const Dot& dot : wave) dots.push_back({16 + side * (16 - dot.x), y + dot.y * 0.95});
                add_groove(to, dots, kTop, 0.8, tones.groove, tones.light);
            }
        }
    }
    Modeller front = to.upright({0, 30.9, 8.8});
    for (int i = 0; i < 4; i++) front.block({3 + i * 6.6, 1, -0.4}, {9.2 + i * 6.6, 3.8, 0.4}, 0.4, tones.groove);
}
void add_carved_table(Modeller& to) { add_carved_table(to, {{2, 1, Matter::kVarnish}, {2, 0, Matter::kVarnish}, {1, 5, Matter::kVarnish}, {1, 0, Matter::kWood}}); }

void add_bench(Modeller& to, const TableTones& tones) {
    constexpr double kTop = 11;
    // The lower board, and the frame that stands on it
    to.block({0.6, 6, 0}, {31.4, 32, 2.6}, 0.6, tones.light);
    to.block({1.2, 7, 2.4}, {30.8, 31, 2.9}, 0.3, tones.dark);
    for (const double y : {9.0, 29.0}) {
        for (const double x : {4.2, 27.8}) to.block({x - 2.4, y - 1.6, 2.6}, {x + 2.4, y + 1.6, 9}, 0.4, tones.groove);
        to.block({14, y - 1, 2.6}, {18, y + 1, 9}, 0.4, tones.dark);
    }
    to.block({0.5, 5.6, 7.4}, {31.5, 30.6, 9.6}, 0.6, tones.groove);
    for (const double y : {5.2, 17.7}) {
        to.block({0.3, y, 8.8}, {31.7, y + 13, kTop}, 0.7, tones.wood);
        to.rod({{{0.9, y + 12.3, kTop - 0.14}, 0.4}, {{31.1, y + 12.3, kTop - 0.14}, 0.4}}, tones.light);
    }
    // Cracks along the grain
    for (const auto& [from, until, y] : std::initializer_list<std::array<double, 3>>{{8.4, 14.2, 12.4}, {16.2, 18.4, 12.8}, {18.6, 24.4, 7.6}, {9.6, 13.4, 22.8}, {15.4, 20.2, 23.6}, {11, 14.8, 27.4}, {19.4, 23, 27}, {8.2, 11.2, 8.4}}) {
        add_groove(to, {{from, y}, {(from + until) / 2, y + 0.3}, {until, y - 0.1}}, kTop, 0.55, tones.groove, tones.light);
    }
    for (const double y : {8.6, 23.6}) {
        for (const double x : {4.3, 27.7}) {
            to.turned(x, y, {{3.4, kTop - 0.4}, {3.4, kTop + 0.1}, {0.1, kTop + 0.12}}, tones.groove);
            to.turned(x, y, {{2.9, kTop - 0.4}, {2.9, kTop + 0.5}, {2.3, kTop + 1}, {0.01, kTop + 1.1}}, tones.light);
        }
    }
}

void add_skull(Modeller to, const Vector& at, double size, const SkullTones& tones) {
    const auto place = [&](double x, double y, double z) { return at + Vector{x, y, z} * size; };
    const auto large = [&](double x, double y, double z) { return Vector{x, y, z} * size; };
    // Its brow lies furthest up, and its teeth to the south.
    to.block(place(-0.5, 0.4, 0), place(0.5, 1.14, 0.62), 0.2 * size, tones.shade);
    to.ball(place(0, -0.06, 0.36), large(1, 0.9, 0.86), tones.bone);
    for (const double side : {-1.0, 1.0}) {
        to.ball(place(side * 0.68, 0.44, 0.5), large(0.32, 0.28, 0.3), tones.bone);
        if (tones.is_calm) {
            to.ball(place(side * 0.43, 0.2, 0.92), large(0.3, 0.38, 0.22), tones.dark);
            continue;
        }
        to.ball(place(side * 0.4, 0.32, 0.9), large(0.32, 0.29, 0.2), tones.dark);
        // It frowns.
        to.rod({{place(side * 0.8, 0.02, 0.86), 0.1 * size}, {place(side * 0.42, 0.04, 1.06), 0.14 * size}, {place(side * 0.08, 0.16, 1.08), 0.1 * size}}, tones.bone);
    }
    to.ball(place(0, 0.68, 0.72), large(0.13, 0.17, 0.12), tones.dark);
    for (const double x : {-0.36, -0.12, 0.12, 0.36}) to.block(place(x - 0.1, 0.98, 0.1), place(x + 0.1, 1.24, 0.6), 0.05 * size, tones.bone);
}

void add_bone(Modeller& to, const Vector& from, const Vector& until, double thick, const Paint& paint) {
    const Vector way = unit(until - from), aside = unit(cross(way, {0, 0, 1})) * (thick * 0.9);
    to.rod({{from, thick * 0.9}, {(from + until) * 0.5, thick * 0.68}, {until, thick * 0.9}}, paint);
    for (const Vector& end : {from, until}) {
        for (const double side : {-1.0, 1.0}) to.ball(end + aside * side, {thick * 1.15, thick * 1.15, thick * 1.1}, paint);
    }
}

void add_skull_slab(Modeller& to) {
    const Paint bone{8, 3, Matter::kBone, 0.92}, mid{9, 1, Matter::kBone}, shade{8, 1, Matter::kStone}, dark{8, 0, Matter::kStone}, black = painted(PaintBox::kBlack, Matter::kRough, 0.5), edge{9, 1, Matter::kStone, 0.9};
    to.block({0.4, 5.2, 0}, {31.6, 32, 2.4}, 0.8, shade);
    add_under(to, {1.4, 5.8, 30.6, 31.4, 2.2}, {2.6, 5.8, 29.4, 20, 14}, 1.4, dark);
    Modeller on = as_statue(to, 22);
    if (AllAround::is_on()) add_skull_slab_back(on, {bone, mid, dark});
    on.plate(softened({{1.4, 30.6}, {1.4, 3}, {7, 1.2}, {25, 1.2}, {30.6, 3}, {30.6, 30.6}}), {16, 16}, -0.8, 0.4, 0.8, shade);
    for (const double side : {-1.0, 1.0}) {
        const auto rib = [&](std::initializer_list<Dot> dots, double thick, double out, const Paint& paint) {
            std::vector<Modeller::Knot> knots;
            size_t i = 0;
            for (const Dot& dot : dots) {
                const double along = static_cast<double>(i++) / static_cast<double>(dots.size() - 1);
                knots.push_back({{16 + side * (16 - dot.x), dot.y, out + 1.2 * std::sin(along * 3.14159)}, thick * (0.7 + 0.4 * std::sin(along * 3.14159))});
            }
            on.rod(knots, paint);
        };
        // From the outer ones to those beside the skull
        rib({{3.4, 2.6}, {1.8, 8}, {1.8, 15}, {2.8, 21}, {5.4, 27}}, 0.8, 0.4, edge);
        rib({{6.4, 2.6}, {3.6, 8}, {3.4, 14}, {4.2, 19.6}, {7.2, 24.6}}, 1, 0.8, mid);
        rib({{9.4, 2.4}, {6.4, 6.6}, {5.4, 12}, {5.8, 17}, {8.6, 21.6}}, 1.15, 1.2, bone);
        // Below them a row of small ones
        for (int i = 0; i < 3; i++) rib({{2.6 + i * 2.2, 29.6 - i * 0.6}, {4.4 + i * 1.9, 27.2 - i * 1.4}, {7.8 + i * 0.6, 26.8 - i * 1.2}}, 0.5, 0.4, edge);
        on.rod({{{16 - side * 6.6, 30.4, 0.8}, 0.7}, {{16 - side * 6.8, 26, 1.4}, 0.7}, {{16 - side * 6, 22, 1.6}, 0.6}}, mid);
    }
    // Long teeth hang out of its upper jaw, and nothing is below them.
    Modeller face = on.laid({16, 0, 0}, {0, 1, 0}, {0, 0, 1});
    for (const double side : {-1.0, 1.0}) {
        for (const auto& [at, until, out] : std::initializer_list<std::array<double, 3>>{{6, 24.6, 1}, {4.5, 25.9, 0.6}, {2.7, 26.5, 0.3}, {0.9, 26.7, 0}}) {
            Outline tooth = {{side * (at - 0.95), 21.6}, {side * (at + 0.95), 21.6}, {side * (at + 0.6 + out), until - 0.9}, {side * (at + out), until}, {side * (at - 0.6 + out), until - 0.9}};
            if (side < 0) std::reverse(tooth.begin(), tooth.end());
            face.plate(tooth, {side * (at + out * 0.4), 23.6}, 0.6, 2.8, 0.4, bone, 0.3);
        }
    }
    // The skull is one piece: a high dome, a brow from one side to the other, and a narrow face below it. Its hollow eyes hang down at their outer ends.
    const Strokes brow{{-6.8, 9, 1}, {-4.4, 7.5, 1.1}, {0, 7.8, 1.1}, {4.4, 7.5, 1.1}, {6.8, 9, 1}};
    Sculpted head(face, [&](double x, double y) {
        const double aside = std::fabs(x), dome = std::sqrt(std::max(1 - x * x / 74 - (y - 10.5) * (y - 10.5) / 190, 0.02));
        return 0.6 + 4.6 * dome + 0.8 * ridge(brow, x, y) + 0.5 * swell(x, y - 3.6, 1.8, 2.6) - 2 * swell(aside - 3.2, y - 11.2, 2.3, 2.6) + 0.9 * swell(aside - 5.8, y - 14.8, 1.8, 1.2) - 0.7 * swell(x, y - 18.2, 2.2, 1.6) + 0.7 * swell(x, y - 21.6, 5, 1.4);
    });
    constexpr double kHalf = 8;
    head.body(kHalf, [](double x) { return 1 + 8.4 * std::pow(std::fabs(x) / kHalf, 3); }, [](double x) {
        const double aside = std::fabs(x);
        return aside < 5 ? 23 - 0.02 * aside * aside : aside < 5.6 ? 22.5 - (aside - 5) * 10 : 16.5 - (aside - 5.6) * 1.4;
    }, bone);
    head.two_insides({{-4.4, 8.9, 0}, {-1.5, 9, 0}, {-1, 10, 0}, {-1.1, 11.8, 0}, {-2.6, 13.2, 0}, {-3.6, 14.5, 0}, {-5.1, 14.4, 0}, {-5.5, 12.4, 0}, {-5.3, 10, 0}, {-4.4, 8.9, 0}}, {-3.4, 11.3}, black, 0.12);
    head.two_lines({{-1.2, 16.6, 0.3}, {-1.5, 18.2, 0.65}, {-1.5, 19.8, 0.45}}, black, 0.12);
    // Seams between the teeth, up into the jaw
    for (const double x : {-3.6, -1.8, 0.0, 1.8, 3.6}) head.line({{x, 21.2 + std::fabs(x) * 0.1, 0.1}, {x, 22.9 - x * x * 0.02, 0.24}}, dark);
}

void add_banner(Modeller& to) {
    const Paint stone{8, 0, Matter::kStone, 0.45}, blue{2, 11, Matter::kCloth, 1, 1}, red{11, 11, Matter::kCloth, 1, 0.9}, seam{4, 13, Matter::kCloth, 1, 1}, dark{11, 11, Matter::kCloth, 0.5, 0.9};
    const Paint thread{8, 11, Matter::kCloth, 0.95, 1}, shade{16, 14, Matter::kCloth, 0.95, 1}, gold{4, 5, Matter::kGold};
    const auto fold = [](double x, double y) { return 1.5 + 0.7 * std::cos((x - 16) * 0.785) * std::min((y - 6) / 7, 1.0) + (y - 6) * 0.04; };
    // Three points, the one in the middle as long as the others
    const auto end = [](double x) {
        const double from = std::fabs(x - 16), part = std::fabs(from - 8) / 4;
        return from < 4 ? 24 - from * 0.95 : from < 12 ? 24 - part * 3.8 : 20.2 - (from - 12) * 1.2;
    };
    // `over` is how far it ends above the points.
    const auto cloth = [&](double left, double right, double over, double out, const Paint& paint, int pieces) {
        constexpr double kTop = 5.4;
        to.surface(to.is_fine() ? pieces : pieces / 2, to.is_fine() ? 6 : 3, paint, [&](double across, double below) {
            const double x = left + (right - left) * across, y = kTop + (end(x) - over - kTop) * below;
            return Vector{x, y, fold(x, y) + out};
        });
    };
    // A broad hem, a dark seam along it, and the field
    cloth(1, 31, 0, 0, blue, 30);
    cloth(4.2, 27.8, 3, 0.2, seam, 24);
    cloth(5, 27, 3.7, 0.4, red, 24);
    // What everybody knows this house by is sewn onto it: a broad band with a hook at both ends, and a spot in each point.
    constexpr Dot kBand[] = {{6, 10.6}, {7.4, 10.8}, {8.3, 12}, {9.1, 13.9}, {10.7, 15.2}, {12.5, 14.6}, {13.9, 12.9}, {16, 12}, {18.1, 12.9}, {19.5, 14.6}, {21.3, 15.2}, {22.9, 13.9}, {23.7, 12}, {24.6, 10.8}, {26, 10.6}};
    constexpr int kLast = static_cast<int>(std::size(kBand)) - 1;
    const auto band = [&](double from, double till, double out, const Paint& paint) {
        to.surface(to.is_fine() ? 28 : 14, 1, paint, [&](double across, double below) {
            const double along = across * kLast;
            const auto at = [&](double where) {
                const double inside = std::clamp(where, 0.0, static_cast<double>(kLast));
                const int number = std::min(static_cast<int>(inside), kLast - 1);
                const double part = inside - number;
                const Dot &one = kBand[number], &next = kBand[number + 1];
                return Dot{one.x + (next.x - one.x) * part, one.y + (next.y - one.y) * part};
            };
            const Dot here = at(along), before = at(along - 0.7), after = at(along + 0.7);
            const double wide = std::hypot(after.x - before.x, after.y - before.y), down = from + (till - from) * below;
            const double x = here.x - (after.y - before.y) / wide * down, y = here.y + (after.x - before.x) / wide * down;
            return Vector{x, y, fold(x, y) + out};
        });
    };
    band(-2.1, 2.3, 0.6, dark);
    band(-1.5, 0.5, 0.8, thread);
    band(0.5, 1.6, 0.8, shade);
    for (const double x : {8.0, 16.0, 24.0}) {
        const auto spot = [&](double y, double wide, double tall, double out, const Paint& paint) { to.plate(oval({x, y}, wide, tall, to.is_fine() ? 10 : 6), {x, y}, fold(x, y) + 0.2, fold(x, y) + out, 0.1, paint); };
        spot(18.4, 1.6, 1.5, 0.8, shade);
        spot(18, 1.35, 1.1, 1, thread);
    }
    for (const double x : {5.0, 27.0}) {
        to.tapered({x - 1.6, 1.2, x + 1.6, 7, 0}, {x - 1.3, 1.8, x + 1.3, 5.6, 1.8}, 0.8, stone);
        to.block({x - 0.8, 3, 1}, {x + 0.8, 5.4, 3.6}, 0.6, stone);
    }
    to.rod({{{0.6, 5, 2.6}, 0.95}, {{31.4, 5, 2.6}, 0.95}}, gold);
    for (const double x : {0.2, 31.8}) {
        to.ball({x, 5, 2.6}, {1.7, 1.7, 1.7}, gold);
        to.ball({x + (x < 16 ? -1.5 : 1.5), 5, 2.6}, {0.8, 0.8, 0.8}, thread);
    }
    for (int i = 0; i < 9; i++) to.block({2.4 + i * 3.4 - 0.7, 3.9, 2.2}, {2.4 + i * 3.4 + 0.7, 7.4, 3.7}, 0.6, i % 2 ? red : blue);
}

void add_drops(Modeller& to) {
    const Paint skin{4, 9, Matter::kGlaze, 0.9}, shade{7, 1, Matter::kGlaze}, main{9, 1, Matter::kGlaze}, light{12, 2, Matter::kGlaze, 0.9};
    // A part of the way around a drop: 0 is its right side, and a quarter further its lower end
    const auto along = [&](const Dot& at, double wide, double tall, double high, double from, double until, int parts, double thick, const Paint& paint) {
        std::vector<Modeller::Knot> knots;
        for (int i = 0; i <= parts; i++) {
            const double turn = (from + (until - from) * i / parts) * 6.2831853;
            knots.push_back({{at.x + std::cos(turn) * wide, at.y + std::sin(turn) * tall, high}, i == 0 || i == parts ? thick * 0.5 : thick});
        }
        to.rod(knots, paint);
    };
    // In a dark skin. Light lies on its upper right with a dark spot below it, and on a large one it comes back from its left side.
    const auto drop = [&](const Dot& at, double wide, double tall, double thick) {
        to.ball({at.x, at.y, 0.2}, {wide, tall, thick}, shade);
        if (wide > 2.5) along(at, wide * 0.60, tall * 0.62, 0.2 + thick * 0.76, 0.32, 0.70, 4, wide * 0.20, main);
        along(at, wide * 0.50, tall * 0.58, 0.2 + thick * 0.80, 0.77, 0.98, 2, wide * 0.17, light);
        to.ball({at.x + wide * 0.08, at.y - tall * 0.16, 0.1 + thick * 0.96}, {wide * 0.20, tall * 0.20, 0.3}, skin);
    };
    for (const double x : {0.0, 16.0}) {
        // They have grown into each other. The one that comes from the top has a tail, and below it hangs the next one.
        to.rod({{{x + 1.7, 3.2, 0}, 0.9}, {{x + 1.9, 6.4, 0}, 1.8}, {{x + 4.2, 12, 0}, 3.8}, {{x + 4.7, 18, 0}, 4.1}, {{x + 4.7, 21.6, 0}, 2.2}}, skin);
        to.rod({{{x + 5.2, 2.6, 0}, 0.8}, {{x + 8, 2.4, 0}, 2}, {{x + 11, 4.4, 0}, 3.5}, {{x + 11.7, 10, 0}, 2.5}, {{x + 11.8, 14.8, 0}, 1.5}}, skin);
        to.rod({{{x + 6, 2.5, 0.7}, 0.4}, {{x + 7.8, 2.3, 0.8}, 1}, {{x + 9.4, 2.9, 0.8}, 1.7}}, shade);
        drop({x + 11, 4.8}, 3, 3.9, 2.3);
        drop({x + 11.8, 11.9}, 2.1, 3, 1.9);
        drop({x + 4.7, 15.2}, 3.6, 5.9, 2.7);
        to.ball({x + 10.8, 19.8, 0}, {2.2, 3, 0.8}, skin);
        for (const Dot& small : {Dot{x + 1.9, 6}, Dot{x + 10.8, 19.7}}) {
            to.ball({small.x, small.y, 0.2}, {1.3, 2.4, 1.6}, shade);
            to.ball({small.x + 0.2, small.y - 0.3, 1.5}, {0.4, 1, 0.45}, light);
        }
    }
}

Modeller looking_up(const Modeller& to, const Vector& from) {
    constexpr double kTurn = 0.62;
    return to.laid(from, {0, std::cos(kTurn), std::sin(kTurn)}, {0, -std::sin(kTurn), std::cos(kTurn)});
}

Outline flipped(const Outline& outline, double line) {
    Outline other(outline.rbegin(), outline.rend());
    for (Dot& dot : other) dot.x = 2 * line - dot.x;
    return other;
}

void add_plinth(Modeller& to, const Paint& stone, const Paint& edge) {
    to.block({0.5, 4.8, 0}, {31.5, 32, 2}, 0.7, stone);
    to.block({2, 6.4, 1.9}, {30, 30.6, kPlinthHigh}, 0.5, stone);
    to.rod({{{1, 31.4, 1.9}, 0.6}, {{31, 31.4, 1.9}, 0.6}}, edge);
}

}  // namespace beyond
