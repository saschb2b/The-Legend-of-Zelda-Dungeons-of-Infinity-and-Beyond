// The pillars before the walls of dungeons (pilasters.h). Several kinds of dungeon share a form, each in the tones of its own drawing.
#include <algorithm>
#include <cmath>

#include "view/carvings.h"
#include "view/paint_box.h"
#include "view/pilasters.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Slice = Modeller::Slice;

constexpr double kMiddle = 8, kPi = 3.14159265358979323846;
// Below the stones that lie on the wall's top, and with them. Those stand out a little.
constexpr double kTop = 28.8, kRim = 34.8, kBehind = 1.4;

struct Tone { double column, row; };
struct Tones {
    Paint dark, shade, mid, light, bright;
    Paint edge, panel;  // of its head,
    Paint line;         // and of the line around that
    Paint rim;  // of what lies as high as the top of the wall. No light gets there
};

// --- Plans -----------------------------------------------------------------------------------------------------------

// Those of a pillar that goes into the wall end at its sides, and the others go all around.
Outline round_plan(int pieces, bool whole) {
    Outline plan;
    for (int i = 0; i <= pieces * (1 + whole); i++) plan.push_back({-std::cos(kPi * i / pieces), std::sin(kPi * i / pieces)});
    return plan;
}

// Its edges are worn round.
Outline edged_plan(bool fine, bool whole) {
    Outline corners{{-1, 0}, {-1, 0.62}, {-0.52, 1}, {0.52, 1}, {1, 0.62}, {1, 0}};
    if (whole) corners = {{-1, 0}, {-1, 0.5}, {-0.5, 1}, {0.5, 1}, {1, 0.5}, {1, -0.5}, {0.5, -1}, {-0.5, -1}, {-1, -0.5}, {-1, 0}};
    if (!fine) return corners;
    Outline plan{corners.front()};
    for (size_t i = 1; i + 1 < corners.size(); i++) {
        constexpr double kWorn = 0.16;
        const Dot &before = corners[i - 1], &here = corners[i], &after = corners[i + 1];
        plan.push_back({here.x + (before.x - here.x) * kWorn, here.y + (before.y - here.y) * kWorn});
        plan.push_back({here.x + (after.x - here.x) * kWorn, here.y + (after.y - here.y) * kWorn});
    }
    plan.push_back(corners.back());
    return plan;
}

// Hollows all around, with sharp edges between them
Outline fluted_plan(bool fine, int flutes, double deep, bool whole) {
    const int pieces = fine ? 3 : 1;
    Outline plan;
    for (int i = 0; i <= flutes * pieces * (1 + whole); i++) {
        const double angle = kPi * i / (flutes * pieces), out = 1 - deep * std::sin(kPi * (i % pieces) / pieces);
        plan.push_back({-std::cos(angle) * out, std::sin(angle) * out});
    }
    return plan;
}

// --- Parts -----------------------------------------------------------------------------------------------------------

// A pillar that stands free is slimmer, because one sees all of it.
struct Builder {
    Modeller& to;
    const Tones& tones;
    const PilasterPlace& place;
    const bool smooth, pale;  // as the walls that it stands before. The other has a pale line around its head
    const bool whole = place.stand == PilasterPlace::kUpright;
    const double size = whole ? 0.80 : 1, before = whole ? 1.6 : 0;  // and so far is its middle from the foot of the wall
    const Outline round = round_plan(to.is_fine() ? 12 : 6, whole), edged = edged_plan(to.is_fine(), whole);

