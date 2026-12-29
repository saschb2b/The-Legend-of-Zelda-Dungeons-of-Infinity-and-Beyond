#include <algorithm>
#include <cmath>
#include <vector>

#include "view/all_around.h"
#include "view/carpentry.h"
#include "view/chance.h"
#include "view/furniture.h"
#include "view/model_files.h"
#include "view/solids.h"
#include "view/wood_grain.h"

// What has boards, drawers and doors. Each has the front of its drawing, row by row, so one knows it at once: its planks and posts, how many
// drawers it has, the light edges of those, and what stands in it.

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;
constexpr uint8_t kCatchesWindow = 128;  // on curved glass and pottery, see body_shaders.h

Paint wood(PaintBox::Colour colour, double light = 1, double foot = 0.75) { return painted(colour, Matter::kWood, light, foot); }
// Its grain runs from below to above.
Paint upright(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.75, kGrownUp); }
Paint honey(double light = 0.92) { return wood(Box::kHoney, light); }

// Where a case stands and how large it is, in rows of its drawing: its foot, the edge between its front and its top, and the far end of that.
// So its front is as high here as the drawing has it, and its top as deep.
struct Case {
    double wide, foot, edge, top, tall;  // and how many rows the drawing has
    double side = 3.6;                   // how thick its posts are

    double front() const { return (foot - tall * 0.171) / 0.829; }
    double high() const { return (foot - edge) / 0.559; }
    double back() const { return front() - (edge - top) / 0.829; }
    double line(double row) const { return (row - foot) / 0.559; }  // as seen from the front (Modeller::upright)
    double level(double row) const { return (row - tall * 0.171 + high() * 0.559) / 0.829; }  // on its top
};

// Its ends and its back, as deep as its top is
void close_case(Modeller& to, const Case& size) {
    const double back = size.back() + 0.4, high = size.high() - 1.8, left = 0.9, wide = size.wide - 2 * left, deep = size.front() - 0.4 - back;
    const bool is_shallow = deep < 10;
    Boarding how{deep, high, is_shallow ? 1.8 : 2.8, 2.6};
    how.frame = upright(Box::kBrown, 0.96);
    how.plain = upright(Box::kDark, 0.98);
    if (high > 36) how.middle = high * 0.56;
    for (const Side side : {Side::kEast, Side::kWest}) {
        Modeller there = seen_from(to, side, left, back, wide, deep);
        add_boarding(there, how);
    }
    how.wide = wide;
    how.frame = upright(Box::kDark, 1.05);
    how.plain = upright(Box::kUmber, 1.1);
    how.board = 6;
    Modeller behind = seen_from(to, Side::kBack, left, back, wide, deep);
    add_boarding(behind, how);
}

// It is open in front, and dark inside.
void begin_case(Modeller& to, const Case& size) {
    const double front = size.front(), back = AllAround::is_on() ? size.back() + 0.6 : front - 8;
    const double left = AllAround::is_on() ? 2 : 0.8, inner = AllAround::is_on() ? std::max(front - 5, size.back() + 3.2) : front - 5;  // before the boards of its back
    if (AllAround::is_on()) close_case(to, size);
    to.block({left, back, 0}, {size.wide - left, front - 0.6, 2.4}, 0.4, wood(Box::kUmber, 0.8));
    to.surface(1, 2, painted(Box::kUmber, Matter::kWood, 0.5, 0.8, kGrownUp), [&](double across, double below) { return Vector{1.4 + (size.wide - 2.8) * across, inner, (size.high() - 1) * (1 - below)}; });
}
void add_planks(Modeller& to, const Case& size, double left, double right, std::initializer_list<double> joints, double apron = 5) {
    const double high = size.high();
    to.block({left + 0.2, size.back() + 0.6, high - 2.2}, {right - 0.2, size.front() - 0.6, high - 0.6}, 0.2, wood(Box::kDark, 0.85));
    double from = size.back();
    int number = 0;
    const auto lay = [&](double till) {
        to.block({left, from + 0.14, high - 1.6}, {right, till - 0.14, high + 0.1 * (number % 2)}, 0.5, honey(number % 2 ? 0.88 : 0.93));
        from = till;
        number++;
    };
    for (const double joint : joints) lay(size.level(joint));
    lay(size.front() + 0.2);
    // The edge below them, in the shade of the light ones
    to.block({left, size.front() - 1.6, high - apron}, {right, size.front() + 0.1, high - 1.4}, 0.4, wood(Box::kBrown, 1.02));
}

