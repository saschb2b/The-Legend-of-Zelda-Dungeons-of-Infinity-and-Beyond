#include <algorithm>
#include <cmath>
#include <vector>

#include "view/all_around.h"
#include "view/carpentry.h"
#include "view/chance.h"
#include "view/furniture.h"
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
void open_shelves(Modeller& to, const Case& size, double top = 2, bool library = false) {
    const double back = size.back(), front = size.front(), left = size.side, right = size.wide - left;
    to.block({left, back, 0.9}, {right, back + 0.85, size.high() - top}, 0.28, upright(Box::kUmber, 0.56));
    to.block({left, back + 0.85, 0.9}, {right, front - 0.8, 1.65}, 0.28, wood(Box::kDark));
    if (library && AllAround::is_on()) {
        // The two panels sit inside the stiles, flush with the inside of the case.
        Boarding frame{front - back, size.high() - top, 2.12, 2.46};
        frame.middle = frame.high * 0.56;
        frame.frame = upright(Box::kHoney, 0.96);
        frame.plain = upright(Box::kBrown, 1.12);
        frame.board = 7;
        frame.deep = left - 0.6 - 1.6;
        for (const Side side : {Side::kEast, Side::kWest}) {
            Modeller end = seen_from(to, side, 0.6, back, size.wide - 1.2, front - back);
            add_boarding(end, frame);
        }
        return;
    }
    for (double x : {0.6, right}) {
        const double end = x + left - 0.6;
        to.block({x, back, 0}, {end, front - 1.4, size.high() - top}, 0.34, upright(Box::kDark, 1.08));
        to.block({x, front - 1.4, 0}, {end, front, size.high() - top}, 0.46, library ? upright(Box::kHoney, 0.96) : upright(Box::kBrown, 1.08));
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

// Three maps lie in a small rack with rounded cheeks. The ends face out like the
// spines of the books. The paper inside each curl stays in shade.
void map_rack(Modeller& to, Vector foot, double deep) {
    for (double x : {0.0, 7.14}) {
        to.block(foot + Vector{x, -deep, 0}, foot + Vector{x + 0.62, 0, 5.34}, 0.25, upright(Box::kBrown));
    }
    for (int i = 0; i < 3; i++) {
        const double x = 2.26 + 3.24 * (i % 2) + (i == 2 ? 1.62 : 0), z = i < 2 ? 1.62 : 4.42;
        Modeller roll = to.upright(foot + Vector{x, 0.31 * (1 - i), z});
        roll.turned(0, 0, {{1.62, 0.08 - deep}, {1.62, 0}, {1.01, 0.08}}, painted(Box::kPaper, Matter::kFigure, 0.80 + 0.05 * i));
        roll.turned(0, 0, {{1.01, 0.08}, {0.76, -0.61}, {0.04, -0.63}}, painted(Box::kUmber, Matter::kFigure, 0.76));
    }
}

void library_shelf(Modeller& to, Vector foot, double span, double deep, double high, int seed, int shelf) {
    // Keep sets together. The larger books go towards the ends of the shelf,
    // a few atlases lie flat and the smaller volumes lean against their neighbours.
    constexpr Box::Colour kSet[] = {Box::kWine, Box::kPaper, Box::kSpice};
    const int first = (seed + 2 * shelf) % 3, gap = (seed / 3 + shelf) % 3;
    const bool maps = shelf == 1 && gap == 0, flat = shelf == 0 && seed % 3 != 1;
    const double width = (span - 2.76) / 3;
    for (int set = 0; set < 3; set++) {
        const double left = foot.x + set * (width + 1.38);
        const Box::Colour dye = kSet[(first + set) % 3];
        if (set == gap && maps) {
            map_rack(to, {left + 2.16, foot.y, foot.z}, deep);
            continue;
        }
        if (set == gap && flat) {
            for (int i = 0; i < 3; i++) {
                Modeller atlas = to.set({left + 0.46 + i * 0.42, foot.y - i * 0.24, foot.z + (i + 1) * 2.32},
                                        {0, 0, -1}, {0, 1, 0}, {1, 0, 0});
                bind(atlas, 2.32, deep - 0.36 * i, width - 0.92 - 0.8 * i, i == 2 ? Box::kSpice : dye, 0.93);
            }
            continue;
        }
        const bool lean = shelf == 2 && set == gap;
        const int count = lean || set == 1 || (shelf == 1 && set == 2) ? 4 : 5;
        const double space = (width - (lean ? 1.46 : 0)) / count;
        double x = left;
        for (int i = 0; i < count; i++) {
            const auto own = [&](int n) { return chance(seed + 13 * shelf, set * 5 + i, n); };
            const double end = left + space * (i + 1) + (i + 1 == count ? 0 : (own(210) - 0.5) * 0.88);
            // Someone has taken a volume out. Keep the neighbour that carries the leaning book.
            if (i == 1 && set == (gap + 1) % 3 && (shelf == 2 || (shelf == 1 && seed % 2 == 1))) {
                x = end;
                continue;
            }
            const double height = high - (i == 2 ? 1.3 : 0.54) * own(211), shift = lean && i == count - 1 ? 1.46 : 0;
            const double s = shift / height, c = std::sqrt(1 - s * s);
            Modeller book = to.set({x + shift, foot.y - 0.4 * own(212), foot.z}, {c, 0, s}, {0, 1, 0}, {-s, 0, c});
            bind(book, end - x - 0.24, deep - 0.66 * own(213), height, dye, 0.98 + 0.15 * own(214));
            x = end;
        }
    }
}

void add_books(Modeller& to, const Case& size, double z, double high, int seed, int shelf) {
    const double edge = size.front() - 0.88, depth = std::min(5.7, edge - size.back() - 1.38);
    const double left = size.side + 0.35, span = size.wide - 2 * left;
    const auto group = [&](double x, double width, int count, bool lean) {
        book_group(to, {left + x, edge, z}, width, depth, high, seed + 13 * shelf + static_cast<int>(x * 7), count, lean);
    };
    if (size.wide > 40) {
        library_shelf(to, {left, edge + 0.12, z}, span, edge - size.back() - 2.0, high, seed, shelf);
    } else if (size.wide < 20) {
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

void bookcase(Modeller& to, const Case& size, int seed, int count) {
    constexpr double kTop = 1.42;
    open_shelves(to, size, kTop, count == 3);
    const double high = size.high(), front = size.front(), wide = size.wide;
    const double pitch = (high - 4.8) / count;
    for (int i = 0; i < count; i++) {
        const double row = size.foot - (3.45 + i * pitch) * kTowardsY;
        add_books(to, size, ledge(to, size, row, count == 3), pitch - (count == 2 ? 3.8 : 2.08), seed, i);
    }
    if (wide > 40) {
        // A pale board let into its frame. From the aisle behind, the back is boarded too.
        const double back = size.back();
        to.block({1.9, back + 1.4, high - kTop}, {wide - 1.9, front - 1.4, high - 0.17}, 0.23, wood(Box::kPine, 0.96));
        for (double y : {back, front - 1.4}) to.block({0.2, y, high - kTop}, {wide - 0.2, y + 1.4, high + 0.22}, 0.32, honey());
        for (double x : {0.2, wide - 1.9}) to.block({x, back + 1.4, high - kTop}, {x + 1.7, front - 1.4, high + 0.22}, 0.32, honey());
        if (AllAround::is_on()) {
            Boarding how{wide - 1.2, high - kTop, 2.8, 2.6};
            how.frame = upright(Box::kHoney, 0.94);
            how.plain = upright(Box::kBrown, 1.03);
            how.middle = high * 0.52;
            how.board = 6;
            Modeller behind = seen_from(to, Side::kBack, 0.6, back - 1.09, wide - 1.2, front - back);
            add_boarding(behind, how);
        }
        return;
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

void candlestick(Modeller& to, Vector foot, double wax) {
    const Paint iron = painted(Box::kSoot, Matter::kIron, 1.12);
    // Two feet behind the stem, the third in front. Their triangle contains the candle.
    for (double side : {-1.0, 0.0, 1.0}) {
        const Vector end{side * 2.08, side == 0 ? 2.33 : -1.32, 0.38};
        to.rod({{foot + end, 0.43}, {foot + Vector{0, 0, 2.97}, 0.53}}, iron);
    }
    const double x = foot.x, y = foot.y, z = foot.z;
    to.turned(x, y, {{0.52, z + 2.94}, {0.5, z + 4.12}, {0.48, z + 10.77}, {1.86, z + 12.63},
                    {1.87, z + 13.41}, {1.49, z + 13.36}, {1.04, z + 12.96}}, iron);
    // The amber stub has burned down into its cup. It has a black wick and gives no light.
    to.turned(x, y, {{1.04, z + 12.96}, {1.07, z + wax}, {0.71, z + wax + 0.09}, {0.11, z + wax - 0.25}},
              painted(Box::kAmber, Matter::kBone, 1.09));
    if (to.is_fine()) to.rod({{{x, y, z + wax - 0.24}, 0.17}, {{x + 0.16, y, z + wax + 0.48}, 0.13}}, iron);
}

// The bowls are wide and shallow, the cups stand on narrow feet. Both are glazed up to the rim.
void earthenware(Modeller& to, Vector foot, double width, double high, bool bowl, Box::Colour colour) {
    const double heel = bowl ? 0.49 : 0.68;
    thrown(to, foot, width, high, {{heel, 0}, {heel + 0.07, 0.18}, {bowl ? 0.84 : 0.9, 0.54}, {1, 0.92}},
           painted(colour, Matter::kGlaze, 1.07, 0.68));
    thrown(to, foot, width, high, {{0.88, 1}, {0.67, 0.54}, {0.02, 0.26}}, painted(colour, Matter::kClay, 0.49));
    thrown(to, foot, width, high, {{1, 0.92}, {0.97, 1}, {0.88, 1}}, painted(Box::kRosy, Matter::kGlaze, 1.13));
}

void add_jug_shelf(Modeller& to, int seed) {
    const Case size{48, 30.6, 17.48, 10.08, 32, 3};
    open_shelves(to, size);
    const double y = size.front(), high = size.high();
    const double bottom = ledge(to, size, 28.64);
    for (int i = 0; i < 4; i++) {
        const double x = 11.35 + i * 8.44;
        earthenware(to, {x, y - 2.97, bottom}, 2.48, 3.68 + 0.33 * chance(seed, i, 212), false, i < 2 ? Box::kRose : Box::kSpice);
    }
    const double middle = ledge(to, size, 23.62, true, 0.78);
    for (int i = 0; i < 4; i++) {
        const double x = 11.35 + i * 8.44, pair = i % 2 == 0 ? 0.47 : -0.47;
        earthenware(to, {x + pair, y - 4.06, middle}, 3.36, 3.52, true, Box::kSpice);
    }
    // A thick top with a stop along the back, so the jugs stand clear of the wall.
    const double line = y - 4.39;
    to.block({0.4, size.back(), high - 2}, {47.6, line - 0.48, high}, 0.32, honey(0.91));
    to.block({0.4, line - 0.48, high - 2}, {47.6, y + 0.17, high}, 0.43, honey(0.98));
    to.block({0.7, size.back(), high}, {47.3, size.back() + 0.98, high + 0.9}, 0.28, wood(Box::kBrown));
    for (double x : {4.61, 43.39}) candlestick(to, {x, line, high}, x < 24 ? 15.44 : 14.76);
    for (int i = 0; i < 4; i++) {
        const double x = 11.35 + 8.44 * i, width = 3.01 + 0.25 * chance(seed, i, 213);
        pouring_jug(to, {x, line + 0.25 + 0.45 * chance(seed, i, 214), high}, width, 10.52 + 1.5 * chance(seed, i, 215), i < 2 ? -1 : 1, Box::kRose);
    }
}

// Everything that anybody in the village has written down, below a pale board in its frame
void add_bookcase(Modeller& to, int seed) { bookcase(to, {48, 31, 9.6, 0.4, 32, 3.4}, seed, 3); }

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
// The long and short chests share the same shallow recess. A fingertip hooks over the
// upper edge. Its lower bevel has been rubbed smooth by the side of a thumb.
void finger_pull(Modeller& front, double x, double y, double out) {
    const double back = out - 1.08;
    add_sheet(front, {x - 1, y - 0.79, back}, {x + 1, y - 0.79, back}, {x - 1, y + 0.79, back}, {x + 1, y + 0.79, back}, wood(Box::kUmber, 0.48));
    const auto rim = [&](int corner, bool inner) {
        const double half = inner ? 1 : 1.32, high = inner ? 0.79 : 1.2;
        return Vector{x + (corner == 0 || corner == 3 ? half : -half), y + (corner < 2 ? high : -high), inner ? back : out};
    };
    for (int i = 0; i < 4; i++) {
        const int next = (i + 1) % 4;
        add_sheet(front, rim(i, false), rim(next, false), rim(i, true), rim(next, true), i == 0 ? honey() : wood(Box::kDark));
    }
}

void add_low_drawers(Modeller& to, double wide, std::initializer_list<double> pulls) {
    const Case size = low_case(wide);
    begin_case(to, size);
    Modeller front = to.upright({0, size.front(), 0});
    constexpr double kBack = -1.12, kLip = 1.1, kFoot = 0.33;
    add_sheet(front, {2, size.line(7), kBack}, {wide - 2, size.line(7), kBack},
              {2, size.line(23), kBack}, {wide - 2, size.line(23), kBack}, wood(Box::kUmber, 0.55));
    for (const double row : {20.0, 16.0, 12.0, 8.0}) {
        const double left = 2.44, right = wide - left, top = size.line(row), bottom = size.line(row + 3.58);
        const double y = (top + bottom) / 2 + 0.24, out = row == 16 ? 0.62 : 0.38;
        const Paint face = wood(Box::kBrown, 1.1);
        const auto flat = [&](double l, double t, double r, double b) {
            add_sheet(front, {l, t, out}, {r, t, out}, {l, b, out}, {r, b, out}, face);
        };
        // One bevel runs the width of the board above each row of holes.
        add_sheet(front, {left, top, kBack}, {right, top, kBack}, {left, top + kLip, out}, {right, top + kLip, out}, wood(Box::kPine, 0.98));
        if (AllAround::is_on()) {
            // The fronts project past the posts. Each end follows both bevels back to the case.
            const Paint end = wood(Box::kDark);
            add_sheet(front, {left, bottom - kFoot, out}, {right, bottom - kFoot, out}, {left, bottom, kBack}, {right, bottom, kBack}, end);
            add_sheet(front, {left, top, kBack}, {left, top + kLip, out}, {left, bottom, kBack}, {left, bottom - kFoot, out}, end);
            add_sheet(front, {right, top + kLip, out}, {right, top, kBack}, {right, bottom - kFoot, out}, {right, bottom, kBack}, end);
        }
        flat(left, top + kLip, right, y - 1.2);
        flat(left, y + 1.2, right, bottom - kFoot);
        double start = left;
        for (double x : pulls) {
            flat(start, y - 1.2, x - 1.32, y + 1.2);
            finger_pull(front, x, y, out);
            start = x + 1.32;
        }
        flat(start, y - 1.2, right, y + 1.2);
    }
    end_low_case(to, size);
}
void add_long_drawers(Modeller& to, int) { add_low_drawers(to, 32, {8, 24}); }
void add_short_drawers(Modeller& to, int) { add_low_drawers(to, 16, {8}); }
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
    bookcase(to, size, seed, 2);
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

// The glass bows a little between the lead bars. The crowns are off centre, so a light
// in the room catches a different part of each pane.
void glazed_door(Modeller& front, const Case& size, double left, int seed) {
    const double right = left + 12.15, middle = (left + right) / 2;
    const double top = size.line(15.8), tall = (size.line(33.9) - top) / 3;
    const Paint lead = painted(Box::kNight, Matter::kIron, 1.17);
    front.block({left + 1.14, top + 1.25, -2.72}, {right - 1.14, top + 3 * tall - 1.25, -1.56}, 0.22, painted(Box::kBlueGlass, Matter::kGlass, 0.74));
    const auto rail = [&](double y) {
        front.block({left + 1.14, y, -2.65}, {right - 1.14, y + 1.25, 0.15}, 0.28, wood(Box::kUmber));
    };
    rail(top + 3 * tall - 1.25);
    for (int i = 5; i >= 0; i--) {
        const double x = middle + (i % 2 ? 2.68 : -2.68);
        const double first = top + (i / 2) * tall + (i < 2 ? 1.25 : 0.56);
        const double last = top + (i / 2 + 1) * tall - (i >= 4 ? 1.25 : 0.56);
        // A slight twist runs from the top of the door to its foot. Each pane sits a little differently in its leads.
        const double lean = 0.28 * (chance(seed, i, 602) - 0.5), rise = 0.23 * chance(seed, i, 603);
        const double slant = (i / 2 - 1) * 0.19 + lean + (i % 2 ? -0.29 : 0.29);
        const Paint glass = painted(Box::kBlueGlass, Matter::kGlass, 1.14 + rise, 0.78, kCatchesWindow);
        const int steps = front.is_fine() ? 5 : 3;
        front.shell(steps, steps, glass, [&](double across, double below) {
            const double u = 2 * across - 1, v = 2 * below - 1;
            const double crown = (1 - u * u) * (0.27 + 0.48 * rise - 0.09 * v * v) + u * (slant + v * (0.13 + lean));
            return Vector{x + 2.25 * u, first + (last - first) * below, -1.07 + crown};
        });
        // Each bar lies over the top of the panes below it, under the ones above it.
        if (i == 4 || i == 2) front.block({left + 1.14, first - 1.12, -1.56}, {right - 1.14, first, -0.22}, 0.21, lead);
    }
    rail(top);
    front.block({middle - 0.43, top + 1.25, -1.56}, {middle + 0.43, top + 3 * tall - 1.25, -0.14}, 0.21, lead);
    for (double x : {left, right - 1.14}) front.block({x, top, -2.65}, {x + 1.14, top + 3 * tall, 0.15}, 0.26, upright(Box::kUmber));
    const double pin = left < 16 ? left : right;
    for (double y : {top + 4.1, top + 3 * tall - 4.1}) {
        front.rod({{{pin, y - 1.64, 0.12}, 0.55}, {{pin, y + 1.64, 0.12}, 0.55}}, painted(Box::kDullSteel, Matter::kIron));
    }
}

void add_glass_case(Modeller& to, int seed) {
    const Case size{32, 38.6, 13, 0.8, 40};
    open_shelves(to, size);
    Modeller front = to.upright({0, size.front(), 0});
    front.block({3.6, size.line(35.6), -3}, {28.4, 0, -0.16}, 0.4, wood(Box::kUmber, 1.25));
    front.block({3.6, size.line(33.9), -3}, {28.4, size.line(35.6), 0.54}, 0.52, wood(Box::kBrown, 1.14));
    glazed_door(front, size, 3.6, seed);
    glazed_door(front, size, 16.25, seed + 1);
    add_planks(to, size, 3.6, 28.4, {4.65, 8.82});
    for (double x : {0.6, 28.4}) {
        to.block({x, size.back(), size.high() - 2}, {x + 3, size.front() + 0.5, size.high() + 0.3}, 0.6, honey());
        for (double y : {size.back() + 1.4, size.front() - 1.4}) to.ball({x + 1.5, y, size.high() + 0.3}, {0.6, 0.55, 0.3}, wood(Box::kDark));
    }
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

// Only the bevel and the exposed face show where the joinery is let into the door.
void moulding(Modeller& front, Vector a, Vector b, double cut, const Paint& paint) {
    const auto corner = [&](int i, double edge) {
        const bool right = i == 1 || i == 2, bottom = i == 2 || i == 3;
        return Vector{right ? b.x - edge : a.x + edge, bottom ? b.y - edge : a.y + edge, edge > 0 ? b.z : a.z};
    };
    for (int i = 0; i < 4; i++) {
        front.shell(1, 1, paint, [&](double across, double below) { return corner((i + (across > 0)) % 4, cut * below); });
    }
    front.shell(1, 1, paint, [&](double across, double below) { return corner(below > 0 ? (across > 0 ? 2 : 3) : (across > 0 ? 1 : 0), cut); });
}

// The raised edge follows one curve across both doors. The wood is lighter along the worn bevel.
void wardrobe_arch(Modeller& front, double inner, double sign) {
    constexpr Dot curve[] = {{0, -41.69}, {2.84, -41.28}, {5.18, -40.48}, {6.83, -39.4}, {8.04, -38}, {8.67, -36.68}};
    const auto edge = [&](double along, int row) {
        const double u = sign < 0 ? 1 - along : along;
        const Dot corner = curve[static_cast<size_t>(std::lround(5 * u))];
        const double x = inner + sign * corner.x;
        if (row == 0) return Vector{x, corner.y, -2.05};
        if (row == 1) return Vector{x, corner.y, -0.81};
        if (row == 2) return Vector{x, corner.y + 0.91, -0.17};
        return Vector{x, -35.6, -0.17};
    };
    Paint rail = wood(Box::kSpice, 0.86);
    rail.fibres = Modeller::kHewn;
    for (int i = 0; i < 3; i++) {
        front.shell(5, 1, i == 1 ? wood(Box::kHoney, 1.18) : rail, [&](double along, double down) {
            return edge(along, i + (down > 0));
        });
    }
    // Close the end grain at the joint and at the hinge.
    rail.fibres = Modeller::kCutEnd;
    for (double end : {0.0, 1.0}) {
        front.shell(2, 1, rail, [&](double along, double down) {
            const double u = end == 0 ? along : 1 - along;
            Vector at = edge(end, static_cast<int>(2 * u));
            if (down > 0) at.y = -35.6;
            return at;
        });
    }
}

void wardrobe_door(Modeller& front, double sign) {
    const Paint frame = upright(Box::kSpice, 0.81);
    const Paint iron = painted(Box::kSoot, Matter::kIron, 1.08);
    const double inner = 12 + sign * 0.29;
    const auto x = [&](double d) { return inner + sign * d; };
    const double outer = x(8.67), left = std::min(inner, outer), right = std::max(inner, outer);
    const double a = left + 1.42, b = right - 1.42;
    moulding(front, {a, -35.6, -2.05}, {b, -12.78, -0.98}, 0.51, upright(Box::kDark, 0.76));
    for (double at : {left, b}) moulding(front, {at, -35.6, -2.05}, {at + 1.42, -11.12, -0.17}, 0.23, frame);
    moulding(front, {a, -12.78, -2.05}, {b, -11.12, -0.17}, 0.31, wood(Box::kSpice, 0.78));
    wardrobe_arch(front, inner, sign);
    for (double level : {-33.2, -15.1}) {
        const double hinge = outer + sign * 0.42;
        moulding(front, {hinge - 0.84, level - 1.28, -0.24}, {hinge + 0.84, level + 1.28, 0.44}, 0.19, iron);
    }
    const double handle = x(3.56);
    front.turned(handle, -25.2, {{0.97, -0.98}, {0.64, 0.57}, {0.91, 1.14}, {0.2, 1.47}}, painted(Box::kDullGold, Matter::kSteel));
    front.cord(oval({handle, -22.66}, 2.26, 2.26, front.is_fine() ? 14 : 8), 0.76, 0.49, iron);
}

void add_wardrobe(Modeller& to, int) {
    const Case size{24, 38.6, 12.6, 0.8, 40, 2.6};
    const double back = size.back(), y = size.front(), h = size.high();
    const Paint frame = upright(Box::kDark, 0.96), panel = upright(Box::kSpice, 0.56), rail = wood(Box::kSpice, 0.76);
    Modeller front = to.upright({0, y, 0});
    to.block({2.6, back, 2.4}, {21.4, y - 2.05, 35.6}, 0.44, upright(Box::kCoal, 0.47));
    // The arch is cut into the doors. A full board behind it closes both corners up to the cornice.
    to.block({2.6, back, 35.6}, {21.4, y - 2.05, h - 3.4}, 0.23, upright(Box::kBrown, 0.87));
    for (double x : {0.88, 21.4}) {
        const double end = x + 1.72;
        to.block({x, back, 0}, {end, back + 2.6, h - 3.4}, 0.46, frame);
        to.block({x, back + 2.6, 2.4}, {end, y - 2.6, 5.2}, 0.35, rail);
        to.block({x + 0.36, back + 2.6, 5.2}, {end - 0.36, y - 2.6, h - 6.2}, 0.29, panel);
        to.block({x, back + 2.6, h - 6.2}, {end, y - 2.6, h - 3.4}, 0.35, rail);
        to.block({x, y - 2.6, 0}, {end, y + 0.34, h - 3.4}, 0.46, frame);
    }
    to.block({0.52, y - 0.36, 2.4}, {23.48, y + 1.47, 4.26}, 0.53, rail);
    // A single drawer slides between the posts. Its curved ends let a little of the recess show.
    front.block({3.21, -9.93, -2.05}, {20.79, -4.55, 0.29}, 0.82, wood(Box::kSpice, 0.8));
    front.turned(12, -7.24, {{0.68, 0.29}, {1.05, 0.99}, {0.78, 1.58}, {0.22, 1.76}}, painted(Box::kSoot, Matter::kIron));
    for (double sign : {-1.0, 1.0}) wardrobe_door(front, sign);
    to.block({0.7, back, h - 3.4}, {23.3, y + 0.33, h - 1.68}, 0.43, wood(Box::kDark, 0.63));
    const double joint = size.level(6.6);
    to.block({0.3, back, h - 1.68}, {23.7, joint, h}, 0.56, wood(Box::kSpice, 0.85));
    to.block({0.3, joint, h - 1.68}, {23.7, y + 1.39, h}, 0.64, wood(Box::kSpice, 0.93));
}

// Four drawers, each a little darker than the one above it
void add_drawers(Modeller& to, int seed) {
    const Case size{24, 38.6, 12.6, 0.8, 40, 2.4};
    begin_case(to, size);
    // One is not quite closed.
    const int open = static_cast<int>(chance(seed, 0, 219) * 7);
    const double rows[] = {15, 21, 27, 31.4}, ends[] = {20, 26, 30.6, 35};
    to.block({2, size.front() - 2, 0}, {22, size.front() - 0.2, size.high() - 4}, 0.4, wood(Box::kUmber, 0.9));
    for (int i = 3; i >= 0; i--) {
        Modeller drawer = to.upright({0, size.front() + (i == open ? 1 : 0), 0});
        add_drawer(drawer, size, 3.8, 20.2, rows[i], ends[i], i < 2 ? honey() : wood(Box::kBrown), upright(i ? Box::kDark : Box::kBrown, 1.05));
        add_pull(drawer, size, 12, rows[i] + 1.7, 1.2);
    }
    add_planks(to, size, 0.6, 23.4, {6.8});
    for (const double x : {0.6, 21.4}) to.block({x, size.front() - 4, 0}, {x + 2, size.front() + 0.2, size.high() - 4}, 0.5, upright(Box::kBrown, 0.98));
}
// Two small doors below the drawers. The curved skirt leaves the floor visible
// between the feet, and the wooden handles sit on two short tenons each.
void add_cabinet(Modeller& to, int) {
    const Case size{24, 38.4, 15.6, 4.8, 40, 2.4};
    const double back = size.back(), y = size.front(), low = 6.7;
    const Paint frame = upright(Box::kBrown), dark = wood(Box::kUmber, 0.63);
    for (double x : {2.35, 21.65}) {
        const double splay = x < 12 ? -0.5 : 0.5;
        for (double z : {back + 2.4, y - 2.1}) {
            to.tapered({x - 1.48 + splay, z - 1.93, x + 1.48 + splay, z + 1.93, 0}, {x - 1.28, z - 1.84, x + 1.28, z + 1.84, low}, 0.42, frame);
        }
        to.block({x - 1.5, back, low - 0.58}, {x + 1.5, y, size.high()}, 0.44, frame);
    }
    to.block({3.85, back, low}, {20.15, y - 1.2, size.high()}, 0.3, dark);
    Modeller front = to.upright({0, y, 0});
    const auto skirt = [&](int i, bool edge) {
        const double arch = 2.6 * std::sin(kPi * i / 12);
        return Vector{2.4 + 1.6 * i, -low + (edge ? 3.4 - arch : 0), -0.16};
    };
    for (int i = 0; i < 12; i++) add_sheet(front, skirt(i, false), skirt(i + 1, false), skirt(i, true), skirt(i + 1, true), wood(Box::kDark));
    for (double x : {3.91, 12.32}) front.block({x, size.line(29.72), -1.26}, {x + 7.77, -low, 0.32}, 0.34, upright(Box::kDark, 1.1));
    for (double row : {24.0, 17.0}) {
        const double top = size.line(row + (row == 24 ? -0.46 : 0.34)), bottom = size.line(row == 24 ? 29.14 : 23);
        front.block({3.91, top, -1.22}, {20.09, bottom, 0.46}, 0.52, wood(row == 24 ? Box::kDark : Box::kBrown, 1.04));
        const double middle = (top + bottom) / 2;
        front.block({9.12, middle - 1.53, 0.42}, {14.88, middle + 1.53, 0.76}, 0.16, dark);
        for (double x : {10.1, 13.9}) front.block({x - 0.5, middle - 0.78, 0.46}, {x + 0.5, middle + 0.78, 1.94}, 0.21, wood(Box::kDark));
        front.block({9.52, middle - 0.86, 1.88}, {14.48, middle + 0.86, 2.98}, 0.42, honey(1));
    }
    add_round_top(to, size, 4, 12);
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

// Three flasks of blown glass. Their mouths are open and the foot is thick where the glass cooled.
void flask(Modeller& to, Vector foot, double height) {
    const Paint blue = painted(Box::kBlueGlass, Matter::kGlass, 1.24, 0.85, kCatchesWindow);
    const Paint rim = painted(Box::kPaleGlass, Matter::kGlass, 1.04, 0.92, kCatchesWindow);
    thrown(to, foot, 2.56, height, {{0.80, 0}, {0.91, 0.11}}, rim);
    thrown(to, foot, 2.56, height, {{0.91, 0.11}, {1, 0.33}, {0.83, 0.50}, {0.36, 0.75}, {0.33, 0.91}}, blue);
    thrown(to, foot, 2.56, height, {{0.33, 0.91}, {0.43, 0.98}, {0.26, 1}}, rim);
    thrown(to, foot, 2.56, height, {{0.26, 1}, {0.02, 0.88}}, painted(Box::kNight, Matter::kGlass));
}

void add_jar_shelf(Modeller& to, int seed) {
    const Case size{48, 38.6, 12, 0.8, 40};
    open_shelves(to, size);
    const double face = size.front(), y = face - 3.58;
    Modeller front = to.upright({0, face, 0});
    for (double left : {3.8, 24.2}) {
        add_drawer(front, size, left, left + 20, 34.2, 38.1, honey(), wood(Box::kBrown));
        add_pull(front, size, left + 10, 35.6, 1.64);
    }
    const double bottom = ledge(to, size, 33);
    for (int i = 0; i < 5; i++) {
        const double x = 8.45 + 7.72 * i, width = 3.08 + 0.35 * chance(seed, i, 218);
        crock(to, {x, y + 0.26 * (i % 2), bottom}, width, 3.82, i % 2 ? Box::kPaleMauve : Box::kMauve, Vessel::kBowl);
    }
    const double middle = ledge(to, size, 27.8, true, 0.42);
    for (double x : {7.56, 15.26}) crock(to, {x, y, middle}, 2.23, 5.86, Box::kPaleMauve, Vessel::kCup);
    crock(to, {23.86, y, middle}, 2.97, 6.28, Box::kLinen, Vessel::kJar);
    to.rod({{{26.1, y, middle + 3.2}, 0.93}, {{27.52, y, middle + 4.52}, 0.76}, {{28.17, y, middle + 5.84}, 0.68}},
           painted(Box::kLinen, Matter::kGlaze, 1.07));
    for (double x : {32.67, 40.09}) crock(to, {x, y, middle}, 3.08, 4.44, Box::kMauve, Vessel::kBowl);
    const double top = ledge(to, size, 21, true, 0.55);
    for (double x : {9.28, 18.34}) crock(to, {x, y - 0.86, top}, 3.68, 6.16, Box::kLinen, Vessel::kJar);
    for (int i = 0; i < 3; i++) flask(to, {27.53 + 6.32 * i, y + 0.69, top}, 7.74 + 0.68 * chance(seed, i, 219));
    add_planks(to, size, size.side, size.wide - size.side, {3.4, 8.4}, 2.45);
    for (double x : {0.6, 44.4}) to.block({x, size.back(), size.high() - 2}, {x + 3, face, size.high()}, 0.41, honey());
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