    Vector at(double aside, double out, double z) const { return {kMiddle + aside * size, before + out * size, z}; }
    void body(const Outline& plan, std::initializer_list<Slice> slices, const Paint& paint) const {
        std::vector<Slice> all(slices);
        for (Slice& slice : all) slice.wide *= size, slice.deep *= size;
        to.pillar(kMiddle, before, plan, all, paint);
    }
    // A ring with round edges, from one height to another
    void ring(double low, double high, double wide, const Paint& paint) const {
        const double soft = std::min((high - low) * 0.35, 0.8);
        if (to.is_fine()) {
            body(round, {{low, wide - soft, wide - 0.2 - soft}, {low + soft, wide, wide - 0.2}, {high - soft, wide, wide - 0.2}, {high, wide - soft, wide - 0.2 - soft}, {high, wide - 3, wide - 3.2}}, paint);
        } else {
            body(round, {{low, wide, wide - 0.2}, {high - soft, wide, wide - 0.2}, {high, wide - 3, wide - 3.2}}, paint);
        }
    }
    // What it carries: a slab before the wall's rim, with a panel that lies in a border, or a stone that goes on from that rim.
    // `out`: how far a free one stands out before the pillar's middle
    void head(double low, double wide, double deep, double out = 6) const {
        const Paint &border = tones.edge, &panel = tones.panel;
        if (!whole) {
            to.pillar(kMiddle, kBehind, edged, {{low - 1.2, wide - 1.4, deep - 1.4}, {low, wide - 0.2, deep - 0.2}, {low + 0.5, wide, deep}, {kTop - 1, wide, deep}}, border);
            to.pillar(kMiddle, kBehind, edged, {{kTop - 1.1, wide + 0.1, deep + 0.1}, {kTop - 0.5, wide + 0.1, deep + 0.1}, {kTop, wide - 0.6, deep - 0.6}, {kTop, 0.1, 0.1}}, tones.line);
            const double less = pale ? 0.6 : 0;
            to.pillar(kMiddle, kBehind, edged, {{kTop - 0.1, wide - 2 + less, deep - 1.8 + less}, {kTop + 0.25, wide - 2.3 + less, deep - 2.1 + less}, {kTop + 0.25, 0.1, 0.1}}, panel);
            return;
        }
        // Its capital has the stone of the shaft. Behind that lies a stone of the crown, which is higher, or the pale edge of that goes on.
        constexpr double kCrown = 5;
        const double half = out < 6 ? 4.8 : 5.6;
        const auto back = [&](double z) { return -place.lean * z / kRim; };
        const double left = kMiddle - half, right = kMiddle + half;
        if (!pale) to.block({left - 1, back(kRim) - 1, kTop - 1}, {right + 1, back(kRim) + kCrown, kRim}, 1.2, tones.rim);
        if (smooth || pale) {
            // It is round before the wall, and has a light edge.
            const auto slab = [&](double from, double till, double less, double soft, const Paint& paint) {
                const double front = before + out - less, cut = std::min(3.4, out);
                const Outline outline{{right - less, back(kTop)}, {right - less, front - cut}, {right - less - cut, front}, {left + less + cut, front}, {left + less, front - cut}, {left + less, back(kTop)}};
                to.plate(to.is_fine() ? softened(outline, 1) : outline, {kMiddle, front - 7}, from, till, soft, paint);
            };
            slab(low, kTop - 2, 0.9, 0.7, panel);
            slab(kTop - 2.4, kTop + 0.6, -0.4, 0.9, border);
            if (pale) slab(kTop - 0.7, kTop + 0.7, -0.6, 0.5, tones.line);
            slab(kTop, kTop + 0.9, pale ? 0.9 : 1.4, 0.3, panel);
            return;
        }
        to.tapered({left + 1.8, back(low) - 1, right - 1.8, before + 4.4, low - 0.8}, {left + 0.2, back(low) - 1, right - 0.2, before + 5.4, kTop - 2}, 0.7, border);
        to.block({left - 0.4, back(kTop) - 1, kTop - 2.4}, {right + 0.4, before + 6, kTop + 0.6}, 0.9, border);
        to.block({left + 0.9, back(kTop) + kCrown - 1, kTop + 0.3}, {right - 0.9, before + 4.7, kTop + 0.7}, 0.4, panel);
        to.block({left + 1.5, back(kTop) + kCrown - 1, kTop + 0.4}, {right - 1.5, before + 4.1, kTop + 1.4}, 0.8, border);
    }
    // Two eyes and a mouth, which the drawing has on some of these slabs
    void face(double y) const {
        if (whole) return;
        for (const double side : {-1.0, 1.0}) to.ball({kMiddle + side * 2.6, y, kTop + 0.3}, {0.85, 0.75, 0.2}, tones.dark);
        to.ball({kMiddle, y + 2, kTop + 0.3}, {1.3, 0.5, 0.2}, tones.dark);
    }
};