// A drawer that stands out a little, light along its upper edge, between two rows
void add_drawer(Modeller& front, const Case& size, double left, double right, double top, double bottom, const Paint& edge, const Paint& body) {
    front.block({left, size.line(top), -1.4}, {right, size.line(bottom), 0.5}, 0.4, body);
    front.block({left, size.line(top), -1}, {right, size.line(top) + 1.7, 0.95}, 0.45, edge);
}
// Room for two fingers, and the lip below it
void add_pull(Modeller& front, const Case& size, double x, double row, double half = 1) {
    if (front.is_fine()) front.block({x - half, size.line(row), 0.3}, {x + half, size.line(row + 1), 0.62}, 0.1, wood(Box::kUmber, 0.55));
    front.block({x - half, size.line(row + 1), 0.4}, {x + half, size.line(row + 2) - 0.2, 1.5}, 0.35, honey());
}

// A full depth carcase. The back is rebated between the two ends. Build from the bottom up
// so the front edge of the next shelf cuts off the tops of the things under it.
void open_shelves(Modeller& to, const Case& size, double top = 2) {
    const double back = size.back(), front = size.front(), left = size.side, right = size.wide - left;
    to.block({left, back, 0.9}, {right, back + 0.85, size.high() - top}, 0.28, upright(Box::kUmber, 0.56));
    to.block({left, back + 0.85, 0.9}, {right, front - 0.8, 1.65}, 0.28, wood(Box::kDark));
    for (double x : {0.6, right}) {
        const double end = x + left - 0.6;
        to.block({x, back, 0}, {end, front - 1.4, size.high() - top}, 0.34, upright(Box::kDark, 1.08));
        to.block({x, front - 1.4, 0}, {end, front, size.high() - top}, 0.46, upright(Box::kBrown, 1.08));
    }
}

double ledge(Modeller& to, const Case& size, double row, bool pale = false, double setback = 0) {
    const double z = -size.line(row);
    const double front = size.front() + 0.24 - setback, back = size.back() + 0.85;
    // The ends fit into the posts. Only the rounded nose is in full light.
    const Paint shade = wood(Box::kUmber, 0.62, 0.75);
    const Paint edge = wood(Box::kBrown, pale ? 1.38 : 1.24, 0.52);
    const auto strip = [&](double y1, double z1, double y2, double z2, const Paint& paint) {
        to.shell(1, 1, paint, [&](double across, double below) {
            return Vector{size.side + (size.wide - 2 * size.side) * across, y1 + (y2 - y1) * below, z1 + (z2 - z1) * below};
        });
    };
    strip(front, z - 1.8, back, z - 1.8, shade);
    strip(back, z, front - 0.94, z, shade);
    strip(front - 0.94, z, front - 0.32, z, edge);
    strip(front - 0.32, z, front, z - 0.34, edge);
    strip(front, z - 0.34, front, z - 1.8, edge);
    return z;
}