// --- Forms -----------------------------------------------------------------------------------------------------------

// A fluted shaft between two rings, and dark notches in its neck
void add_column(const Builder& with) {
    const Tones& tones = with.tones;
    Modeller& to = with.to;
    with.body(with.edged, {{0, 7.9, 7.6}, {2.2, 7.9, 7.6}, {3, 7.2, 6.9}, {3, 4.5, 4.3}}, tones.shade);
    with.ring(2.9, 4.9, 6.9, tones.mid);
    with.body(fluted_plan(to.is_fine(), 7, 0.13, with.whole), {{4.8, 5.6, 5.5}, {16.6, 5.8, 5.7}}, tones.mid);
    with.ring(16.2, 18.4, 7.0, tones.mid);
    with.body(with.round, {{18.2, 5.6, 5.5}, {23.6, 6.4, 6.3}}, tones.dark);
    const int notches = with.whole ? 9 : 4;
    for (int i = 0; i < notches; i++) {
        const double angle = with.whole ? i * 2 * kPi / notches : -1.35 + i * 0.9, x = std::sin(angle), y = std::cos(angle);
        if (with.whole && y < -0.6) continue;
        to.rod({{with.at(x * 5.7, y * 5.6, 18.6), 0.9 * with.size}, {with.at(x * 6.7, y * 6.6, 23.6), 1.2 * with.size}}, tones.mid);
    }
    with.head(24.4, 8, 6.7);
}

// The skull of an animal with horns, above a foot that has lost its shaft
void add_beast(const Builder& with) {
    const Tones& tones = with.tones;
    Modeller& to = with.to;
    const Outline front = round_plan(to.is_fine() ? 12 : 6, false);
    with.body(with.round, {{0, 7.6, 7.4}, {1.8, 7.8, 7.6}, {3, 7, 6.8}, {3, 3, 3}}, tones.shade);
    with.ring(2.8, 4.4, 6.2, tones.shade);
    with.body(with.edged, {{4.2, 4.4, 3.6}, {13, 5, 4}, {24, 7, 5}}, tones.shade);
    // From its snout to its forehead
    to.pillar(kMiddle, with.before + 2.6, front, {{6.4, 0.9, 2.6}, {7.4, 1.9, 3.6}, {11, 2.6, 4.2}, {14.4, 3.4, 4.6}, {17.2, 5.2, 4.4}, {20.4, 6, 4}, {23.4, 5.6, 3.4}, {25, 4.4, 2.4}}, tones.light);
    for (const double side : {-1.0, 1.0}) {
        to.ball({kMiddle + side * 3.2, with.before + 5, 17.4}, {1.8, 1.2, 1.7}, tones.dark);
        to.ball({kMiddle + side * 0.8, with.before + 6.4, 9}, {0.45, 0.5, 1.1}, tones.dark);
        to.rod({{{kMiddle + side * 1.4, with.before + 6.8, 18.6}, 0.6}, {{kMiddle + side * 3.6, with.before + 6.2, 20}, 1}, {{kMiddle + side * 5.8, with.before + 4.6, 20.2}, 0.6}}, tones.light);
    }
    with.head(25.6, 7.2, 5.2, 2.4);  // it hides nothing of the skull
    for (const double side : {-1.0, 1.0}) {
        to.rod({{{kMiddle + side * 4, with.before + 4.4, 22.8}, 2}, {{kMiddle + side * 7.2, with.before + 5, 23}, 1.7}, {{kMiddle + side * 9.2, with.before + 6.2, 25.6}, 1.1},
                {{kMiddle + side * 8.8, with.before + 7.2, 28.8}, 0.35}}, tones.bright);
    }
}

// Leaves of stone open above two bands and carry the head. The one in front is the lightest, and it ends in a point.
void add_leaves(const Builder& with) {
    const Tones& tones = with.tones;
    Modeller& to = with.to;
    with.body(with.edged, {{0, 6.8, 6.6}, {4.6, 7, 6.8}}, tones.shade);
    with.ring(4.4, 6.4, 7.2, tones.light);
    with.body(with.edged, {{6.2, 6.6, 6.4}, {11, 6.9, 6.7}}, tones.mid);
    with.ring(10.8, 12.8, 7.5, tones.light);
    with.body(with.edged, {{12.6, 5.8, 5.4}, {24, 6.6, 6}}, tones.dark);
    for (const double turn : {-1.95, 1.95, -1.3, 1.3, -0.68, 0.68}) {
        if (!with.whole && std::fabs(turn) > kPi / 2) continue;
        const double x = std::sin(turn), y = std::cos(turn);
        to.rod({{with.at(x * 6, y * 5.6, 13), 1.3 * with.size}, {with.at(x * 6.4, y * 6, 18.5), 1.7 * with.size}, {with.at(x * 7.2, y * 6.6, 25), 2.2 * with.size}}, tones.mid);
    }
    to.rod({{with.at(0, 6.4, 13.4), 0.35}, {with.at(0, 6, 18.5), 1.5 * with.size}, {with.at(0, 6, 25), 2.7 * with.size}}, tones.light);
    with.head(24.8, 8, 6.7);
    with.face(3.4);
}

// Drums that get wider from its foot to its top
void add_drums(const Builder& with) {
    const Tones& tones = with.tones;
    struct Drum { double low, high, wide; };
    for (const Drum& drum : {Drum{0, 6.6, 5.9}, {6.4, 13.4, 6.6}, {13.2, 22.4, 7.3}}) {
        with.body(with.edged, {{drum.low, drum.wide - 0.7, drum.wide - 0.9}, {drum.low + 0.9, drum.wide, drum.wide - 0.2}, {drum.high - 1.5, drum.wide, drum.wide - 0.2}}, tones.shade);
        with.body(with.edged, {{drum.high - 1.7, drum.wide + 0.1, drum.wide - 0.1}, {drum.high - 0.7, drum.wide + 0.1, drum.wide - 0.1}, {drum.high, drum.wide - 0.6, drum.wide - 0.8}, {drum.high, 3.5, 3.3}},
                  tones.mid);
    }
    with.head(23, 8, 6.7);
    with.face(3.2);
}

// A smooth shaft with a broad light rib, and dark lines that meet on it below its collar
void add_smooth(const Builder& with, const Paint& rib) {
    const Tones& tones = with.tones;
    Modeller& to = with.to;
    with.body(with.round, {{0, 6.2, 6}, {1.6, 6.4, 6.2}, {2.6, 5.8, 5.6}, {2.6, 3, 3}}, tones.mid);
    with.body(with.round, {{2.4, 4.9, 4.8}, {9, 5.4, 5.3}, {16, 6.3, 6.2}, {21, 7.4, 7.2}}, tones.shade);
    const auto front = [](double z) { return z < 9 ? 4.8 + (z - 2.4) * 0.076 : z < 16 ? 5.3 + (z - 9) * 0.129 : 6.2 + (z - 16) * 0.2; };
    // A free pillar has one on each side that one sees.
    for (const double turn : {-kPi / 2, 0.0, kPi / 2}) {
        if (!with.whole && turn != 0) continue;
        const auto on = [&](double aside, double out, double z) { return with.at(std::cos(turn) * aside + std::sin(turn) * out, std::cos(turn) * out - std::sin(turn) * aside, z); };
        const double wide = 2.1 * with.size, deep = 1.3 * with.size;
        to.rod({{on(0, front(3) - deep, 3), wide}, {on(0, front(10) - deep, 10), wide}, {on(0, front(20) - deep, 20.4), wide}}, rib);
        for (const double side : {-1.0, 1.0}) {
            to.rod({{on(side * 6.4, 3, 20.6), 0.5}, {on(side * 4, front(17.4) - 1.2, 17.4), 0.5}, {on(0, front(13) + 0.6, 13), 0.5}}, tones.dark);
        }
    }
    with.ring(20.8, 23, 7.7, tones.dark);
    with.head(24, 8, 6.7);
}