// The two covers overhang the leaves. The cut edges sit low enough to catch shade from them.
void bind(Modeller& to, double thick, double deep, double tall, Box::Colour dye, double tone) {
    constexpr double kBack = 0.19, kInset = 0.52;
    const Paint cover = painted(dye == Box::kPaper ? Box::kCreamStone : dye, Matter::kFigure, tone, 0.72);
    const Paint band = painted(dye == Box::kPaper ? Box::kDullGold : Box::kGold, Matter::kFigure, 1.04, 0.9);
    const Paint leaves = painted(Box::kLinen, Matter::kFigure, 0.91, 1);
    const int arcs = to.is_fine() ? 3 : 2;
    const auto round = [](double u) { return -kBack * std::pow(2 * u - 1, 2); };
    const auto spine = [&](double low, double high, const Paint& paint) {
        auto& corners = to.corners();
        const size_t first = corners.size();
        to.shell(arcs, 1, paint, [&](double across, double below) {
            return Vector{thick * across, round(across), high - below * (high - low)};
        });
        // Only the spine is tooled. In the two spare grain coordinates keep the distances to the foot
        // and head of this strip, in quarters of a pixel. A shell puts both upper corners first.
        if (to.is_fine() && AllAround::is_on()) {
            const double span = 4 * (high - low);
            const WoodPlace strip[] = {{span, 0}, {span, 0}, {0, span}, {0, span}};
            for (size_t i = first; i < corners.size(); i += 4) WoodGrain::tell(&corners[i], strip, false);
        }
    };
    for (bool right : {false, true}) {
        const double x = right ? thick : 0;
        to.shell(1, 1, cover, [&](double across, double below) {
            return Vector{x, -deep + (deep - kBack) * (right ? 1 - across : across), tall * (1 - below)};
        });
    }
    const double cut = to.is_fine() ? 0.38 : 0.32;
    for (bool top : {false, true}) {
        const double z = top ? tall : 0, page = top ? tall - 0.49 : 0.49;
        for (double end : {0.0, thick - cut}) {
            to.shell(1, 1, cover, [&](double across, double below) {
                return Vector{end + cut * (top ? across : 1 - across), -deep + below * (deep - kInset), z};
            });
            to.shell(1, 1, cover, [&](double across, double below) {
                const double along = (end == 0) == top ? 1 - across : across;
                return Vector{end == 0 ? cut : thick - cut, -deep + along * (deep - kInset), z + below * (page - z)};
            });
        }
        to.shell(1, 1, leaves, [&](double across, double below) {
            return Vector{cut + (thick - 2 * cut) * (top ? across : 1 - across), -deep + below * (deep - kInset), page};
        });
        // The binding caps the spine with a straight lip above the page block.
        to.shell(1, 1, cover, [&](double across, double below) {
            return Vector{cut + (thick - 2 * cut) * (top ? across : 1 - across), -kInset, page + below * (z - page)};
        });
        to.shell(arcs, 1, cover, [&](double across, double below) {
            const double u = top ? across : 1 - across;
            return Vector{thick * u, -kInset + below * (kInset + round(u)), z};
        });
    }
    to.shell(1, 1, leaves, [&](double across, double below) { return Vector{thick * (1 - across), -deep, tall * (1 - below)}; });
    const double high = tall - 3.2;
    if (to.is_fine() && dye == Box::kWine) {
        spine(0, 1.18, cover);
        spine(1.18, 1.82, band);
        spine(1.82, high, cover);
    } else spine(0, high, cover);
    spine(high, high + 0.86, band);
    spine(high + 0.86, tall, cover);
}

// Leave room for the foot of the leaning volume. Its upper corner rests on the previous spine.
void book_group(Modeller& to, Vector foot, double width, double deep, double high, int seed, int count, bool lean) {
    constexpr Box::Colour kCovers[] = {Box::kWine, Box::kSpice, Box::kPaper, Box::kWine, Box::kPaper, Box::kSpice, Box::kWine};
    const int first = static_cast<int>(chance(seed, 0, 201) * 7);
    const double gap = 0.30, step = (width - (lean ? 1.68 : 0) + gap) / count;
    for (int i = 0; i < count; i++) {
        const auto own = [&](int which) { return chance(seed, i, which); };
        const Box::Colour dye = kCovers[(first + i) % 7];
        const bool falls = lean && i == count - 1;
        const double height = std::max(8.02, high - (falls ? 1.32 : 1.12 * own(203)));
        const double s = falls ? 1.68 / height : 0, c = std::sqrt(1 - s * s);
        const double x = foot.x + step * i + s * height;
        Modeller book = to.set({x, foot.y - 0.44 * own(204), foot.z}, {c, 0, s}, {0, 1, 0}, {-s, 0, c});
        bind(book, step - gap, deep - 0.46 * own(205), height, dye, 0.86 + 0.26 * own(206));
    }
}

void add_books(Modeller& to, const Case& size, double z, double high, int seed, int shelf) {
    const double edge = size.front() - 0.88, depth = std::min(5.7, edge - size.back() - 1.38);
    const double left = size.side + 0.35, span = size.wide - 2 * left;
    const auto group = [&](double x, double width, int count, bool lean) {
        book_group(to, {left + x, edge, z}, width, depth, high, seed + 13 * shelf + static_cast<int>(x * 7), count, lean);
    };
    if (size.wide < 20) {
        group(0, span, 3, shelf == 1);
    } else if (shelf == 0) {
        group(0, 14.5, 4, true);
        for (int i = 0; i < 2; i++) {
            Modeller flat = to.set({left + 16.4 + 0.58 * i, edge - 0.26 * i, z + 2.55 * (i + 1)}, {0, 0, -1}, {0, 1, 0}, {1, 0, 0});
            bind(flat, 2.55, depth - 0.4 * i, 9.8 - 1.17 * i, i ? Box::kSpice : Box::kWine, 1.05);
        }
    } else {
        group(0, 9.58, 3, false);
        group(span - 10.77, 10.77, 3, true);
        // A squat inkwell in the space between the two sets.
        const double at = left + 12.85;
        to.turned(at, edge - 2.4, {{1.04, z + 2.9}, {0.04, z + 2.62}}, painted(Box::kCoal, Matter::kGlaze, 0.58));
        to.turned(at, edge - 2.4, {{1.64, z}, {2.02, z + 1.22}, {1.78, z + 2.1}, {1.24, z + 2.36},
                  {1.38, z + 2.9}, {1.04, z + 2.9}}, painted(Box::kSlate, Matter::kGlaze, 0.82));
    }
}

void bookcase(Modeller& to, const Case& size, int seed) {
    constexpr double kTop = 1.42;
    open_shelves(to, size, kTop);
    const double high = size.high(), front = size.front(), wide = size.wide;
    const double pitch = (high - 4.8) / 2;
    for (int i = 0; i < 2; i++) {
        const double row = size.foot - (3.45 + i * pitch) * kTowardsY;
        add_books(to, size, ledge(to, size, row), pitch - 3.8, seed, i);
    }
    to.block({0.2, size.back(), high - kTop}, {wide - 0.2, front, high}, 0.62, wood(Box::kBrown));
    to.block({2.1, size.back() + 1.7, high}, {wide - 2.1, front - 1.8, high + 0.52}, 0.42, honey(0.98));
}

// A potter's profile, from the foot up to the lip, then back down into the vessel.
// Keep the facets of turned clay visible in the close view.
void thrown(Modeller& to, Vector foot, double width, double high, std::initializer_list<Dot> profile, Paint paint, int far = 8) {
    if (paint.matter == Matter::kGlaze || paint.matter == Matter::kClay) paint.flags |= kCatchesWindow;
    const int sides = to.is_fine() ? (width > 2.5 ? 12 : 10) : far;
    const int rows = static_cast<int>(profile.size()) - 1;
    to.shell(sides, rows, paint, [&](double across, double below) {
        const Dot p = profile.begin()[std::lround((1 - below) * rows)];
        const double a = kPi * (1.5 - 2 * across);
        return foot + Vector{width * p.x * std::cos(a), width * p.x * std::sin(a), high * p.y};
    });
}

// A narrow neck, a broad pouring lip and a loop of clay pulled from neck to shoulder.
void pouring_jug(Modeller& to, Vector foot, double wide, double tall, double side, Box::Colour ring) {
    const Paint clay = painted(Box::kSpice, Matter::kClay, 0.88);
    const Paint glaze = painted(Box::kSpice, Matter::kGlaze, 1.06, 0.78);
    const Paint rose = painted(ring, Matter::kGlaze, 1.03, 0.88);
    thrown(to, foot, wide, tall, {{0.47, 1}, {0.32, 0.86}, {0.38, 0.66}, {0.02, 0.62}}, painted(Box::kUmber, Matter::kClay, 0.54));
    thrown(to, foot, wide, tall, {{0.58, 0}, {0.83, 0.11}}, clay);
    thrown(to, foot, wide, tall, {{0.83, 0.11}, {1, 0.32}, {0.91, 0.51}, {0.48, 0.69}, {0.46, 0.87}}, glaze);
    thrown(to, foot, wide, tall, {{0.46, 0.87}, {0.65, 0.92}, {0.68, 0.98}, {0.47, 1}}, rose);
    const auto at = [&](double x, double z) { return Modeller::Knot{foot + Vector{side * wide * x, 0, tall * z}, 0.39}; };
    to.rod({at(0.47, 0.8), at(1.12, 0.82), at(1.34, 0.69), at(1.24, 0.52), at(0.97, 0.42)}, rose);
}

// The room chooses a complete arrangement so that the volumes lean
// against the right neighbours and the jugs stand clear of the cups.
void fill_shelves(Modeller& to, ModelFiles::Name model, int seed) {
    const int choice = 1 + static_cast<int>(static_cast<unsigned>(seed) % 3);
    ModelFiles::put(to, model, 0, [choice](std::string_view part) { return ModelFiles::furniture_set(part, choice); });
}

void add_jug_shelf(Modeller& to, int seed) { fill_shelves(to, ModelFiles::kJugShelf, seed); }
void add_bookcase(Modeller& to, int seed) { fill_shelves(to, ModelFiles::kBookcase, seed); }
void add_glass_case(Modeller& to, int seed) { fill_shelves(to, ModelFiles::kGlassCase, seed); }
void add_jar_shelf(Modeller& to, int seed) { fill_shelves(to, ModelFiles::kJarShelf, seed); }