// --- Posts -----------------------------------------------------------------------------------------------------------

// The wall south of a floor is low, and so is what stands there: a shaft between its foot and a head as dark as the top of the wall, or one of the
// stone of its crown. It stands so far in the wall that it hides no more of the floor than its drawing does.
void add_post(Modeller& to, const Tones& tones, int kind) {
    constexpr double kY = -4.4, kNeck = 9.6, kHigh = 14.4;
    const bool drums = kind == 5 || kind == 7, smooth = kind == 8 || kind == 11;
    if (drums) {
        for (const double low : {0.0, 5.0}) {
            to.turned(kMiddle, kY, {{5.4 + low * 0.1, low}, {5.8 + low * 0.1, low + 3.8}}, tones.shade);
            to.turned(kMiddle, kY, {{6 + low * 0.1, low + 3.6}, {6.2 + low * 0.1, low + 4.2}, {6 + low * 0.1, low + 4.9}, {5, low + 5.1}}, tones.mid);
        }
    } else {
        to.turned(kMiddle, kY, {{6.8, 0}, {6.8, 2.6}, {5.6, 3.6}}, tones.shade);
        to.turned(kMiddle, kY, {{4.9, 3.2}, {4.7, kNeck + 0.4}}, smooth ? tones.shade : tones.mid);
        if (!smooth) to.turned(kMiddle, kY, {{5, 6.2}, {5.5, 6.7}, {5.5, 7.5}, {5, 8}}, tones.shade);
    }
    if (smooth) {
        to.turned(kMiddle, kY, {{4.9, kNeck - 0.4}, {6.6, kNeck + 1.6}, {7, kNeck + 2.6}, {6.8, kHigh - 0.8}, {5.8, kHigh}}, tones.light);
        to.turned(kMiddle, kY, {{5.8, kHigh - 0.2}, {4.8, kHigh + 0.1}, {0.1, kHigh + 0.2}}, tones.shade);
        return;
    }
    const auto plan = [&](double size) {
        constexpr double kCut = 0.52;
        const Outline corners{{size, size * kCut}, {size * kCut, size}, {-size * kCut, size}, {-size, size * kCut}, {-size, -size * kCut}, {-size * kCut, -size}, {size * kCut, -size}, {size, -size * kCut}};
        Outline placed;
        for (const Dot& dot : corners) placed.push_back({kMiddle + dot.x, kY + dot.y});
        return to.is_fine() ? softened(placed) : placed;
    };
    // It is as quiet as the top of the wall, and that of drums as they are. Its edges catch some light, so that one sees what it is where nothing
    // has a grain. Those of the castle are pale, as the edge of its walls is.
    const bool pale = kOfTheWall[kind];
    Paint top = pale && drums ? tones.panel : tones.rim, edge = pale ? tones.line : tones.mid;
    top.light *= pale && drums ? 0.8 : 1.8;
    if (pale) edge.light *= 0.68;
    to.plate(plan(6.2), {kMiddle, kY}, kNeck, kNeck + 2, 0.8, tones.mid);
    to.plate(plan(7.2), {kMiddle, kY}, kNeck + 1.6, kHigh - 0.4, 0.9, edge);
    to.plate(plan(5.4), {kMiddle, kY}, kHigh - 0.6, kHigh, 0.5, top);
    if (kind != 3) return;
    for (const double side : {-1.0, 1.0}) to.rod({{{kMiddle + side * 5, kY - 1, kHigh - 1}, 1.5}, {{kMiddle + side * 7.6, kY - 1.6, kHigh + 0.2}, 1.1}, {{kMiddle + side * 7.4, kY - 2, kHigh + 3}, 0.4}}, tones.light);
}