// The low ones have a light board in a dark frame on top.
constexpr double kLowFoot = 23.4;
Case low_case(double wide, double from = 0) { return {wide, kLowFoot, 6.4 + from, 0.8 + from, 24, 2.2}; }
void end_low_case(Modeller& to, const Case& size, double from = 0) {
    const double high = size.high(), front = size.front(), middle = size.wide / 2;
    for (const double x : {0.6, size.wide - 2.2}) to.block({x, front - 4, 0}, {x + 1.6, front + 0.1, high - 1}, 0.4, upright(Box::kBrown));
    to.block({0.3, size.back(), high - 2.4}, {size.wide - 0.3, front + 0.3, high}, 0.6, wood(Box::kDark, 1.1));
    to.block({0.6, front - 1.4, high - 3}, {size.wide - 0.6, front + 0.35, high - 1.2}, 0.4, wood(Box::kBrown, 1.05));
    for (const double x : {0.4, size.wide - 1.8}) to.block({x, front - 1.4, high - 2.6}, {x + 1.4, front + 0.5, high - 0.8}, 0.4, honey());
    if (to.is_fine()) to.plate(rounded(1.9, size.level(1.8 + from), size.wide - 1.9, size.level(5 + from), 0.5), {middle, size.level(3.4 + from)}, high - 0.2, high + 0.2, 0.15, wood(Box::kBrown));
    to.plate(rounded(2.8, size.level(2 + from), size.wide - 2.8, size.level(4.2 + from), 0.5), {middle, size.level(3.1 + from)}, high, high + 0.5, 0.25, honey(0.96));
}
void add_long_drawers(Modeller& to, int) { ModelFiles::put(to, ModelFiles::kLongDrawers); }
void add_short_drawers(Modeller& to, int) { ModelFiles::put(to, ModelFiles::kShortDrawers); }

// Four trays that one pulls out
void add_trays(Modeller& to, int seed) {
    const Case size = low_case(16);
    begin_case(to, size);
    Modeller front = to.upright({0, size.front(), 0});
    for (const double row : {20.0, 16.0, 12.0, 8.0}) {
        const double out = 0.5 * chance(seed, static_cast<int>(row), 215);
        front.block({3, size.line(row), -3}, {13, size.line(row + 1.2), -0.8}, 0.4, wood(Box::kBrown, 0.9));
        front.block({3.9, size.line(row + 0.9), -1.4}, {13, size.line(row + 2.1), 0.5 + out}, 0.5, honey());
        front.block({1, size.line(row + 2), -1.4}, {15, size.line(row + 3), 0.3}, 0.35, wood(Box::kBrown));
    }
    end_low_case(to, size);
}
void add_low_books(Modeller& to, double wide, int seed) {
    Case size = low_case(wide);
    size.top -= 1.5;
    bookcase(to, size, seed);
}
void add_long_books(Modeller& to, int seed) { add_low_books(to, 32, seed); }
void add_short_books(Modeller& to, int seed) { add_low_books(to, 16, seed); }
void add_niche(Modeller& to, int) {
    // A taller, narrower case of the same depth. A lone jug has room for a hand on its loop.
    const Case size{16, kLowFoot, 9.4, 1.88, 24, 2.45};
    open_shelves(to, size);
    const double z = ledge(to, size, 21.45), high = size.high(), back = size.back();
    pouring_jug(to, {7.49, size.front() - 3.98, z}, 3.36, 12.14, 1, Box::kRose);
    to.block({0.36, back, high - 2}, {15.64, size.front() + 0.3, high}, 0.48, wood(Box::kDark, 1.12));
    to.block({2.26, back + 1.34, high}, {13.74, size.front() - 1.32, high + 0.49}, 0.28, honey(0.94));
}

// The head of a case that is bent like the lid of a chest. Its light middle is one board, and its front has a pale rim. `arch` is how many rows
// its middle is above its ends.
void add_round_top(Modeller& to, const Case& size, double arch, double middle_wide) {
    const double front = size.front(), back = size.back(), low = size.high(), rise = arch / 0.559, half = size.wide / 2 - 0.6, middle = size.wide / 2;
    const auto bend = [&](double across) {  // from -1 to 1
        const double at = std::fabs(across);
        return low + rise * std::sqrt(std::max(1 - at * at * at, 0.0));
    };
    const int columns = to.is_fine() ? 16 : 8;
    const auto roof = [&](double from, double till, double over, const Paint& paint) {
        to.surface(columns, 1, paint, [&](double across, double below) {
            const double at = from + (till - from) * across;
            return Vector{middle + at * half, back + (front + 0.5 - back) * below, bend(at) + over};
        });
    };
    const double part = middle_wide / size.wide;
    roof(-1, -part, 0, wood(Box::kBrown));
    roof(part, 1, 0, wood(Box::kBrown));
    roof(-part, part, 0.05, honey(0.95));
    // Its front, and the rim that follows its edge
    Modeller face = to.upright({middle, front, 0});
    Outline outline;
    for (int i = 0; i <= 12; i++) {
        const double at = -1 + i / 6.0;
        outline.push_back({at * half, -bend(at) + 0.3});
    }
    outline.push_back({half, -low + 3});
    outline.push_back({-half, -low + 3});
    face.plate(outline, {0, -low - 1}, -1.4, 0.3, 0.3, wood(Box::kBrown, 1.04));
    if (AllAround::is_on()) to.set({middle, back + 0.4, 0}, {-1, 0, 0}, {0, 0, -1}, {0, -1, 0}).plate(outline, {0, -low - 1}, -1.4, 0.3, 0.3, wood(Box::kDark, 1.04));
    std::vector<Modeller::Knot> rim;
    for (int i = 0; i <= 12; i++) {
        const double at = -1 + i / 6.0;
        rim.push_back({{at * (half - 0.2), -bend(at) + 0.4, 0.2}, 0.6});
    }
    face.rod(rim, honey(1));
}

// A thick clear foot and a rolled lip. The preserves come up to the shoulder.
void preserve_jar(Modeller& to, Vector foot, double width, double high, Box::Colour fruit) {
    const Paint glass = painted(Box::kPaleGlass, Matter::kGlass, 0.66);
    const auto ring = [&](std::initializer_list<Dot> profile, const Paint& paint) { thrown(to, foot, width, high, profile, paint, 6); };
    ring({{0.84, 0}, {0.97, 0.095}}, glass);
    const Paint filling = painted(fruit, Matter::kGlass, 1.1, 0.85), cork = wood(Box::kSpice, 0.91);
    if (to.is_fine()) {
        ring({{0.97, 0.095}, {1, 0.48}, {0.94, 0.76}, {0.71, 0.85}}, filling);
        ring({{0.71, 0.85}, {0.81, 0.91}}, glass);
        ring({{0.81, 0.91}, {0.73, 0.98}, {0.01, 1}}, cork);
    } else {
        ring({{0.97, 0.095}, {0.95, 0.76}, {0.77, 0.91}}, filling);
        ring({{0.77, 0.91}, {0.01, 1}}, cork);
    }
    if (fruit == Box::kScarlet) ring({{1.02, 0.36}, {1.02, 0.53}}, painted(Box::kPaper, Matter::kCloth, 0.88));
}

// A house for glasses: a barrel roof with a boss in its gable, and jars in red, green and amber
void add_glasses(Modeller& to, int seed) {
    const Case size{32, 38.8, 18, 7, 40, 4.3};
    open_shelves(to, size, 0);
    Modeller front = to.upright({0, size.front(), 0});
    const double base = ledge(to, size, 37.03, true);
    to.block({14.8, size.back() + 0.75, base}, {17.2, size.front() - 0.28, -size.line(32.2) - 1.72}, 0.38, upright(Box::kDark));
    const auto fill = [&](double row, int first, std::initializer_list<Box::Colour> jars) {
        const double z = ledge(to, size, row, true);
        int i = 0;
        for (Box::Colour fruit : jars) {
            const auto own = [&](int n) { return chance(seed, first + i, n); };
            const Vector foot{6.62 + i * 3.76 + 0.26 * own(131), size.front() - 2.56 - 0.82 * own(132), z};
            preserve_jar(to, foot, 1.56 + 0.22 * own(133), 8.14 + 1.15 * own(134), fruit);
            i++;
        }
    };
    fill(32.2, 0, {Box::kAmber, Box::kAmber, Box::kLeaf, Box::kEmber, Box::kScarlet, Box::kAmber});
    fill(25.2, 6, {Box::kScarlet, Box::kScarlet, Box::kLeaf, Box::kForest, Box::kAmber, Box::kScarlet});
    add_round_top(to, size, 7, 17);
    // Its gable: a round boss between two triangles
    for (const double side : {-1.0, 1.0}) front.plate(side < 0 ? Outline{{8.6, size.line(17)}, {11.6, size.line(14)}, {11.8, size.line(17)}} : Outline{{20.2, size.line(17)}, {20.4, size.line(14)}, {23.4, size.line(17)}}, {16 + side * 5.2, size.line(16.2)}, 0.2, 0.7, 0.2, wood(Box::kDark));
    front.ball({16, size.line(15.4), 0.3}, {3.4, 4.2, 0.7}, wood(Box::kUmber, 1.1));
    front.ball({16, size.line(15.4), 0.5}, {2.7, 3.4, 1.5}, wood(Box::kDark, 1.15));
}