// --- What each kind has ----------------------------------------------------------------------------------------------

enum Form { kColumn, kBeast, kLeaves, kDrums, kSmooth };
struct Look {
    Form form;
    Matter::Kind matter;
    Tone tones[5];  // from dark to bright: pixels of the drawing
};
constexpr Tone kColumnTones[5] = {{1, 14}, {8, 16}, {13, 11}, {5, 5}, {0, 3}};
constexpr Look look(Form form, Matter::Kind matter, const Tone (&tones)[5]) { return {form, matter, {tones[0], tones[1], tones[2], tones[3], tones[4]}}; }
constexpr Tone kBeastTones[5] = {{3, 17}, {2, 11}, {2, 10}, {1, 8}, {7, 3}}, kLeafTones[5] = {{9, 16}, {4, 18}, {4, 13}, {9, 6}, {2, 6}},
    kDrumTones[5] = {{0, 17}, {1, 18}, {13, 12}, {5, 5}, {1, 4}}, kSmoothTones[5] = {{1, 17}, {11, 15}, {5, 6}, {4, 8}, {4, 8}};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress
constexpr Look kLooks[kFloorKinds] = {
    look(kColumn, Matter::kStone, kColumnTones), look(kColumn, Matter::kStone, kColumnTones), look(kColumn, Matter::kStone, kColumnTones), look(kBeast, Matter::kBone, kBeastTones),
    look(kLeaves, Matter::kStone, kLeafTones), look(kDrums, Matter::kRough, kDrumTones),    look(kColumn, Matter::kStone, kColumnTones), look(kDrums, Matter::kStone, kDrumTones),
    look(kSmooth, Matter::kStone, kSmoothTones), look(kLeaves, Matter::kRough, kLeafTones), look(kLeaves, Matter::kRough, kLeafTones), look(kSmooth, Matter::kMarble, kSmoothTones),
};

}  // namespace

void build_pilaster(Modeller& to, int kind, const PilasterPlace& place) {
    constexpr double kLess = 0.72, kUnlit = 0.34;  // of the light on it, so that it is no lighter than the wall behind it
    const int number = std::clamp(kind, 0, kFloorKinds - 1);
    const Look& look = kLooks[number];
    const auto paint = [&](int tone, double light) { return Paint{look.tones[tone].column, look.tones[tone].row, look.matter, kQuiet[number] * light}; };
    const Paint rim = painted(static_cast<PaintBox::Colour>(PaintBox::kTops + number), Matter::kStone, kUnlit);
    Tones tones{paint(0, kLess), paint(1, kLess), paint(2, kLess), paint(3, kLess), paint(4, kLess), paint(2, kLess), paint(1, kLess), paint(2, kLess), rim};
    if (kOfTheWall[number]) {
        // The palest tone is that of the wall's upper edge. It goes around the heads of pillars, but smooth ones have a head of their own.
        const int edge = look.form == kColumn ? 4 : 3, drums = look.form == kDrums;
        tones = {wall_paint(number, 0, 0.8), wall_paint(number, 1 + drums, 0.9), wall_paint(number, 2 + drums, 0.95 - 0.1 * drums), wall_paint(number, 3, 0.85), wall_paint(number, 3, 0.95), wall_paint(number, edge, 0.8),
                 wall_paint(number, edge - 1, 0.85), wall_paint(number, look.form == kSmooth ? 3 : 4, 0.8), place.stand == PilasterPlace::kUpright ? wall_paint(number, 2, 0.7) : rim};
    }
    if (place.stand == PilasterPlace::kPost) {
        add_post(to, tones, number);
        return;
    }
    const Builder with{to, tones, place, look.form == kSmooth, kOfTheWall[number] && look.form != kSmooth && look.form != kColumn};
    switch (look.form) {
        case kColumn: add_column(with); break;
        case kBeast: add_beast(with); break;
        case kLeaves: add_leaves(with); break;
        case kDrums: add_drums(with); break;
        case kSmooth: add_smooth(with, tones.bright); break;
    }
}

}  // namespace beyond