void add_wardrobe(Modeller& to, int) { ModelFiles::put(to, ModelFiles::kWardrobe); }
void add_cabinet(Modeller& to, int) { ModelFiles::put(to, ModelFiles::kCabinet); }

// One drawer may stand a little proud. Draw from the bottom up as
// before so the lips overlap in the same order in either camera.
void add_drawers(Modeller& to, int seed) {
    static constexpr std::string_view drawers[] = {"drawer 1", "drawer 2", "drawer 3", "drawer 4"};
    const int open = static_cast<int>(chance(seed, 0, 219) * 7);
    if (open >= 4) return ModelFiles::put(to, ModelFiles::kDrawers);
    const auto section = [open](std::string_view part) {
        if (part == "cornice") return 1;
        for (int i = 0; i < 4; ++i) if (part == drawers[i]) return i > open ? -1 : i < open ? 1 : 0;
        return -1;
    };
    ModelFiles::put(to, ModelFiles::kDrawers, 0, [&](auto part) { return section(part) < 0; });
    const auto forward = to.set({0, 1, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1});
    ModelFiles::put(forward, ModelFiles::kDrawers, 0, [&](auto part) { return section(part) == 0; });
    ModelFiles::put(to, ModelFiles::kDrawers, 0, [&](auto part) { return section(part) > 0; });
}

enum class Vessel { kJug, kBowl, kCup, kLidded, kJar };

// The unglazed foot flares out into the slip. A bowl continues out to the rim, a jug draws
// back in sharply, a cup goes straight up. Leave the near lip in front of the dark inside.
void crock(Modeller& to, Vector foot, double width, double high, Box::Colour colour, Vessel form) {
    const Paint glaze = painted(colour, Matter::kGlaze, 1.07, 0.79);
    const Paint lip = painted(Box::kLinen, Matter::kGlaze, 0.98, 0.96);
    const Paint clay = painted(Box::kSpice, Matter::kClay, 0.94);
    const auto turn = [&](std::initializer_list<Dot> profile, const Paint& paint) {
        thrown(to, foot, width, high, profile, paint);
    };
    const bool bowl = form == Vessel::kBowl, cup = form == Vessel::kCup, jug = form == Vessel::kJug;
    const double waist = bowl ? 0.67 : cup ? 0.88 : 0.93, shoulder = bowl ? 0.9 : 1;
    const double neck = bowl || cup ? 1 : jug ? 0.42 : form == Vessel::kJar ? 0.54 : 0.78;
    turn({{waist - 0.18, 0}, {waist, 0.26}}, clay);
    if (jug) turn({{waist, 0.26}, {shoulder, 0.5}, {0.78, 0.67}, {neck, 0.77}, {neck, 0.9}}, glaze);
    else turn({{waist, 0.26}, {shoulder, 0.57}, {neck, 0.9}}, glaze);
    if (form == Vessel::kLidded) {
        turn({{neck - 0.11, 1}, {0.18, 1.14}, {0.21, 1.28}, {0.02, 1.32}}, glaze);
    } else {
        turn({{neck - 0.11, 1}, {0.01, bowl ? 0.28 : 0.58}}, painted(Box::kUmber, Matter::kClay, bowl ? 1.16 : 0.72));
    }
    turn({{neck, 0.9}, {neck + 0.06, 0.97}, {neck - 0.11, 1}}, lip);
    if (cup || jug) {
        const auto ear = [&](double x, double z) { return Modeller::Knot{foot + Vector{width * x, 0, high * z}, 0.37}; };
        to.rod({ear(neck, 0.84), ear(1.34, 0.9), ear(1.51, 0.69), ear(1.38, 0.48), ear(0.96, 0.39)}, glaze);
    }
}

void add_dishes(Modeller& to, int) {
    const Case size{24, 38.6, 12.6, 0.8, 40, 2.4};
    open_shelves(to, size);
    const double at = size.front() - 3.6;
    double z = ledge(to, size, 35.6);
    crock(to, {7.6, at, z}, 3.37, 4.12, Box::kMauve, Vessel::kBowl);
    crock(to, {16, at, z}, 2.63, 5.34, Box::kPaleMauve, Vessel::kCup);
    z = ledge(to, size, 28.5);
    crock(to, {5.8, at, z}, 2.04, 6.7, Box::kLinen, Vessel::kJug);
    crock(to, {12.1, at, z}, 1.84, 5.4, Box::kPaleMauve, Vessel::kJar);
    crock(to, {17.45, at, z}, 2.24, 7.1, Box::kWarmCream, Vessel::kJug);
    z = ledge(to, size, 21.3, true);
    crock(to, {7.48, at + 0.28, z}, 3.24, 4.86, Box::kRosy, Vessel::kLidded);
    crock(to, {16.52, at + 0.38, z}, 3.05, 5.3, Box::kPaleMauve, Vessel::kJar);
    add_planks(to, size, 0.6, 23.4, {6.8, 10.6});
}

void add_small_dishes(Modeller& to, int) {
    const Case size{24, 38.4, 20.4, 9, 40, 2.4};
    open_shelves(to, size);
    const double at = size.front() - 3.62;
    double z = ledge(to, size, 35.5);
    crock(to, {7.6, at, z}, 3.25, 3.8, Box::kWarmCream, Vessel::kBowl);
    crock(to, {16.1, at + 0.89, z}, 2.35, 4.85, Box::kPaleMauve, Vessel::kCup);
    z = ledge(to, size, 28.87, true);
    crock(to, {7.1, at + 0.77, z}, 2.64, 6.9, Box::kLinen, Vessel::kJug);
    crock(to, {16.5, at + 0.27, z}, 3.25, 4.8, Box::kWarmCream, Vessel::kLidded);
    to.block({0.6, size.back(), size.high() - 2}, {23.4, size.front(), size.high()}, 0.54, wood(Box::kDark));
    add_round_top(to, size, 4, 12);
}

constexpr VillageBody kShelves[] = {
    {62, 80, add_jar_shelf, 24, 33, 25.6, 9, false}, {68, 81, add_jug_shelf, 24, 27, 25.6, 6.4, false}, {74, 81, add_bookcase, 24, 26, 25.6, 7.4, false}, {58, 85, add_glass_case, 16, 33, 17.6, 9, false},
    {62, 85, add_glasses, 16, 33, 17.6, 9, false}, {66, 85, add_wardrobe, 12, 33, 13.6, 9, false}, {69, 85, add_drawers, 12, 33, 13.6, 9, false}, {72, 85, add_cabinet, 12, 33, 13.6, 9, false},
    {75, 85, add_dishes, 12, 33, 13.6, 9, false}, {78, 85, add_small_dishes, 12, 33, 13.6, 9, false}, {58, 90, add_long_drawers, 16, 20.6, 17.6, 6, false}, {62, 90, add_long_books, 16, 20.6, 17.6, 6, false},
    {66, 90, add_trays, 8, 20.6, 9.6, 6, false}, {68, 90, add_short_drawers, 8, 20.6, 9.6, 6, false}, {70, 90, add_short_books, 8, 20.6, 9.6, 6, false}, {72, 90, add_niche, 8, 20.6, 9.6, 6, false}};

}  // namespace

void add_half(Modeller& to, const Vector& foot, std::initializer_list<Modeller::Ring> rings, const Paint& paint) {
    const std::vector<Modeller::Ring> all(rings);
    const int rows = static_cast<int>(all.size()) - 1;
    const bool is_whole = AllAround::is_on();
    to.surface((to.is_fine() ? 6 : 3) * (is_whole ? 2 : 1), rows, paint, [&](double across, double below) {
        const Modeller::Ring& ring = all[static_cast<size_t>(rows - std::lround(below * rows))];
        const double angle = is_whole ? kPi * (1.5 - 2 * across) : kPi * (1.06 - 1.12 * across);
        return Vector{foot.x + std::cos(angle) * ring.radius, foot.y + std::sin(angle) * ring.radius * 0.9, foot.z + ring.z};
    });
}
void add_ring_jug(Modeller& to, const Vector& foot, double size, PaintBox::Colour ring) {
    pouring_jug(to, foot, size, 3.62 * size, 1, ring);
}

const VillageBody* find_shelf(int column, int row) {
    for (const VillageBody& shelf : kShelves) {
        if (shelf.column == column && shelf.row == row) return &shelf;
    }
    return nullptr;
}

}  // namespace beyond
